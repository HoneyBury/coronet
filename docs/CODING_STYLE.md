# coronet 编码风格

本项目默认风格由 `.clang-format` 与 `.clang-tidy` 机器强制执行，这里
记录那些格式化工具无法表达的约定。

## 语言特性

- **标准**：C++20（`-std=c++20 -fno-exceptions 则不支持`；本项目启用异常）。
- **异常**：使用，但仅限错误路径（构造函数失败、协议违反等）；热路径零
  throw。用户回调可以抛异常，coronet 会 catch 并 `CORONET_ERROR` 打日志
  后丢弃。
- **RTTI**：默认启用。
- **并发**：优先 `std::jthread` / `std::stop_token` / `std::atomic`；绝不
  手写 `pthread_create`。

## 头文件

- 统一 `#pragma once`，禁用 include guard 宏。
- 包含顺序（由 clang-format `IncludeBlocks: Regroup` 强制）：
  1. 自身对应的 `.hpp`（在 `.cpp` 中必须第一项）
  2. 本项目其它 `coronet/...`
  3. 系统 C 头（`<arpa/inet.h>` 等）
  4. 第三方库（spdlog、fmt、gtest ...）
  5. 标准库 `<...>`
- 公共头文件只包含"自洽"所需的最少依赖；其余前置声明。

## 命名

| 种类 | 规则 | 例 |
| --- | --- | --- |
| 命名空间 | `lower_case`，层级 `coronet::event` | `coronet::tcp` |
| 类 / 结构 / 枚举 | `CamelCase` | `TcpServer`, `ThreadPool` |
| 函数 / 方法 | `lower_case` | `run_in_loop()` |
| 变量 / 参数 | `lower_case` | `event_loop`, `listen_addr` |
| 私有成员 | `lower_case_` | `poller_`, `channels_` |
| 常量 / `constexpr` | `kCamelCase` | `kReadEvent`, `kMaxRetryDelayMs` |
| 宏 | `CORONET_UPPER_CASE` | `CORONET_UNLIKELY` |
| 模板参数 | `CamelCase` | `template <class T>` |

## 指针与引用

- 优先使用**值或引用**；智能指针仅在所有权需要共享时使用。
- `std::unique_ptr<T>` 表达独占所有权；`std::shared_ptr<T>` 表达共享。
- 函数返回原始指针表示**非拥有 / 可能为空**。

## 错误处理

- 系统 API 失败 → 立即 `CORONET_ERROR("foo() failed: {}", strerror(errno))`，
  并用返回值传播（例如 `bool Socket::bind()`）。
- 致命错误 → `CORONET_CRITICAL` + `std::abort()`（例如 `epoll_create1` 失败）。
- 公共 API 避免 silent failure：要么返回 `bool`/`std::expected`，要么抛异常。

## 注释

- Doxygen 风格 `///`；`@param`, `@return`, `@note`, `@warning`。
- **禁用**叙述性重复注释（e.g. `// increment counter`）；只解释 *why* 而
  非 *what*。
- 每个公共头文件顶部加 SPDX 许可证标识：
  ```cpp
  // SPDX-License-Identifier: MIT
  ```

## 目录层级约定

```
include/coronet/<module>/<name>.hpp    公共头文件
src/<module>/<name>.cpp                 实现
tests/<module>/test_<name>.cpp         单元测试
benchmarks/bench_<feature>.cpp         基准
examples/<name>/main.cpp               示例
```

## Git 提交

[Conventional Commits](https://www.conventionalcommits.org/zh-hans/v1.0.0/)：

```
<type>(<scope>): <short summary>

<body>

<footer>
```

`<type>` ∈ `feat | fix | refactor | perf | test | docs | build | ci | chore`  
`<scope>` = 模块名（base / net / event / tcp / coro / build / ci / docs）

示例：

```
feat(event): add IoUringPoller experimental backend

Implements a parallel Poller using liburing ≥ 2.4. Opt-in via
CORONET_POLLER=iouring, defaults to epoll.

Closes #123
```

## 测试

- 每个 `TEST_F` / `TEST` 名字应当能独立阅读：`XxxFeature_YyyCase`。
- 禁用 `sleep_for` 超过 500 ms；使用条件变量 / 轮询 + 超时替代。
- 多线程测试必须在 ASan + TSan 下通过。
