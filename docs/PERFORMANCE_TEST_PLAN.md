# coronet 性能测试规划（Performance Test Plan）

> 本文件是 coronet **公开发布前**必须走完的性能验证流程的唯一事实来源。
> 所有数字都需要 **可复现**、**多次稳定**、**与业界横向对比**。

## 目录

- [1. 目标与范围](#1-目标与范围)
- [2. 业界事实标准指标](#2-业界事实标准指标)
- [3. 基准环境（硬件 / OS / 工具链）](#3-基准环境硬件--os--工具链)
- [4. 被测对象矩阵](#4-被测对象矩阵)
- [5. 测试分层与具体步骤](#5-测试分层与具体步骤)
- [6. 对比基准（Reference Stacks）](#6-对比基准reference-stacks)
- [7. 数据采集 / 统计方法](#7-数据采集--统计方法)
- [8. 回归门禁（CI Gate）](#8-回归门禁ci-gate)
- [9. 验收标准（Exit Criteria）](#9-验收标准exit-criteria)

---

## 1. 目标与范围

**目标**：量化 coronet 在 Linux / epoll 栈上的吞吐、延迟、可扩展性和资源占用，
证明其性能处于同类库（muduo、boost::asio、libuv）的主流水平，并为后续
协议层（HTTP / RPC）提供有说服力的底层数字。

**范围**：

1. **微基准**（单进程内）—— Buffer、Timer、EventLoop 唤醒、协程切换。
2. **单机网络基准** —— loopback 下的 Echo / Ping-Pong / HTTP-like。
3. **多核可扩展性** —— EventLoopThreadPool 随核数变化曲线。
4. **长稳** —— 24 h 持续压测，内存 / fd / RSS 曲线。
5. **与参考栈对比** —— 在完全相同环境下跑 muduo 和 libuv 的等价示例。

**显式不在范围**（v1.0）：

- 公网 / 跨机房 / 抖动 RTT 场景（留给部署期）；
- TLS / 加密协议（尚未实现）；
- Windows / macOS（非目标平台）。

---

## 2. 业界事实标准指标

下表是 **必采集** 的核心指标，命名尽量与
[`wrk`](https://github.com/wg/wrk) / [`tech-empower-benchmarks`](https://www.techempower.com/benchmarks/)
/ Netty / muduo 对齐，便于横向引用。

| 分类 | 指标 | 单位 | 说明 / 统计口径 |
| --- | --- | :-: | --- |
| **吞吐** | **QPS**（Queries/Req Per Second） | req/s | 每秒完成的完整请求数；Echo 中 1 req = 1 次来回 |
| | **Throughput (goodput)** | MB/s 或 Gb/s | 应用层有效字节速率（不含 TCP/IP 头） |
| | **Accept rate** | conn/s | 新连接接入速率（连接风暴场景） |
| **延迟** | **P50 / P90 / P99 / P99.9 latency** | µs | 完整 ping-pong 延迟分布，HdrHistogram 精度 ≤ 1 µs |
| | **Mean / StdDev** | µs | 仅作辅助，不作为决策 |
| | **Tail latency ratio** | — | P99 / P50 <= 10 视为"低毛刺" |
| **可扩展性** | **Concurrency** | # | 单节点同时在线连接数上限（含保活） |
| | **Scalability factor** | × | N 核 QPS ÷ 1 核 QPS，理想 ≈ N |
| | **CPU efficiency** | cycles/req | `perf stat` 的 cpu-cycles / QPS |
| **资源** | **RSS / VmSize** | MiB | 长稳期间 resident + virtual 峰值 |
| | **fd count** | # | 峰值打开文件描述符数 |
| | **Syscall rate** | k/s | `strace -c` 或 `perf trace` 的 epoll_wait / read / write 频率 |
| | **Context switches** | /s | `pidstat -w` voluntary + involuntary |
| **正确性** | **Packet-loss / reorder** | — | 应用层校验码不匹配率（必须为 0） |
| | **Error rate** | ‰ | 断连、超时、EAGAIN 饱和率（应 < 0.1‰） |

### 2.1 性能工程铁律

1. **所有延迟必须用 HdrHistogram**（`wrk2` 内置；C++ 有
   [HdrHistogram_c](https://github.com/HdrHistogram/HdrHistogram_c)）。
   直接计算平均值/标准差在长尾面前毫无意义。
2. **永远不要在 Debug 构建上做性能测试**。Release + `-O3 -DNDEBUG` 是基线；
   LTO / PGO 作为可选增强项。
3. **开启并记录 CPU 频率策略**（`performance` governor）、透明大页、THP
   设置；禁用 turbo 时单独记录数据集。
4. **coordinated omission** 要么消除（`wrk2` + 固定速率）、要么在结果里
   显式标注。
5. **至少 3 次独立运行**，取中位数；置信区间写入报告。

---

## 3. 基准环境（硬件 / OS / 工具链）

### 3.1 参考硬件 A — 开发机（本地 repro）

| 组件 | 规格 |
| --- | --- |
| CPU | Intel i9 / AMD Ryzen 7，≥ 8 core，≥ 4.5 GHz boost |
| 内存 | ≥ 32 GiB DDR5 |
| 网卡 | 回环即可 |
| 存储 | NVMe SSD（不影响网络跑分，但避免 I/O 干扰） |
| OS | Ubuntu 24.04 LTS，kernel 6.8+ |

### 3.2 参考硬件 B — 云性能机（正式报告）

| 组件 | 规格 |
| --- | --- |
| 实例 | AWS `c7i.8xlarge` / Azure `Fv2-16` / 物理 2×Xeon Gold |
| CPU | 32 vCPU，≥ 3.0 GHz base |
| 内存 | 64 GiB |
| 网卡 | 25 Gbps（跨机场景） |
| OS | Ubuntu 24.04 LTS |

### 3.3 系统调优清单

每次运行前执行 `scripts/perf_tune.sh`（待补），内容包含：

```bash
# CPU
sudo cpupower frequency-set -g performance
echo never | sudo tee /sys/kernel/mm/transparent_hugepage/enabled
# Network
sudo sysctl -w net.core.somaxconn=65535
sudo sysctl -w net.ipv4.tcp_max_syn_backlog=65535
sudo sysctl -w net.ipv4.tcp_tw_reuse=1
sudo sysctl -w net.core.rmem_max=16777216
sudo sysctl -w net.core.wmem_max=16777216
# Limits
ulimit -n 1048576
# IRQ affinity (if multi-NIC)
# sudo ./scripts/set_irq_affinity.sh
```

记录到报告的环境章节：`uname -a`、`lscpu`、`free -h`、`ulimit -a`、
`sysctl net.ipv4.*`、`/proc/sys/kernel/sched_*`。

### 3.4 工具链

| 工具 | 版本 | 用途 |
| --- | --- | --- |
| GCC | 13.3+ | Release 基线 |
| Clang | 18+ | 交叉验证 + LTO/ThinLTO |
| CMake | 3.22+ | 构建 |
| `wrk2` | latest | 固定速率 HTTP/TCP 压测 + HdrHistogram |
| `tcpkali` | latest | TCP 长连接洪泛 / 吞吐 |
| `rpc-perf` | latest | RPC 风格 request-response |
| `netperf` | 2.7+ | TCP_RR / TCP_STREAM 黄金参考 |
| `perf` | 6.8+ | CPU profile + 硬件计数器 |
| `bpftrace` | 0.20+ | epoll / syscall 延迟分布 |
| `flamegraph.pl` | — | 火焰图 |
| `Google Benchmark` | 1.8+ | 微基准（已集成 `benchmarks/`） |

---

## 4. 被测对象矩阵

| 编号 | 被测对象 | 构建 | 线程模型 |
| :-: | --- | --- | --- |
| C-R1 | `coronet_bench`（微基准） | Release | 单线程 |
| C-E1 | `coronet_echo_server` | Release | 1 I/O 线程 |
| C-E4 | `coronet_echo_server` | Release | 4 I/O 线程 |
| C-E8 | `coronet_echo_server` | Release | 8 I/O 线程 |
| C-E16 | `coronet_echo_server` | Release | 16 I/O 线程 |
| C-CE | `coronet_coro_echo` | Release | 1 I/O 线程（协程版） |
| C-LTO | 任一上述 | Release + LTO | 对应 |
| C-PGO | 任一上述 | Release + PGO | 对应 |

参考栈（同一环境、同一客户端、同一参数跑）：

| 编号 | 名称 | 版本 |
| :-: | --- | --- |
| R-M1 | muduo echo_server | latest |
| R-LU | libuv echo | latest |
| R-AS | boost::asio echo | boost 1.86+ |
| R-NE | Netty echo（Java） | 4.1+（可选，作为 JVM 参考） |

---

## 5. 测试分层与具体步骤

### 5.1 第 0 层：微基准（Google Benchmark）

**目的**：验证热路径（Buffer / Timer / queue_in_loop / 协程切换）没有
性能回退。

**前置**：

```bash
cmake --preset bench          # Release + -O3
cmake --build --preset bench --target coronet_bench
```

**步骤**：

1. 执行三次，每次 ≥ 5 s，记录 `--benchmark_format=json`：

   ```bash
   for i in 1 2 3; do
     taskset -c 2 ./build/bench/bin/coronet_bench \
       --benchmark_min_time=5s \
       --benchmark_repetitions=3 \
       --benchmark_out=bench_run_$i.json \
       --benchmark_out_format=json
   done
   ```

2. 用 `scripts/bench_compare.py`（待补）对比历史基线 JSON，允许阈值
   **± 5 %**。

**关注指标**：

| Case | 指标 | 期望量级（参考开发机） |
| --- | --- | --- |
| `BM_BufferAppendSmall/1024` | ns/op | ≤ 150 ns |
| `BM_BufferAppendRetrieve/16384` | bytes/s | ≥ 50 GiB/s |
| `BM_EventLoopWakeupRoundtrip` | ns/op | ≤ 5 µs（Release） |
| `BM_TimerAddFromOtherThread` | ns/op | ≤ 1 µs |

> 新增一个 `bench_coroutine.cpp`（待补），衡量 `sleep_for(0)` + `co_await`
> 的裸切换成本，目标 ≤ 200 ns/op（Release）。

### 5.2 第 1 层：单机 Echo 吞吐 / 延迟（核心基准）

**目的**：与 muduo、libuv 等对比，给出"同等条件下"的 QPS 和延迟分布。

**前置**：

```bash
cmake --preset gcc-release
cmake --build --preset gcc-release --target coronet_echo_server
```

**步骤**（固定速率，避免 coordinated omission）：

1. 启动服务端（核绑定）：

   ```bash
   taskset -c 0 ./build/gcc-release/bin/examples/coronet_echo_server \
     10007 4 >/tmp/coronet_srv.log 2>&1 &
   ```

2. 用 `tcpkali` 做吞吐曲线：

   ```bash
   for CONN in 128 512 2048 8192 32768; do
     tcpkali -c "$CONN" -T 30s --message-rate 100000 \
       -m "$(printf 'X%.0s' {1..128})\r\n" 127.0.0.1:10007 \
       > run_c${CONN}.txt
   done
   ```

3. 用 `wrk2` 做延迟分布（固定 QPS 发压 → HdrHistogram）：

   ```bash
   for RATE in 50k 100k 200k 400k; do
     wrk2 -t8 -c256 -d60s -R"$RATE" -L \
       http://127.0.0.1:10007/ > wrk2_${RATE}.txt    # 需要 HTTP 版 echo 或
                                                       # netperf TCP_RR 替代
   done
   ```

   > Echo 协议下用自研发压器 `scripts/echo_bencher` (待补)，内部复用
   > `HdrHistogram`，输出 P50/P90/P99/P99.9。

4. `netperf` 黄金参考（与业界对齐）：

   ```bash
   netperf -H 127.0.0.1 -t TCP_RR -l 30 -- -r 128,128 -o P99_LATENCY
   netperf -H 127.0.0.1 -t TCP_STREAM -l 30 -- -m 16384
   ```

5. 数据整理为 `reports/echo_<date>.md`，包含：

   - 单核 QPS、P50、P99、P99.9；
   - 每个线程数对应的最大 QPS；
   - 连接数 × QPS 曲线图；
   - 与参考栈的柱状对比。

**验收量级**（Release，开发机 A 参考值）：

| 场景 | 期望值 | 说明 |
| --- | --- | --- |
| 1 线程 · 128B echo · 128 连接 | ≥ **300 k QPS** | 单核基准 |
| 4 线程 · 128B echo · 4k 连接 | ≥ **1.2 M QPS** | 近线性扩展 |
| 1 线程 · 16 KiB echo | ≥ **3 GiB/s** | 带宽受限 |
| P99 latency @ 50 % 负载 | ≤ **200 µs** | loopback |
| P99.9 latency @ 50 % 负载 | ≤ **1 ms** | 无阻塞 / 无 GC |

### 5.3 第 2 层：多核可扩展性

**目的**：量化 `EventLoopThreadPool` 的线性度，找瓶颈。

**步骤**：

1. 用同一负载（固定 256 连接、32k msg/s per conn），线程数从 1 ~ 16 线性
   扫描；
2. 每档运行 3 × 30 s，取中位数 QPS；
3. 绘制 "QPS / Ideal(N×QPS₁)" 折线图，目标：

   | 线程数 | 理想 | 实际目标 |
   | :-: | :-: | :-: |
   | 2 | 2.0× | ≥ 1.85× |
   | 4 | 4.0× | ≥ 3.5× |
   | 8 | 8.0× | ≥ 6.5× |
   | 16 | 16.0× | ≥ 12.0× |

4. 若线性度 < 目标，用 `perf top -g` + `bpftrace -e 'tracepoint:sched:sched_switch'`
   找热点（通常是锁争用 / false sharing / 单一 acceptor 瓶颈）。

### 5.4 第 3 层：连接风暴 / 可连接性上限

**目的**：验证 EMFILE、backlog、accept 路径在极端情况下的稳健性。

**步骤**：

1. `ulimit -n 1048576`；
2. 用 `tcpkali -c 500000 --channel-lifetime 3600` 建立 50 万长连接；
3. 观测：
   - 每秒新增 QPS 是否下降（说明 accept 被阻塞）；
   - RSS / fd / `/proc/<pid>/status` 曲线；
   - 日志中是否出现 EMFILE（必须触发 idle_fd 回退 → 连接仍可建立）。

**验收**：

- 50 万并发连接下 P99 延迟增加 ≤ 3×；
- RSS / connection ≤ **12 KiB**（含 Channel + Buffer + 内核 socket 缓冲）。

### 5.5 第 4 层：长稳（Soak / 24 h）

**目的**：抓漏内存、fd 泄漏、定时器堆积。

**步骤**：

1. 固定 10 k 连接、20 k msg/s per conn，总速率 200 k QPS；
2. 连续跑 24 h，每 5 min 采集一次：
   - RSS（`ps -o rss`）、VmSize；
   - fd 数量（`ls /proc/<pid>/fd | wc -l`）；
   - `/proc/<pid>/sched` 的 `nr_voluntary_switches`；
   - 系统日志有无 OOM / kill。
3. 最终：

   | 指标 | 验收 |
   | --- | :-: |
   | RSS 24 h 增长 | ≤ 2 % |
   | fd 数 24 h 增长 | = 0（稳态） |
   | QPS 下降 | ≤ 1 % |
   | error rate | < 0.01‰ |

### 5.6 第 5 层：协程路径专项

**目的**：证明 `co_await fd_readable / fd_writable` 不会引入可察觉的开销。

**步骤**：

1. 启动 `coronet_coro_echo` 和 `coronet_echo_server` 各一份；
2. 同负载（128 连接、固定速率）对比：
   - QPS 相差 ≤ **5 %**；
   - P99 延迟相差 ≤ **10 %**；
3. 在 `bench_coroutine.cpp` 中测量单次 `co_await sleep_for(0)` 的往返
   时间，期望 ≤ 200 ns。

### 5.7 第 6 层：Sanitizer / 正确性压测

**目的**：性能测试前必跑，确保热路径没有未被单测覆盖的 UB / 竞争。

**步骤**：

1. `asan-gcc` + `tsan-gcc` 下跑 5 min 的压测（降速 1/10）；
2. 任一 sanitizer 报错即阻塞正式性能跑分；
3. 记录 TSan 需用 `setarch -R` 绕开 ASLR mapping 限制。

---

## 6. 对比基准（Reference Stacks）

每份性能报告都必须包含至少两个参考栈的同场景对比，统一为：

```text
+----------------+------------+------------+------------+------------+
|  Library       |  QPS (k)   |  P50 (µs)  |  P99 (µs)  |  CPU (%)   |
+----------------+------------+------------+------------+------------+
|  coronet       |    ...     |    ...     |    ...     |    ...     |
|  muduo         |    ...     |    ...     |    ...     |    ...     |
|  libuv         |    ...     |    ...     |    ...     |    ...     |
|  boost::asio   |    ...     |    ...     |    ...     |    ...     |
+----------------+------------+------------+------------+------------+
```

**原则**：

1. 参考栈也用 Release + `-O3`，工具链一致；
2. 代码量、线程模型、TCP 选项（TCP_NODELAY / SO_REUSEPORT）必须一致；
3. 跑完用 `diff` 贴上每一方的关键 socket setsockopt 列表，避免作弊。

---

## 7. 数据采集 / 统计方法

### 7.1 采集脚本（待补）

- `scripts/perf_run.sh <scenario>`：封装 taskset + tune + 启动 + 发压；
- `scripts/perf_collect.sh`：每秒抓一次 `/proc/<pid>/{stat,status,io}` 和
  `perf stat -p <pid> -d -d -d`；
- `scripts/perf_report.py`：汇总三次 run 的 JSON，输出
  `reports/perf_<date>_<scenario>.md` 和
  `reports/perf_<date>_<scenario>.svg`。

### 7.2 统计

- **中位数** 作为代表值，**IQR**（25–75 %）作为误差条；
- **HdrHistogram** 输出 P50 / P75 / P90 / P99 / P99.9 / P99.99；
- **3σ** 判定异常 run：若某次与其他两次中位数偏差 > 3σ，丢弃并重跑。

### 7.3 可视化

- 吞吐随连接数：**折线图** + 误差条；
- 延迟分布：**对数坐标 HdrHistogram 曲线**；
- 扩展性：**折线图** + 理想线 `y = N × x₁`；
- 资源曲线：**堆叠图**（RSS + fd + cpu）。

---

## 8. 回归门禁（CI Gate）

CI pipeline 新增 `perf-smoke` 任务（不阻塞主流程，但日常产出曲线）：

```yaml
# .github/workflows/perf-smoke.yml  (规划)
jobs:
  smoke:
    runs-on: self-hosted-perf
    steps:
      - uses: actions/checkout@v4
      - run: cmake --preset gcc-release
      - run: cmake --build --preset gcc-release --parallel
      - run: ./scripts/perf_smoke.sh   # 30 s 的 1-core 轻量跑
      - uses: actions/upload-artifact@v4
        with: { name: perf-smoke, path: reports/ }
```

**门禁规则（v1.0 冻结后启用）**：

| 指标 | 回退阈值 | 行为 |
| --- | :-: | --- |
| 单核 Echo QPS | < -5 % vs 上周中位数 | 警告 |
| 单核 Echo QPS | < -10 % | **失败** |
| P99 latency | > +15 % | 警告 |
| P99 latency | > +30 % | **失败** |
| RSS / conn | > +10 % | 警告 |

---

## 9. 验收标准（Exit Criteria）

coronet v1.0 发布 **必须** 同时满足：

1. 第 0 层微基准 ≥ 表 5.1 目标值；
2. 第 1 层单核 Echo QPS ≥ **300 k**（Release，128 B，128 conn）；
3. 第 2 层 8 线程扩展性 ≥ **6.5 × 单核**；
4. 第 3 层 50 万长连接保持 P99 ≤ 3 × baseline；
5. 第 4 层 24 h 长稳 RSS 增长 ≤ 2 %，fd 无泄漏；
6. 第 5 层协程版 vs 回调版 QPS 差 ≤ 5 %；
7. 第 6 层 ASan / TSan 在压测流量下 5 min 无告警；
8. 与 muduo、libuv 至少一个指标持平或领先，其余指标相差 ≤ 15 %；
9. 所有以上数据均有 **3 次独立 run**、**中位数**、**置信区间**，归档到
   `reports/v1.0-release/`。

---

## 附录 A · 标准命令速查

```bash
# 发 N=100 k 连接 1 KiB × 60 s
tcpkali -c 100000 -T 60s -m 'A%{1024}' 127.0.0.1:10007

# HdrHistogram 固定速率 200 k QPS
wrk2 -t8 -c256 -d60s -R200k -L http://127.0.0.1:10007/

# TCP_RR 黄金参考
netperf -H 127.0.0.1 -t TCP_RR -l 60 -- -r 128,128 -o P50_LATENCY,P99_LATENCY,THROUGHPUT

# 热点 profile
sudo perf record -F 999 -p "$(pidof coronet_echo_server)" -g -- sleep 30
sudo perf script | stackcollapse-perf.pl | flamegraph.pl > cpu.svg

# epoll 延迟分布
sudo bpftrace -e '
  tracepoint:syscalls:sys_enter_epoll_wait { @start[tid] = nsecs; }
  tracepoint:syscalls:sys_exit_epoll_wait /@start[tid]/ {
    @lat_us = hist((nsecs - @start[tid]) / 1000); delete(@start[tid]);
  }'
```

## 附录 B · 报告模板（摘录）

```markdown
# coronet <version> 性能报告

## 1. 环境
- Hardware: <cpu> / <mem> / <nic>
- OS / Kernel: <uname -a>
- Compiler / Flags: <compiler --version> / <-O3 -DNDEBUG>
- Tuning: <performance governor / THP never / ...>

## 2. 微基准
<table from bench JSON>

## 3. Echo 吞吐
<QPS vs connection count chart>

## 4. Echo 延迟
<HdrHistogram curve>

## 5. 扩展性
<scalability chart>

## 6. 长稳 (24h)
<RSS/fd/QPS curves>

## 7. 与参考栈对比
<comparison table>

## 8. 结论 & 已知问题
```
