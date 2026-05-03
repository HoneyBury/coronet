# 快速上手

本文档带你在 10 分钟内跑通 coronet 的构建、测试、示例。

## 系统要求

- Linux（内核 ≥ 5.4 以完整支持 `EPOLLRDHUP`、`timerfd` 等）
- GCC ≥ 11 **或** Clang ≥ 15
- CMake ≥ 3.22
- Ninja（可选但推荐）

一键安装 Ubuntu 依赖：

```bash
./scripts/install_deps_ubuntu.sh
```

## 克隆并构建

```bash
git clone https://github.com/your-org/coronet.git
cd coronet

# 用预设：GCC Debug + 测试
cmake --preset gcc-debug
cmake --build --preset gcc-debug -j

# 跑测试
ctest --preset gcc-debug
```

> 也可以直接用 `scripts/run_tests.sh gcc-debug`。

## 跑示例

```bash
# 终端 1
./build/gcc-debug/bin/examples/coronet_echo_server 9981

# 终端 2
nc 127.0.0.1 9981
hello<enter>
# <- echoed back
```

## 其它 preset 一览

| preset | 用途 |
| --- | --- |
| `gcc-debug`     | GCC Debug + tests（默认开发用） |
| `gcc-release`   | GCC Release + LTO |
| `clang-debug`   | Clang Debug + tests |
| `clang-release` | Clang Release + LTO |
| `asan`          | Clang + ASan + UBSan |
| `tsan`          | Clang + ThreadSanitizer |
| `coverage`      | GCC + gcov（跑 `scripts/coverage.sh`） |
| `tidy`          | clang-tidy as part of build |
| `bench`         | Release + Google Benchmark |

## 作为外部项目依赖

**方式 1：FetchContent**

```cmake
include(FetchContent)
FetchContent_Declare(
    coronet
    GIT_REPOSITORY https://github.com/your-org/coronet.git
    GIT_TAG        v0.1.0
)
FetchContent_MakeAvailable(coronet)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE coronet::coronet)
```

**方式 2：系统安装**

```bash
cmake --preset gcc-release
cmake --build --preset gcc-release
sudo cmake --install build/gcc-release
```

然后在你自己的 CMake 中：

```cmake
find_package(coronet 0.1 REQUIRED)
target_link_libraries(my_app PRIVATE coronet::coronet)
```

## 下一步

- 阅读 [ARCHITECTURE.md](./ARCHITECTURE.md) 理解内部设计；
- 阅读 [DEVELOPMENT_PLAN.md](./DEVELOPMENT_PLAN.md) 参与路线图；
- 阅读 [CONTRIBUTING.md](./CONTRIBUTING.md) 提交你的第一个 PR。
