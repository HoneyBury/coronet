# 贡献指南

感谢关注 coronet！在提交 PR 前，请阅读本指南。

## 1. 报告问题

- 先搜索 [issues](../../issues) 确认未有重复；
- 使用对应模板（bug / feature）；
- Bug 必须附：**最小复现代码** + 环境信息 + 期望与实际行为。

## 2. 开发准备

```bash
# Ubuntu 22.04+
./scripts/install_deps_ubuntu.sh

# 首次构建 + 测试
./scripts/run_tests.sh gcc-debug
```

IDE 建议使用 **VSCode + clangd 扩展**，项目根目录的 `.clangd` 已做好配置。

## 3. 分支与 PR 工作流

```
main  ─────────●─────●──────●──────▶
                \         /
            feat/42-timer-queue
```

- 从 `main` 拉分支：`feat/<issue-id>-<slug>`；
- 本地小步提交；PR 前 squash / rebase 保持清爽；
- PR 描述请按模板逐项勾选。

## 4. 提交信息

遵循 [Conventional Commits](https://www.conventionalcommits.org/)；
详见 [CODING_STYLE.md](./CODING_STYLE.md) § Git 提交。

## 5. 合并门禁

一个 PR 想进入 `main`，必须：

- ✅ `ci.yml`（GCC 11/12/13 + Clang 15/16 × Debug/Release）全绿；
- ✅ `sanitizer.yml`（ASan+UBSan、TSan）全绿；
- ✅ `clang-tidy.yml` 无新增告警；
- ✅ `clang-format.yml` 无格式变更；
- ✅ 至少 1 位 reviewer 批准；涉及 CODEOWNERS 的路径要获得对应 owner 批准；
- ✅ 对应单测或集成测试被新增/修改；
- ✅ 如果修改了公共 API，`CHANGELOG.md` 与相应 Doxygen 注释同步更新。

## 6. 何时需要 RFC

对如下任一项的改动，应先在 issues 中发起"[RFC] …"讨论后再动工：

- 公共 API 语义变更；
- 新增模块（例如 `io_uring`、`tls`）；
- 构建系统或 CI 大改；
- 依赖新增 / 替换。

## 7. 行为准则

本项目遵循 [Contributor Covenant v2.1](https://www.contributor-covenant.org/zh-cn/version/2/1/code_of_conduct/)。
请在所有交互（issues、PR、discussion）中保持专业与尊重。

## 8. 许可

所有贡献默认以 MIT 协议授权（与本仓库 [LICENSE](../LICENSE) 保持一致）。
在 PR 中**禁止**引入 GPL / AGPL / LGPL 代码，除非单独评审批准。
