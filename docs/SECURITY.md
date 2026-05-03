# 安全策略

## 支持的版本

| 版本 | 安全更新 |
| :-: | :-: |
| 0.x  | 只对最新 0.MINOR 分支提供修复 |
| 1.x（未来） | 最新 + 上一次 MINOR |

## 报告漏洞

请**不要**通过公开 issue 报告安全问题。

请发送邮件至 `security@your-org.example`（PGP key 见仓库根目录的
`SECURITY.asc`），包含：

- 漏洞描述与影响面；
- 最小复现代码；
- 您期望的披露时间线。

我们承诺：

- 72 小时内回复收到确认；
- 14 天内给出评估结论（影响、CVE 申请与否）；
- 必要时协调 `coordinated disclosure`。

## 一般性加固建议

使用 coronet 的应用应：

- 始终启用 `TCP_NODELAY`（库默认关），结合实际业务权衡；
- 设置合理的 `high_water_mark` 避免内存无界增长；
- 在前端部署速率限制（coronet 不内置 rate-limit）；
- 生产环境勿以 root 运行；配合 systemd `CapabilityBoundingSet`。
