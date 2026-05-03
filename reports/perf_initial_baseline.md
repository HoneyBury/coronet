# coronet 初次性能基线报告（阶段性）

> 时间：2026-05-04  
> 平台：Linux 6.8.0-107-generic，AMD Ryzen 7 9800X3D，8 CPU，`ulimit -n=1048576`  
> 构建：`gcc-release`（`-O3 -DNDEBUG -flto=auto`）  
> 说明：按当前任务要求，**已跳过 L4（24h 长稳）**，后续由你自行验证。

## 1) 测试边界与工具可用性

本轮执行层级：

- ✅ L0 微基准
- ✅ L1 Echo 吞吐/延迟
- ✅ L2 多核扩展
- ✅ L3 连接风暴
- ⏭️ L4 24h 长稳（按要求跳过）
- ✅ L5 协程 vs 回调
- ✅ L6 ASan/TSan 受载验证

环境工具状态：

- 可用：`taskset`, `perf`（但受 `perf_event_paranoid=4` 限制无法采样）
- 不可用：`wrk2`, `tcpkali`, `netperf`

因此 L1/L2/L5/L6 使用仓库内置压测脚本：

- `scripts/perf_echo_bench.py`
- `scripts/perf_conn_storm.py`

---

## 2) L0 微基准（Release，3 次重复取 median）

原始文件：

- `reports/perf_l0_bench.json`
- `reports/perf_l0_bench.txt`

关键结果（median）：

| 项目 | 结果 |
| --- | --- |
| `BM_BufferAppendSmall/64` | 18.298 ns |
| `BM_BufferAppendSmall/1024` | 20.635 ns |
| `BM_BufferAppendSmall/16384` | 230.567 ns |
| `BM_BufferAppendRetrieve/64` | 1.291 ns |
| `BM_BufferAppendRetrieve/1024` | 6.057 ns |
| `BM_BufferAppendRetrieve/16384` | 132.803 ns |
| `BM_BufferAppendRetrieve/262144` | 2004.468 ns |
| `BM_EventLoopWakeupRoundtrip` | 41428.896 ns（约 41.43 µs） |
| `BM_TimerAddFromOtherThread` | 410.397 ns |

---

## 3) L1 Echo 吞吐 / 延迟（1 I/O 线程）

服务：

```bash
./build/gcc-release/bin/examples/coronet_echo_server 10081 1
```

客户端：

```bash
./scripts/perf_echo_bench.py \
  --port 10081 \
  --threads 8 \
  --connections-per-thread 16 \
  --payload-bytes 128 \
  --duration 15
```

结果（`reports/perf_l1_echo_1thread.txt`）：

- QPS: **12444.06**
- failures: **0**
- latency:
  - p50: **405.84 µs**
  - p90: **1453.19 µs**
  - p99: **3129.39 µs**
  - p99.9: **4892.95 µs**

`perf stat` 说明：

- 受主机安全策略限制（`perf_event_paranoid=4`），无法采集 cycles/instructions。  
  详情见 `reports/perf_l1_echo_1thread_perfstat.stderr`。

---

## 4) L2 多核扩展性（1/2/4/8 I/O 线程）

固定客户端负载：

- `threads=8`
- `connections-per-thread=16`
- `payload=128 B`
- `duration=12 s`

结果：

| I/O 线程数 | QPS | p50(µs) | p99(µs) | 相对 1 线程 |
| :-: | ---: | ---: | ---: | ---: |
| 1 | 12920.53 | 385.94 | 3194.36 | 1.00x |
| 2 | 10805.77 | 496.43 | 3238.98 | 0.84x |
| 4 | 10972.81 | 519.71 | 3171.24 | 0.85x |
| 8 | 11653.43 | 494.31 | 2939.24 | 0.90x |

原始文件：

- `reports/perf_l2_scale_t1.txt`
- `reports/perf_l2_scale_t2.txt`
- `reports/perf_l2_scale_t4.txt`
- `reports/perf_l2_scale_t8.txt`

结论：

- 当前压测器为 Python 线程模型，在该环境中客户端可能先到瓶颈；
- 未观察到服务端线程数增加带来线性提升，需后续用 `wrk2/tcpkali` 或 C++ 压测器复测。

---

## 5) L3 连接风暴（连接建立能力）

服务：

```bash
./build/gcc-release/bin/examples/coronet_echo_server 10200 4
```

客户端：

```bash
./scripts/perf_conn_storm.py \
  --port 10200 \
  --target-connections 20000 \
  --hold-seconds 5
```

结果（`reports/perf_l3_conn_storm.txt`）：

- target: 20000
- connected: **19998**
- failed: **2**
- connect_elapsed_s: 5.482
- connect_rate: **3647.82 conn/s**

---

## 6) L5 协程路径 vs 回调路径

同样负载：

- `threads=8`
- `connections-per-thread=16`
- `payload=128 B`
- `duration=12 s`

结果：

| 版本 | QPS | p50(µs) | p99(µs) | p99.9(µs) |
| --- | ---: | ---: | ---: | ---: |
| 回调版 `coronet_echo_server` | 12458.99 | 413.06 | 3227.71 | 4865.58 |
| 协程版 `coronet_coro_echo` | 9394.82 | 543.78 | 3799.36 | 6266.03 |

原始文件：

- `reports/perf_l5_callback.txt`
- `reports/perf_l5_coroutine.txt`

阶段结论：

- 协程版当前 QPS 约为回调版的 **75.4%**；
- 尾延迟（p99/p99.9）高于回调版，属于后续优化对象（awaitable/调度/系统调用路径）。

---

## 7) L6 Sanitizer 受载验证

### ASan + UBSan

- 服务：`build/asan-gcc/bin/examples/coronet_echo_server`
- 负载：`threads=4`, `connections-per-thread=8`, `duration=8s`
- 结果：`reports/perf_l6_asan_load.txt`
  - QPS: 19686.28
  - failures: 0
  - `bench_exit=0`
  - 未检测到 `AddressSanitizer` / `runtime error` 报告

### TSan

- 服务：`setarch -R build/tsan-gcc/bin/examples/coronet_echo_server`
- 负载同上
- 结果：`reports/perf_l6_tsan_load.txt`
  - QPS: 11290.77
  - failures: 0
  - `bench_exit=0`
  - 未检测到 `ThreadSanitizer` race 报告

---

## 8) 本轮总结（含跳过项）

1. 协议扩展文档已完成并提交（纯文档，无代码实现）。
2. 性能验证已执行 L0/L1/L2/L3/L5/L6。
3. **L4（24h 长稳）按要求跳过**，后续由你执行长期压测。
4. 当前结果可作为“初始基线”，但因缺少 `wrk2/tcpkali/netperf` 与 `perf stat` 采样权限，  
   建议下一轮在完整工具环境中复测并对齐 `docs/PERFORMANCE_TEST_PLAN.md` 的事实标准。
