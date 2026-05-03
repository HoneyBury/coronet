# coronet 路线图

> 高层里程碑的"日历视图"。详细任务与负责人见
> [DEVELOPMENT_PLAN.md](./DEVELOPMENT_PLAN.md) §5。

## 版本规划

| 版本 | 目标 | 预计 | 状态 |
| :-: | --- | :-: | :-: |
| **0.1.0** | 脚手架完成，核心 skeleton 可编译 | 2026-W18 | 🟡 |
| **0.2.0** | 事件引擎 + Buffer 正式可用 | 2026-W20 | ⚪ |
| **0.3.0** | TCP 服务器 / 客户端基础版 | 2026-W22 | ⚪ |
| **0.4.0** | 多线程 EventLoopPool | 2026-W23 | ⚪ |
| **0.5.0** | 定时器 API 完整 | 2026-W24 | ⚪ |
| **0.6.0** | C++20 协程适配 | 2026-W25 | ⚪ |
| **0.7.0** | TLS（OpenSSL）支持 | 2026-W27 | ⚪ |
| **0.8.0** | UDP / 自定义 Poller 抽象 | 2026-W28 | ⚪ |
| **0.9.0** | HTTP/1.1 解析器 + 简单 HttpServer | 2026-W29 | ⚪ |
| **1.0.0 GA** | API 冻结；性能基线达成 | 2026-W30 | ⚪ |
| 1.1+ | WebSocket · HTTP/2 · RPC · io_uring 等 | 2026-H2 | ⚪ |

## 后续版本候选

- io_uring 后端 `IoUringPoller`
- Linux 上基于 SO_ATTACH_REUSEPORT_EBPF 的无锁负载均衡
- macOS (kqueue) 与 Windows (IOCP) 的移植（需要重写 Poller）
- 协议扩展：MQTT、gRPC（基于 http/2）
- 调度插件化（独立 `scheduler` 模块）

## 性能目标（1.0 GA）

| 场景 | 硬件 | 指标 |
| --- | --- | --- |
| echo 1 KiB request-response | Intel Xeon 4c / 8 GB | ≥ 250k QPS / loop-thread |
| 空闲连接 | 同上 | 100 万长连接，RSS ≤ 4 GB |
| connect churn | 同上 | ≥ 8k conn/s 无 EMFILE |
| 延迟（P99） | 同上 | ≤ 0.5 ms |

## 非目标

- 不进入"零依赖"竞争：使用 spdlog / fmt / GoogleTest 是明确的选择；
- 不实现内嵌的 HTTP 路由框架；
- 不承诺二进制 ABI 稳定（SemVer 对 API 层面有效）。
