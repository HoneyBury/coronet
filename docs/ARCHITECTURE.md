# coronet 架构文档（Architecture）

> 本文件描述 coronet 各个模块的内部设计、协作方式、性能考量，以及常见
> 数据流的完整时序。面向的读者是贡献者 / 想深入理解源码的用户。

## 目录

- [1. 顶层分层](#1-顶层分层)
- [2. 模块详解](#2-模块详解)
- [3. 线程模型](#3-线程模型)
- [4. 关键流程时序图](#4-关键流程时序图)
- [5. 性能考量](#5-性能考量)
- [6. 扩展点](#6-扩展点)

---

## 1. 顶层分层

```
examples
   │
   ▼
┌──tcp────────┐   ┌──coro─────────┐
│ TcpServer   │   │ Task<T>        │
│ TcpClient   │   │ read_awaitable │
│ TcpConnection│  │ …              │
│ Acceptor    │   └───────┬────────┘
│ Connector   │           │
└─────┬───────┘           │
      ▼                   ▼
   ┌──event───────────────────┐
   │ EventLoop                │
   │ Channel                  │
   │ Poller ← EpollPoller     │
   └─────┬────────────────────┘
         ▼
   ┌──timer──────────────────┐
   │ TimerQueue (timerfd)    │
   │ Timer                   │
   └─────────────────────────┘

   ┌──net──────┐   ┌──base─────┐   ┌──log─────┐
   │ Socket    │   │ Timestamp │   │ spdlog   │
   │ InetAddr  │   │ ThreadPool│   │ wrappers │
   │ Buffer    │   │ Noncopyable│  └──────────┘
   │ endian    │   │ macros    │
   └───────────┘   └───────────┘
```

依赖规则：**底层不依赖上层，同层互不依赖**。`coro` 是"旁路"层——它依赖 `event`，
但 `tcp` 不依赖 `coro`（这样不想用协程的用户不会付出成本）。

## 2. 模块详解

### 2.1 `base`

| 类型 | 作用 |
| --- | --- |
| `Timestamp` | 系统时钟的微秒精度封装；`operator<=>`、`to_string` 便于日志。 |
| `ThreadPool` | `std::jthread` 的工人池；**与 EventLoop 无关**，专供 CPU/阻塞工作。 |
| `Noncopyable` | CRTP 基类；被 `EventLoop` / `TcpServer` 等单例型对象继承。 |
| `macros.hpp` | 编译器属性、分支预测、禁用复制/移动的一组宏。 |

### 2.2 `log`

包一个 **异步 spdlog** 单例：

- 初始化时创建 `async_logger` + `thread_pool(8192,1)`；
- 暴露 `CORONET_INFO/...` 便利宏，已兼容 `SPDLOG_ACTIVE_LEVEL` 编译裁剪；
- 第一次调用 `get()` 时懒初始化，防止 `static initialization order fiasco`。

### 2.3 `net`

核心工具类：

- **`Socket`**：RAII 持有 fd；工厂 `create_nonblocking_tcp()` 一步完成
  `SOCK_NONBLOCK | SOCK_CLOEXEC`，避免 fd 漏泄。
- **`InetAddress`**：基于 `sockaddr_storage`，同时支持 IPv4/IPv6；
  `resolve()` 同步 DNS，仅推荐在 cold path 使用。
- **`Buffer`**：muduo 风格的可增长缓冲区，带 "prepend 区"支持协议层反向
  填头；`read_from_fd` 使用 `readv(2)` + 64 KiB 栈 `iov` 双目标，99% 的
  常见报文只需 1 次 syscall。
- **`endian`**：`constexpr` 的 `byteswap/host_to_network/network_to_host`，
  借助 `__builtin_bswap*`。

### 2.4 `event`

coronet 的心脏。

- **`Channel`**：一个 fd 的"事件兴趣 + 回调"集合；**不拥有 fd**。
- **`Poller`**（抽象）：`poll()` / `update_channel()` / `remove_channel()`。
  目前仅实现了 **`EpollPoller`**（LT 模式）；预留 `IoUringPoller`。
- **`EventLoop`**：
  - 每个 loop 绑定一个线程（`assert_in_loop_thread()`）；
  - 通过 `eventfd(2)` 实现跨线程 `queue_in_loop()` 唤醒；
  - 主循环：`poll → handle_event per channel → do_pending_functors`。
- 单向引用：`Channel → EventLoop`；反向仅通过 `Poller::update_channel`。

### 2.5 `timer`

- **`Timer`**：一次性 / 周期性任务；保有 `sequence_` 用于唯一标识。
- **`TimerQueue`**：
  - 使用 `timerfd_create(CLOCK_MONOTONIC)`；
  - 内部维护按到期时间排序的 `std::set<Entry>`；
  - 每次最小到期时间变化时 `timerfd_settime` 调整内核。
  - 骨架已就绪，完整调度逻辑见 `DEVELOPMENT_PLAN.md` §M4。

### 2.6 `tcp`

- **`Acceptor`**：持有监听 socket + `Channel`；`handle_read()` 在 `accept4`
  失败于 `EMFILE` 时执行"idle fd 替换技巧"。
- **`TcpConnection`**：持有 `Socket` 和 `Channel`；两个 `Buffer`（input/output）；
  状态机：`Connecting → Connected → Disconnecting → Disconnected`。
  所有回调（connection/message/write_complete/close/high_water）由用户代码
  通过 setter 注入，`TcpConnection` 只负责管道化。
- **`TcpServer`**：拥有 `Acceptor`、`ConnectionMap<name, ptr>`；未来接入
  `EventLoopThreadPool` 做 I/O 分流。
- **`Connector`**：非阻塞 `connect` + `EPOLLOUT` 确认；失败按指数退避重连。
- **`TcpClient`**：高层封装，管理单一连接生命周期，支持 `enable_retry`。

### 2.7 `coro`

- **`Task<T>`**：惰性启动协程类型，`final_suspend` 实现 symmetric transfer
  以避免递归 resume。
- **Awaitables（未来）**：`read_awaitable`、`write_awaitable`、`sleep_for`
  在协程挂起时把自身作为 `Channel` 回调注册；在回调触发时 resume 协程。

## 3. 线程模型

- **"one loop per thread"**：任何 `EventLoop` 永远在其 `thread_id_` 上执行；
- **跨线程通信只有两种路径**：
  1. `EventLoop::queue_in_loop(fn)` → 线程安全队列 + `eventfd` 唤醒；
  2. `ThreadPool::submit(fn)` → 独立的工人池（**不跑 I/O**）。
- **回调所在线程**：
  - `ConnectionCallback` / `MessageCallback` / … 一律在连接所属的 I/O loop
    线程执行；用户代码中若需访问外部数据，需自行加锁或再 `queue_in_loop`。

## 4. 关键流程时序图

### 4.1 新 TCP 连接

```
用户 main      TcpServer           Acceptor           EpollPoller       Channel(acceptCh)
   │   start()     │                    │                     │                 │
   │─────────────► │ acceptor_->listen()│                     │                 │
   │               │───────────────────►│ listen()            │                 │
   │               │                    │ enable_reading() ──►│ update          │
   │               │                    │                     │                 │
   │ (loop.loop()) │                    │                     │                 │
   │               │                    │                     │ poll() ───────► epoll_wait(2)
   │                  [kernel: SYN-ACK handshake completes]
   │               │                    │ handle_read()  ◄─── │                 │
   │               │                    │ accept4() fd=N      │                 │
   │               │                    │ new_conn_cb(N,peer) │                 │
   │               │ new_connection()   │                     │                 │
   │               │ (make_shared<TcpConnection>)             │                 │
   │               │ channel_->tie(self); enable_reading();   │                 │
   │ user ConnectionCallback(conn) ◄────┘                     │                 │
```

### 4.2 跨线程发送数据

```
thread A                         thread I/O (loop)
   │                                      │
   │ conn->send("hello")                  │
   │   is_in_loop_thread()? NO            │
   │   queue_in_loop(send_in_loop(..))    │
   │   wakeup()  (write eventfd)          │
   │                                      │  epoll_wait returns (eventfd readable)
   │                                      │  handle_wakeup_read()
   │                                      │  do_pending_functors() → send_in_loop()
   │                                      │  write(fd, data, len)
```

## 5. 性能考量

- **accept**：`accept4()` + `SOCK_NONBLOCK | SOCK_CLOEXEC`（1 syscall）。
- **读**：`readv` 2 个 iovec，把常规 64 KiB 一次性读入（仅当 Buffer 剩余空
  间不够时追加到栈缓冲）。
- **写**：首次调用优先 `::write` 快路径；失败时再回落到 output buffer +
  `EPOLLOUT` 通知。
- **锁粒度**：`EventLoop::mutex_` 仅保护 `pending_functors_`；`TcpClient::mutex_`
  仅保护 `connection_`。热路径全部无锁。
- **内存**：`Buffer` 初始 1 KiB，倍增扩容；prepend 8 字节避免协议头反向拷贝。
- **SO_REUSEPORT**：`TcpServer::Option::ReusePort` 支持多进程 / 多线程独立
  `accept`，实现 kernel 级负载均衡。

## 6. 扩展点

| 扩展 | 接入位置 |
| --- | --- |
| io_uring | 新增 `IoUringPoller : Poller`；修改 `Poller::create_default`。 |
| UDP | 新增 `net::UdpSocket`、`udp::UdpChannel`。 |
| TLS | 在 `TcpConnection` 之上写 `TlsConnection`（桥接 OpenSSL BIO）。 |
| HTTP/1.1 | 新目录 `http/`，包含 `HttpParser`、`HttpRequest/Response`。 |
| 调度器 | 协程 `Task<T>` 已预留 `continuation_`；未来可注入 `Scheduler&`。 |

---

配图（sequence / class diagram）可用 [mermaid] 或 [PlantUML]；如加入请放在
`docs/diagrams/`，文件名与其引用处的 section anchor 对应。
