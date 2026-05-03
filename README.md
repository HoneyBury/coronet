# coronet

> **High-performance C++20 network library** — modern, RAII, coroutine-ready,
> Linux-first.

[![CI](https://github.com/your-org/coronet/actions/workflows/ci.yml/badge.svg)](https://github.com/your-org/coronet/actions/workflows/ci.yml)
[![Sanitizers](https://github.com/your-org/coronet/actions/workflows/sanitizer.yml/badge.svg)](https://github.com/your-org/coronet/actions/workflows/sanitizer.yml)
[![Coverage](https://github.com/your-org/coronet/actions/workflows/coverage.yml/badge.svg)](https://github.com/your-org/coronet/actions/workflows/coverage.yml)
[![clang-tidy](https://github.com/your-org/coronet/actions/workflows/clang-tidy.yml/badge.svg)](https://github.com/your-org/coronet/actions/workflows/clang-tidy.yml)
[![CodeQL](https://github.com/your-org/coronet/actions/workflows/codeql.yml/badge.svg)](https://github.com/your-org/coronet/actions/workflows/codeql.yml)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

`coronet` 是一个从零开始、基于 Linux `epoll` / `eventfd` / `timerfd` 构建的
**现代 C++20 高性能网络库**。它把 muduo 的 *one loop per thread* 架构与
C++20 协程（`co_await`）融合，为服务器开发者提供两套 API 风格：

- **回调式**（`MessageCallback`、`ConnectionCallback`）——和 muduo / Netty 类似；
- **协程式**（`co_await conn.read(...)`、`co_await sleep_for(...)`）——自然同
  步的代码形态。

## 特性

- **Linux 原生**：`epoll` LT 模式，`eventfd` 跨线程唤醒，`timerfd` 定时；
- **现代 C++20**：`std::jthread`、`std::span`、concepts、coroutines、`<=>`；
- **高性能**：
  - `accept4` + `SOCK_NONBLOCK|SOCK_CLOEXEC` 一次 syscall
  - `readv` 双缓冲避免中等报文第二次 syscall
  - write 快路径直写 fd，仅失败时回落 output buffer
  - `SO_REUSEPORT` 多线程 `Acceptor`
- **可观测**：异步 spdlog 日志、结构化错误码；
- **工程化**：CMake + Presets、FetchContent、ccache、Sanitizer、clang-tidy、
  cppcheck、Coverage (gcovr/lcov)、Doxygen、GitHub Actions、Dependabot。

详见 [docs/DEVELOPMENT_PLAN.md](docs/DEVELOPMENT_PLAN.md) 与
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)。

## 快速上手

```bash
# 安装系统依赖（Ubuntu 22.04+）
./scripts/install_deps_ubuntu.sh

# 配置 + 构建 + 测试（默认 preset）
./scripts/run_tests.sh gcc-debug

# 跑 echo server
./build/gcc-debug/bin/examples/coronet_echo_server 9981

# 另一个终端
nc 127.0.0.1 9981
hello<enter>
```

完整说明见 [docs/GETTING_STARTED.md](docs/GETTING_STARTED.md)。

## 极简示例

```cpp
#include "coronet/coronet.hpp"

int main() {
    coronet::log::init("echo", coronet::log::Level::info);

    coronet::event::EventLoop loop;
    coronet::tcp::TcpServer   server(
        &loop, coronet::net::InetAddress(9981), "Echo");

    server.set_message_callback(
        [](const coronet::TcpConnectionPtr& c, coronet::net::Buffer* buf,
           coronet::Timestamp) {
            c->send(buf->retrieve_all_as_string());
        });

    server.start();
    loop.loop();
}
```

## 模块一览

| 模块 | 说明 | 公共头 |
| --- | --- | --- |
| `base` | 基础工具（Timestamp, ThreadPool, …） | `coronet/base/*` |
| `log` | 异步 spdlog 封装 | `coronet/log/logger.hpp` |
| `net` | Socket / InetAddress / Buffer / endian | `coronet/net/*` |
| `event` | EventLoop / Channel / Poller / EpollPoller | `coronet/event/*` |
| `timer` | Timer / TimerQueue (timerfd) | `coronet/timer/*` |
| `tcp` | Acceptor / Connector / TcpConnection / TcpServer / TcpClient | `coronet/tcp/*` |
| `coro` | C++20 Task / Awaitables | `coronet/coro/*` |

## 项目结构

```
coronet/
├── cmake/                 可复用的 CMake 模块
├── docs/                  规划 / 架构 / 贡献 / 发布 文档
├── include/coronet/       公共头（按模块分目录）
├── src/                   实现（镜像 include/ 结构）
├── tests/                 单元 + 集成测试
├── benchmarks/            Google Benchmark 基准
├── examples/              echo server / client / chat
├── scripts/               build / format / lint / coverage / …
└── .github/workflows/     GitHub Actions CI / CD
```

## 开发路线

- **0.1** 脚手架（本次完成）
- **0.2** 事件引擎正式可用
- **0.3** TCP 基础版
- **0.4** 多线程 EventLoopPool
- **0.5** 定时器 API
- **0.6** C++20 协程适配
- **1.0** API 冻结，性能基线达成

详见 [docs/ROADMAP.md](docs/ROADMAP.md)。

## 贡献

欢迎！请阅读 [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md) 与
[docs/CODING_STYLE.md](docs/CODING_STYLE.md) 后提交 PR。

## 许可

[MIT](LICENSE) © 2026 coronet contributors

## 致谢

- [muduo](https://github.com/chenshuo/muduo) · 架构灵感
- [asio](https://think-async.com/Asio) · 协程化启发
- [spdlog](https://github.com/gabime/spdlog) · 异步日志
- [{fmt}](https://github.com/fmtlib/fmt) · 格式化
