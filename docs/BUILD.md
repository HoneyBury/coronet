# 构建说明

## 支持的工具链

| 工具 | 最低版本 | CI 覆盖 |
| --- | :-: | :-: |
| GCC | 11 | ✅ (11, 12, 13) |
| Clang | 15 | ✅ (15, 16) |
| CMake | 3.22 | ✅ (3.22+) |
| Ninja | 1.10 | ✅ |
| Linux kernel | 5.4 | – |

## 构建选项一览

| 选项 | 默认 | 含义 |
| --- | :-: | --- |
| `CORONET_BUILD_TESTS` | ON | 构建单元 + 集成测试 |
| `CORONET_BUILD_EXAMPLES` | ON | 构建 echo/chat 示例 |
| `CORONET_BUILD_BENCHMARKS` | OFF | 构建 Google Benchmark |
| `CORONET_BUILD_DOCS` | OFF | 生成 Doxygen 文档（需 doxygen+graphviz） |
| `CORONET_ENABLE_COVERAGE` | OFF | gcov instrumentation + `coverage` target |
| `CORONET_ENABLE_CLANG_TIDY` | OFF | 编译时运行 clang-tidy |
| `CORONET_ENABLE_CPPCHECK` | OFF | 编译时运行 cppcheck |
| `CORONET_ENABLE_IPO` | OFF | 打开 LTO |
| `CORONET_WARNINGS_AS_ERRORS` | ON | 把警告当错误 |
| `CORONET_SANITIZER` | ""    | 分号分隔：`address;undefined`、`thread`、`memory`、`leak` |

示例：

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCORONET_SANITIZER="address;undefined" \
  -DCORONET_WARNINGS_AS_ERRORS=OFF
cmake --build build -j
```

## 离线 / 受限网络

FetchContent 默认会从 GitHub 拉取 fmt、spdlog、googletest、benchmark。
如果你的 CI 环境没有外网：

1. 预先把它们 clone 到本地；
2. 指定 `-DCORONET_DEPS_SOURCE_DIR=/path/to/deps`，其中应包含子目录
   `fmt/`, `spdlog/`, `googletest/`, `benchmark/`。

## ccache

所有 preset 都兼容 ccache：

```bash
export CMAKE_C_COMPILER_LAUNCHER=ccache
export CMAKE_CXX_COMPILER_LAUNCHER=ccache
cmake --preset gcc-debug
```

CI 中通过 [hendrikmuhs/ccache-action](https://github.com/hendrikmuhs/ccache-action) 自动启用。

## 构建 Doxygen 文档

```bash
sudo apt-get install -y doxygen graphviz
cmake -S . -B build-docs -DCORONET_BUILD_DOCS=ON
cmake --build build-docs --target docs
xdg-open build-docs/docs/html/index.html
```

## 安装

```bash
cmake --preset gcc-release
cmake --build --preset gcc-release
cmake --install build/gcc-release --prefix /usr/local
```

产物：

```
/usr/local/include/coronet/...
/usr/local/lib/libcoronet.a
/usr/local/lib/cmake/coronet/{coronetConfig.cmake, coronetTargets.cmake}
```
