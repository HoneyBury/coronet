# coronet 开发规划（Development Plan）

> 本文档是 coronet 从 0 到 1 到 1.0 正式发布的**主路线图**，所有子文档
> （ARCHITECTURE / ROADMAP / TESTING / RELEASE_PROCESS …）围绕它展开。
> 当一个里程碑被合并时，应该同步更新本文件的 **状态表**。

## 目录

- [1. 愿景与目标](#1-愿景与目标)
- [2. 设计原则](#2-设计原则)
- [3. 技术选型](#3-技术选型)
- [4. 总体架构](#4-总体架构)
- [5. 里程碑计划（按迭代）](#5-里程碑计划按迭代)
- [6. 工程规范](#6-工程规范)
- [7. CI/CD 流水线](#7-cicd-流水线)
- [8. 测试与基准策略](#8-测试与基准策略)
- [9. 文档与协作流程](#9-文档与协作流程)
- [10. 风险与取舍](#10-风险与取舍)

---

## 1. 愿景与目标

**coronet** 旨在成为一个**现代 C++20 高性能网络库**，具备以下特性：

1. **高性能**：单机百万级并发连接、亚毫秒级延迟；
2. **零侵入现代化**：以 C++20 为基线，大量使用协程（coroutines）、
   概念（concepts）、范围（ranges）、`std::span` 等新特性；
3. **面向 Linux**：首版仅支持 Linux，epoll + `eventfd` + `timerfd` 方案；
4. **工程成熟**：开箱即用的 CMake / CI / Sanitizer / Coverage / 静态分析
   / 文档自动化，达到"企业级"标准；
5. **可演进**：核心层抽象清晰，后续可扩展 io_uring、TLS、HTTP/1.1/2、
   WebSocket、RPC 等上层协议。

### 非目标（v1.0）

- 不支持 Windows / macOS（预留接口，放到后续版本）；
- 不实现复杂上层协议库（HTTP/RPC 作为独立子项目）；
- 不内置可插拔调度器；EventLoop 为 "one loop per thread"。

---

## 2. 设计原则

| 原则 | 说明 |
| --- | --- |
| **RAII 一切** | 所有资源（fd、timer、线程、回调）由对象语义管理，禁止裸指针所有权。 |
| **零拷贝优先** | `Buffer` 采用 readable/writable 指针模型；I/O 路径使用 `readv`/`sendmsg`。 |
| **one loop per thread** | 每个 `EventLoop` 永远在其创建线程执行；跨线程调用必经 `run_in_loop()`。 |
| **同步接口 + 异步事件** | 回调风格（`ConnectionCallback` …）与协程风格（`co_await`）并存。 |
| **可观测性** | 统一日志（spdlog 异步 sink）、结构化错误码、future trace hooks。 |
| **失败快、诊断明** | 错误立即 `CORONET_ERROR` 并视严重性 `std::abort`；任何跨线程调用都 assert_in_loop_thread。 |
| **测试即规约** | 所有公共 API 必须有单测；所有 bug 修复先用失败测试复现。 |

---

## 3. 技术选型

| 维度 | 选择 | 理由 |
| --- | --- | --- |
| 语言标准 | **C++20** | 协程、概念、`std::span`、`std::jthread`、`std::format`。 |
| 构建系统 | **CMake ≥ 3.22 + Ninja** | 业界事实标准、CMakePresets 跨 IDE 一致。 |
| 依赖管理 | **FetchContent** + 可选系统包 | 单一命令可复现构建，无需 vcpkg/conan。 |
| 日志 | **spdlog**（async） | 低延迟、异步、生态成熟。 |
| 格式化 | **fmt** | C++20 `std::format` 在旧编译器不完整，先用 fmt。 |
| 测试 | **GoogleTest 1.14** | 生态最大、`gtest_discover_tests` 与 CTest 原生集成。 |
| 基准 | **Google Benchmark** | 统计学严谨，`BENCHMARK(...)` 自动注册。 |
| 静态分析 | **clang-tidy + cppcheck** | 双引擎覆盖不同类别缺陷。 |
| 动态分析 | **ASan / TSan / UBSan / MSan** | 强制在 CI 中至少跑 ASan+UBSan 和 TSan。 |
| 覆盖率 | **gcovr + lcov → Codecov** | gcovr 生成 XML 给 Codecov；lcov 生成本地 HTML。 |
| 文档 | **Doxygen + GitHub Pages** | 注释即文档，自动部署到 `gh-pages`。 |
| CI | **GitHub Actions (Linux only)** | 免费的多编译器矩阵；Self-hosted 预留。 |
| 版本 | **SemVer 2.0** | `MAJOR.MINOR.PATCH`；MAJOR=0 阶段允许破坏性变更。 |

---

## 4. 总体架构

分层依赖：底层不依赖上层，同层之间仅按下图方向引用。

```
┌────────────────────────────────────────────────────────────────────┐
│                    examples / user applications                    │
├────────────────────────────────────────────────────────────────────┤
│     tcp   (TcpServer · TcpClient · TcpConnection · Acceptor)       │
├────────────────────────────────────────────────────────────────────┤
│  coro  (Task<T> · Awaitables) ◄──── optional C++20 协程适配层      │
├────────────────────────────────────────────────────────────────────┤
│       event   (EventLoop · Channel · Poller · EpollPoller)         │
├────────────────────────────────────────────────────────────────────┤
│        timer  (Timer · TimerQueue via timerfd)                     │
├────────────────────────────────────────────────────────────────────┤
│   net  (Socket · InetAddress · Buffer · endian helpers)            │
├────────────────────────────────────────────────────────────────────┤
│   base (Timestamp · ThreadPool · Noncopyable · types · macros)     │
├────────────────────────────────────────────────────────────────────┤
│                           log  (spdlog wrapper)                    │
└────────────────────────────────────────────────────────────────────┘
```

### 数据流简图（TCP 读事件）

```
kernel            EpollPoller::poll()  (一次 epoll_wait)
  │                       │
  ▼                       ▼
epoll_event ──► Channel::handle_event()
                         │
                         ▼
                TcpConnection::handle_read()
                         │          ┌──────────────┐
                         ├──────► Buffer::read_from_fd()  (readv 2x iov)
                         ▼
                message_callback(conn, &inputBuf, recvTime)
```

详见 [ARCHITECTURE.md](./ARCHITECTURE.md)。

---

## 5. 里程碑计划（按迭代）

每个里程碑 ≈ 一个两周冲刺 (sprint)。实际时间线应在 issue tracker 中用
GitHub Projects + milestones 跟踪。

### 阶段 0 · 脚手架（当前）— **Week 0**

| 编号 | 任务 | 状态 |
| :-: | --- | :-: |
| S0-1 | 目录结构、CMake、Preset | ✅ |
| S0-2 | .clang-format / .clang-tidy / .editorconfig | ✅ |
| S0-3 | GitHub Actions 全套流水线 | ✅ |
| S0-4 | README / CONTRIBUTING / LICENSE / CHANGELOG | ✅ |
| S0-5 | 占位核心代码可成功编译链接 | ⏳ |

### 阶段 1 · 核心事件引擎 — **Week 1–2**

**目标**：单线程、单 EventLoop 可以稳定接受/收发 TCP 报文。

| 编号 | 任务 | 交付物 | 状态 |
| :-: | --- | --- | :-: |
| M1-1 | `base::Timestamp` / `base::ThreadPool` | 单测 + benchmark | ✅ 完成 |
| M1-2 | `net::Buffer`（readv 双缓冲 + int codec + find_crlf + shrink） | 单测 100% 分支覆盖 | ✅ 完成 |
| M1-3 | `net::Socket` / `net::InetAddress` | 单测 + 覆盖 IPv4/IPv6 | ✅ 完成 |
| M1-4 | `event::EpollPoller` 完整实现 | 单测（fake fd 回环） | ✅ 完成 |
| M1-5 | `event::EventLoop` + `Channel` | 跨线程 `run_in_loop` 单测 | ✅ 完成 |
| M1-6 | 性能基准：空转 `queue_in_loop` QPS、Buffer 吞吐、Timer 调度 | `build/bench` 报告 | ✅ 完成 |

### 阶段 2 · TCP 连接层 — **Week 3–4**

| 编号 | 任务 | 要点 | 状态 |
| :-: | --- | --- | :-: |
| M2-1 | `tcp::Acceptor` + EMFILE 保护 | idle_fd 退路 | ✅ 完成 |
| M2-2 | `tcp::TcpConnection` 完整状态机 | Connecting/Connected/Disconnecting/Disconnected | ✅ 完成 |
| M2-3 | `tcp::Connector` 指数退避重连 | 集成 TimerQueue（run_after） | ✅ 完成 |
| M2-4 | `tcp::TcpServer` 基础版（单 loop） | 集成 Acceptor + ConnectionMap | ✅ 完成 |
| M2-5 | echo_server / echo_client 示例 | 位于 `examples/` | ✅ 完成 |
| M2-6 | 集成测试：echo round-trip（含多线程 8×128 轮次）| `tests/integration/` | ✅ 完成 |

### 阶段 3 · 多线程 EventLoopPool — **Week 5**

| 编号 | 任务 | 要点 | 状态 |
| :-: | --- | --- | :-: |
| M3-1 | `event::EventLoopThread` | `std::jthread` 拥有一个 loop | ✅ 完成 |
| M3-2 | `event::EventLoopThreadPool` | round-robin / hash 分配 | ✅ 完成 |
| M3-3 | `TcpServer::set_thread_num()` 接入 | 新连接在 IO loop 上运行 | ✅ 完成 |
| M3-4 | TSan 通过 | 本地 GCC TSan 0 warning | ✅ 完成 |

### 阶段 4 · 定时器系统 — **Week 6**

| 编号 | 任务 | 要点 | 状态 |
| :-: | --- | --- | :-: |
| M4-1 | `timer::TimerQueue` 完整实现 | timerfd + 有序 set | ✅ 完成 |
| M4-2 | `EventLoop::run_after / run_every / run_at / cancel` | 用户 API | ✅ 完成 |
| M4-3 | Benchmark：timer 添加/删除 + 单测覆盖（单次/周期/跨线程/cancel） | `bench_timer.cpp` + `tests/timer/` | ✅ 完成 |

### 阶段 5 · C++20 协程适配 — **Week 7**

| 编号 | 任务 | 要点 | 状态 |
| :-: | --- | --- | :-: |
| M5-1 | `coro::Task<T>` + `spawn_on_loop` 聚合基础 | `Task<T>` + `detached_task` 根 + shared_ptr 转 `std::function` | ✅ 完成 |
| M5-2 | `fd_readable` / `fd_writable` awaitable | 单次 Channel，fired_ 幂等保护，read/close/error 均 resume | ✅ 完成 |
| M5-3 | `sleep_for` / `sleep_until` / `resume_on_loop` awaitable | 基于 TimerQueue + queue_in_loop | ✅ 完成 |
| M5-4 | 协程版 echo 示例 | `examples/coro_echo/main.cpp`，主体 < 50 行 | ✅ 完成 |

### 阶段 6 · 协议扩展点 — **Week 8+（后续版本）**

- TLS（OpenSSL / mbedTLS 适配层）
- UDP Datagram Channel
- HTTP/1.1 解析器（llhttp 或自研 SIMD 版）
- WebSocket
- 简单 RPC

### 阶段 7 · 1.0 GA — **Week 10**

- API 冻结（header 添加 `@since 1.0.0`）
- 发布前性能基线：`bench_echo_throughput` ≥ muduo 90%
- 发布前稳定性：24h soak test 无 FD 泄漏、无 Sanitizer 告警
- 写作 **GETTING_STARTED**、**BUILD**、**TESTING**、**BENCHMARK**

### 状态表（每次 PR 合并后更新）

| 阶段 | 里程碑 | 开始 | 结束 | 状态 | 负责人 |
| :-: | --- | :-: | :-: | :-: | --- |
| 0 | 脚手架 | 2026-W18 | 2026-W18 | 🟡 进行中 | @you |
| 1 | 事件引擎 | 2026-W19 | 2026-W20 | 🔵 规划 | |
| 2 | TCP 层 | 2026-W21 | 2026-W22 | 🔵 规划 | |
| 3 | 多线程 | 2026-W23 | 2026-W23 | ⚪ 未开始 | |
| 4 | 定时器 | 2026-W24 | 2026-W24 | ⚪ 未开始 | |
| 5 | 协程 | 2026-W25 | 2026-W25 | ⚪ 未开始 | |
| 6 | 协议扩展 | 2026-W26 | - | ⚪ 未开始 | |
| 7 | 1.0 GA | 2026-W28 | 2026-W28 | ⚪ 未开始 | |

---

## 6. 工程规范

- **分支模型**：trunk-based。默认分支 `main`；功能分支 `feat/<issue>-<slug>`；
  修复分支 `fix/<issue>-<slug>`。**严禁**直接推送到 `main`。
- **提交信息**：Conventional Commits。`feat(net): …`、`fix(event): …`、
  `refactor`、`docs`、`test`、`perf`、`chore`、`build`、`ci`。
- **代码评审**：每个 PR 至少 1 位 reviewer；涉及 `core`、`event`、`tcp`、`coro`
  路径的变更按 [CODEOWNERS](../.github/CODEOWNERS) 规则强制 review。
- **格式化**：`clang-format`（CI gate）；本地 `scripts/format.sh`。
- **静态检查**：`clang-tidy`（CI gate）；`cppcheck`（本地可选）。
- **命名规范**：详见 [CODING_STYLE.md](./CODING_STYLE.md)。

---

## 7. CI/CD 流水线

| Workflow | 触发 | 作用 |
| --- | --- | --- |
| `ci.yml` | push / PR | Ubuntu 22.04 & 24.04 × {GCC 11/12/13, Clang 15/16} × {Debug, Release} |
| `sanitizer.yml` | push / PR | Clang + ASan+UBSan、Clang + TSan |
| `coverage.yml` | push / PR | gcovr → Codecov |
| `clang-tidy.yml` | push / PR | clang-tidy over include/ + src/ |
| `clang-format.yml` | push / PR | clang-format dry-run |
| `codeql.yml` | push / PR / cron | GitHub CodeQL security-and-quality |
| `docs.yml` | push(main) | Doxygen → GitHub Pages |
| `release.yml` | tag `v*.*.*` | Build + install + tarball + GH Release |

所有 workflow 都带 `concurrency: cancel-in-progress` 以节省 CI 额度。

---

## 8. 测试与基准策略

- **单元测试**（`tests/<module>/`）：快速（< 10 ms/测试），无网络/无 sleep；
  对每个公共方法至少一个正向 + 一个边界用例。
- **集成测试**（`tests/integration/`）：允许真实 socket；必须在 120 s 内结束；
  随机端口避免冲突；CI 使用 `--timeout 180`。
- **覆盖率目标**：line ≥ 85%、branch ≥ 75%（1.0 前硬指标）。
- **基准测试**（`benchmarks/`）：使用 Google Benchmark；报告写入
  `bench-results/` 并通过 GitHub Pages 发布趋势图（后续工作）。
- **压测**（单独目录 `stress/`，TBD）：
  - `echo_stress`：10k 并发、每连接 100 KB/s 持续 5 min；
  - `connection_churn`：每秒 5000 连接开/关 持续 60 s。
- **Fuzz**（TBD）：libFuzzer 版本解析器、HTTP 解析器。

详见 [TESTING.md](./TESTING.md) 与 [BENCHMARK.md](./BENCHMARK.md)。

---

## 9. 文档与协作流程

1. 公共 API 变更 → 更新对应头文件 Doxygen 注释；
2. 行为/模块性变更 → 更新 `docs/ARCHITECTURE.md` 与 `CHANGELOG.md`；
3. 路线图变更 → 更新 `docs/DEVELOPMENT_PLAN.md` §5 状态表；
4. 每次 MINOR 发布前由 maintainer 回写 `docs/RELEASE_PROCESS.md` 清单。

---

## 10. 风险与取舍

| 风险 | 影响 | 缓解 |
| --- | :-: | --- |
| C++20 协程 ABI 在不同 libstdc++/libc++ 之间不稳定 | 中 | 协程层独立，退路是纯回调 API。 |
| epoll LT 在高连接数下性能次于 io_uring | 中 | `Poller` 抽象完整，未来可接入 `IoUringPoller`。 |
| GCC 11（Ubuntu 22.04）对 `std::format` 支持不完整 | 低 | 依赖 `fmt` 而非 `std::format`；CI 覆盖。 |
| spdlog/fmt 版本漂移 | 低 | 在 `Dependencies.cmake` 固定版本。 |
| 多线程 TSan 误报 | 低 | 在 `scripts/` 维护 suppression 文件。 |
| 用户在 Windows/macOS 尝试构建 | 低 | 顶层 `CMakeLists.txt` 硬报错并提示。 |

---

_最后更新：脚手架阶段（S0-5 前）。由 maintainer 在每次冲刺回顾会议后更新。_
