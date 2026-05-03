# Benchmark 指南

> 本文聚焦 **Google Benchmark 微基准**。端到端网络压测（QPS / 延迟分布 /
> 扩展性 / 长稳）请参阅
> [`PERFORMANCE_TEST_PLAN.md`](./PERFORMANCE_TEST_PLAN.md)。

## 构建

```bash
cmake --preset bench
cmake --build --preset bench
./build/bench/bin/coronet_bench
```

默认 preset 启用 `-DCMAKE_BUILD_TYPE=Release -DCORONET_ENABLE_IPO=ON`，并关
掉测试目标加快构建。

## 常用过滤 / 输出

```bash
# 只跑 Buffer 相关
./coronet_bench --benchmark_filter="Buffer.*"

# JSON 报告
./coronet_bench --benchmark_format=json --benchmark_out=bench.json

# 重复 3 次取中位
./coronet_bench --benchmark_repetitions=3 --benchmark_report_aggregates_only=true
```

## 编写基准

1. 新增 `benchmarks/bench_<topic>.cpp`；
2. 在 `benchmarks/CMakeLists.txt` 的源列表添加；
3. 使用 `benchmark::DoNotOptimize(x)` 防止编译器消除测点。

示例：

```cpp
static void BM_Foo(benchmark::State& state) {
    for (auto _ : state) {
        // hot path
    }
}
BENCHMARK(BM_Foo)->Arg(64)->Arg(1024);
```

## 推荐的跑法

- 关闭 CPU 频率调节：`sudo cpupower frequency-set -g performance`
- `taskset -c 2 ./coronet_bench` 绑核降低抖动
- 系统负载 < 0.5，关闭 systemd-resolved、Dropbox 等后台进程

## 基线目标

详见 [ROADMAP.md](./ROADMAP.md) § 性能目标。每次 PR 触碰热路径时建议
附上 `coronet_bench` 的 JSON diff。
