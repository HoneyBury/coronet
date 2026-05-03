# 测试指南

## 结构

```
tests/
├── CMakeLists.txt            # 构建目标 coronet_tests
├── test_main.cpp              # gtest 入口 + 初始化日志
├── base/                      # Timestamp / ThreadPool ...
├── net/                       # Socket / InetAddress / Buffer / endian
├── event/                     # EventLoop / Channel
├── tcp/                       # TcpServer / TcpConnection lifecycle
└── integration/               # 端到端：echo round-trip ...
```

## 运行

```bash
# 全量
ctest --preset gcc-debug

# 按名筛选
ctest --preset gcc-debug -R '^Buffer\.'

# 仅失败
ctest --preset gcc-debug --rerun-failed --output-on-failure
```

## 写新测试

1. 在对应目录新建 `test_<feature>.cpp`；
2. 在 `tests/CMakeLists.txt` 的 `CORONET_TEST_SOURCES` 中登记；
3. 遵循命名 `FeatureName_CaseName`，保持 < 10 ms 快速；
4. 禁用 `sleep_for > 500ms`，用条件变量替代。

示例：

```cpp
TEST(Buffer, GrowsForLargeAppend) {
    Buffer b(64);
    const std::string big(10 * 1024, 'x');
    b.append(big);
    EXPECT_EQ(b.readable_bytes(), big.size());
}
```

## 集成测试

位于 `tests/integration/`，允许真实 socket 通信。

规则：

- 仅绑定 `127.0.0.1`；
- 端口用 `find_free_port()` 辅助函数动态分配；
- 超时 ≤ 120 s；
- 不要跑长连接 soak（那是 `stress/` 的职责）。

## 覆盖率

```bash
./scripts/coverage.sh
# 结果：build/coverage/coverage_report/index.html
```

CI 中由 `coverage.yml` 生成 gcovr XML → Codecov。

## Sanitizer

```bash
cmake --preset asan
cmake --build --preset asan -j
ctest --preset asan --output-on-failure

cmake --preset tsan
cmake --build --preset tsan -j
ctest --preset tsan --output-on-failure
```

常用环境变量：

```bash
export ASAN_OPTIONS='strict_string_checks=1:detect_leaks=1:halt_on_error=1'
export UBSAN_OPTIONS='print_stacktrace=1:halt_on_error=1'
export TSAN_OPTIONS='second_deadlock_stack=1:halt_on_error=1'
```

## Fuzz（规划中）

1.0 后将在 `fuzz/` 引入 libFuzzer 驱动，针对：

- HTTP/1.1 请求行解析器；
- InetAddress IPv4/IPv6 文本解析。
