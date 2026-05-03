# coronet 协议扩展设计说明（Protocol Extensions）

> 本文档描述 coronet 在 TCP/UDP 之上的协议扩展路线与分层设计，包含
> HTTP / WebSocket / RPC / UDP 可靠传输（RUDP）等。
> **本文件仅为设计说明，不包含任何实现代码。**

## 目录

- [1. 目标与原则](#1-目标与原则)
- [2. 分层模型与模块边界](#2-分层模型与模块边界)
- [3. TCP 协议扩展：HTTP / WS / RPC](#3-tcp-协议扩展http--ws--rpc)
- [4. UDP 协议扩展：可靠传输（RUDP）](#4-udp-协议扩展可靠传输rudp)
- [5. 安全与传输层策略（TLS/DTLS/QUIC）](#5-安全与传输层策略tlsdtlsquic)
- [6. 统一观测与可运维性要求](#6-统一观测与可运维性要求)
- [7. 里程碑与交付清单（文档级）](#7-里程碑与交付清单文档级)
- [8. 风险、取舍与兼容策略](#8-风险取舍与兼容策略)

---

## 1. 目标与原则

### 1.1 总目标

在保持 coronet 核心（EventLoop + TcpConnection + Coroutine Awaitable）简洁与高性能的前提下，
构建一套可演进的协议层：

1. TCP：支持 HTTP/1.1、WebSocket、可扩展 RPC。
2. UDP：支持可靠传输子层（RUDP），满足消息有序、重传、流控、拥塞控制需求。
3. 安全：明确 TLS/DTLS/QUIC 的接入边界，不把密钥细节泄漏到核心网络层。

### 1.2 设计原则

1. **协议层与传输层解耦**：`tcp/udp` 模块只提供可靠数据交付语义，不内嵌 HTTP/WS 业务逻辑。
2. **状态机优先**：所有协议实现先定义 RFC 对齐状态机，再讨论 API。
3. **零拷贝优先，必要拷贝可解释**：每一次复制都要说明其收益（安全边界、碎片重组等）。
4. **协程 / 回调双栈并存**：协议层 API 同时支持 callback 风格与 `co_await` 风格。
5. **可观测性内建**：协议栈必须定义统一指标、日志字段、trace 标签。

---

## 2. 分层模型与模块边界

建议的协议扩展分层：

```
Application (业务 Handler)
    │
    ├─ HTTP Router / WS Handler / RPC Service
    │
Protocol Codecs
    ├─ HTTP/1.1 parser+serializer
    ├─ WebSocket framing + extension
    ├─ RPC framing + method dispatch
    └─ RUDP packet/frame codec
    │
Session / Stream Layer
    ├─ HttpSession / WsSession / RpcSession
    ├─ RudpConnection / RudpStream(optional)
    │
Transport Adapters
    ├─ TcpConnection adapter
    ├─ UdpSocket + RudpEngine adapter
    └─ (future) QuicStream adapter
    │
Core Reactor
    └─ EventLoop / Channel / Poller / TimerQueue
```

### 2.1 核心边界要求

- `event`, `net`, `tcp`, `timer` 依旧保持“核心层”，不引入协议解析依赖。
- `protocol/*` 作为上层目录：
  - `protocol/http`
  - `protocol/ws`
  - `protocol/rpc`
  - `protocol/rudp`
- 协议层可依赖 `coro`，但核心层不能反向依赖 `protocol`。

---

## 3. TCP 协议扩展：HTTP / WS / RPC

## 3.1 HTTP/1.1 设计（RFC 7230/7231）

### 3.1.1 组件

1. `HttpRequestParser`：增量解析（支持分段到达）。
2. `HttpResponseEncoder`：状态行 + headers + body 序列化。
3. `HttpSession`：连接级状态机（Keep-Alive / Pipeline / Upgrade）。
4. `HttpRouter`：路径匹配与中间件执行。

### 3.1.2 连接状态机

- `Idle`
- `ReadingHeaders`
- `ReadingBody`
- `Handling`
- `WritingResponse`
- `KeepAliveWait` / `Closing`

### 3.1.3 关键协议点

- 支持 `Content-Length` 与 `chunked transfer-encoding`。
- 明确 header 大小与 body 大小上限（防止内存攻击）。
- Pipeline 策略：
  - v1 初版可“解析支持，串行处理”
  - v2 再做并行与乱序响应控制。
- `Upgrade: websocket` 需要在 HttpSession 层原子切换到 WsSession。

### 3.1.4 API 形态

- 回调式：`on_request(req, responder)`
- 协程式：`Task<HttpResponse> handle(HttpRequest req)`

## 3.2 WebSocket 设计（RFC 6455）

### 3.2.1 组件

1. `WsHandshake`：基于 HTTP Upgrade 完成握手。
2. `WsFrameParser`：支持 fragmented message。
3. `WsFrameWriter`：支持 text/binary/ping/pong/close。
4. `WsSession`：维护连接级状态（open/closing/closed）。

### 3.2.2 必须支持

- 控制帧与数据帧分离处理。
- 自动 pong（可配置）。
- close code 规范化（1000/1001/1002...）。
- 心跳与 idle timeout（TimerQueue 驱动）。

### 3.2.3 扩展策略

- `permessage-deflate` 作为可选扩展，不进入 v1 mandatory 路径。

## 3.3 RPC over TCP 设计

### 3.3.1 帧格式建议

```
| magic(2) | version(1) | flags(1) | stream_id(4) |
| method_id(4) | timeout_ms(4) | payload_len(4) | payload(N) |
| crc32(optional,4) |
```

### 3.3.2 语义

- 支持 request/response、单向消息、服务端推送（可选）。
- 支持 deadline 与取消（cancel frame）。
- 支持错误码标准化：transport / protocol / application。

### 3.3.3 背压与流控

- Session 级发送队列水位（high/low watermark）。
- 过载策略：排队、快速失败（`OVERLOADED`）、限流令牌桶。

---

## 4. UDP 协议扩展：可靠传输（RUDP）

> 目标不是重复 QUIC 全套能力，而是提供“可控复杂度”的 UDP 可靠消息层。

## 4.1 场景与目标

适用场景：实时游戏状态同步、遥测、边缘采集、低时延私有协议。

核心目标：

1. 消息可靠交付（可配置：可靠/不可靠）。
2. 有序交付（按 stream 或全局）。
3. 拥塞控制与流量整形。
4. NAT 场景下连接保活。

## 4.2 RUDP 报文头建议

```
| conn_id(8) | pkt_no(8) | ack_no(8) | ack_bits(4) |
| flags(2) | stream_id(2) | wnd(4) | ts_send_us(8) |
| payload_len(2) | payload(N) |
```

flags 建议：
- `SYN`, `ACK`, `FIN`, `RST`
- `REL`（可靠）, `ORD`（有序）
- `FEC`（前向纠错块）

## 4.3 连接与状态机

### 4.3.1 建连

- 三次握手（SYN / SYN-ACK / ACK）或 cookie-based 0-RTT（可选）。
- 防反射放大：未认证前限制响应放大倍数。

### 4.3.2 状态

- `Closed`
- `SynSent`
- `SynRecv`
- `Established`
- `FinWait`
- `TimeWait`

## 4.4 可靠性机制

1. **ARQ**：基于 ACK + selective ack bitmap 重传。
2. **重传计时器**：RTO = f(SRTT, RTTVAR)，最小 20ms，指数退避上限 1s。
3. **丢包判定**：
   - dup-ack 达阈值触发 fast retransmit
   - 超时触发 timeout retransmit。
4. **乱序重组**：按 stream_id + pkt_no 维护重组窗口。

## 4.5 流控与拥塞控制

- 接收窗口 `rwnd`：接收端通告。
- 发送窗口 `cwnd`：发送端拥塞窗口。
- 初版建议算法：Reno/CUBIC 二选一（文档先定义接口，算法可插拔）。
- pacing：基于高精度定时器分散 burst。

## 4.6 FEC（可选）

- 可配置 `(k, n)` 块编码，减少高丢包链路的重传抖动。
- 默认关闭，作为高丢包场景的 feature flag。

## 4.7 与 QUIC 的关系

- **RUDP 不是 QUIC 替代品**；若需要标准化 TLS1.3 + 多路复用 + 0-RTT + ALPN，
  优先接入 QUIC（如 msquic / quiche）并通过 adapter 复用上层 session。

---

## 5. 安全与传输层策略（TLS/DTLS/QUIC）

## 5.1 TLS（TCP）

- 通过 `TlsAdapter` 包装 `TcpConnection` 读写路径。
- 握手状态机：`Init -> Handshaking -> Established -> Closing`。
- 证书热更新：支持 SIGHUP 或控制面 API 触发 reload。
- 必须指标：
  - 握手成功率
  - Full handshake / Resumed handshake 比例
  - 握手 P99 延迟

## 5.2 DTLS（UDP）

- 若 RUDP 走自定义协议且需要加密，DTLS 可作为过渡。
- 注意 anti-replay 窗口与 MTU 分片。

## 5.3 QUIC（未来）

- 采用现有库（msquic/quiche）作为 transport provider。
- 保持应用层 API 稳定：`Session` / `Stream` 抽象不暴露底层库对象。

---

## 6. 统一观测与可运维性要求

每个协议实现必须暴露统一指标命名：

- `coronet_protocol_connections{proto="http|ws|rudp|rpc"}`
- `coronet_protocol_qps{proto=...}`
- `coronet_protocol_latency_us_bucket{proto=...,quantile=...}`
- `coronet_protocol_retransmissions_total{proto="rudp"}`
- `coronet_protocol_backpressure_events_total`
- `coronet_protocol_parse_errors_total`

日志字段约定：

- `conn_id`, `stream_id`, `req_id`, `proto`, `peer`, `trace_id`, `span_id`

故障排查最小闭环：

1. 请求级 trace（入口→协议解析→业务→编码发送）。
2. 协议错误码映射文档（人类可读 + 机器可统计）。
3. 抓包可关联（packet header 有 conn_id/stream_id）。

---

## 7. 里程碑与交付清单（文档级）

建议里程碑（后续代码实现可按此拆 PR）：

### P1 · HTTP/1.1 最小可用

- [ ] HTTP parser 状态机文档
- [ ] HttpSession 生命周期图
- [ ] Router / Middleware API 草案
- [ ] 错误码与异常映射表

### P2 · WebSocket

- [ ] Upgrade 切换序列图
- [ ] WS frame parser 状态图
- [ ] 心跳与断线策略

### P3 · RPC over TCP

- [ ] 帧格式定稿
- [ ] 方法注册与服务发现接口（本地）
- [ ] 超时/重试/幂等性策略说明

### P4 · RUDP

- [ ] 报文头 + 状态机 + 重传策略
- [ ] 拥塞控制接口（可插拔）
- [ ] NAT keepalive 与路径迁移策略

### P5 · 安全层

- [ ] TLS adapter 生命周期图
- [ ] 证书管理 / 热更新策略
- [ ] QUIC adapter 兼容性评估

---

## 8. 风险、取舍与兼容策略

## 8.1 风险

1. 协议栈复杂度膨胀导致核心变重。
2. HTTP/WS/RPC 各自实现导致重复编码/解析逻辑。
3. RUDP 拥塞控制参数不当引发公平性问题。
4. TLS/QUIC 引入后调试复杂度明显提升。

## 8.2 取舍

- v1 优先“可观测 + 可维护”，不盲目追求协议全覆盖。
- RUDP 初版先做可靠消息，不强行一开始做多路复用与完整 FEC。
- QUIC 不自研传输层，优先成熟实现 + adapter。

## 8.3 兼容策略

- 协议版本字段必须前置（header 内 version）。
- 解析器需支持“向后兼容旧字段、忽略未知可选字段”。
- 所有 breaking change 必须走双版本窗口（N 与 N+1 共存）。

---

## 结论

coronet 的协议扩展建议采用“核心稳定 + 协议分层 + 观测先行”的路线：

- TCP 路径：HTTP/WS/RPC 可快速落地并复用现有 EventLoop/TcpConnection。
- UDP 路径：通过 RUDP 提供工程可控的可靠传输能力，再视需求引入 QUIC。
- 安全路径：TLS/DTLS/QUIC 统一通过 adapter 接入，避免侵入核心反应堆。

该文档作为后续协议实现的设计基线；实现阶段每个协议子模块应补充：

1. 状态机图；
2. 线协议文档；
3. 错误码规范；
4. 压测与互操作测试清单。
