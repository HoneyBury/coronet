# 发布流程

本文档由 maintainer 使用。

## 版本号

SemVer 2.0。在 MAJOR = 0 阶段允许任意破坏性变更，MINOR 每两周节奏发布。

```
MAJOR . MINOR . PATCH
  ▲       ▲       ▲
  │       │       └── 修 bug / 文档 / 非 API 改动
  │       └──────────── 新增向后兼容的特性
  └──────────────────── 破坏性 API 变更
```

## 步骤

1. **确认 main 分支绿灯**：CI / Sanitizer / Coverage / CodeQL 全通过。
2. **更新版本号**：编辑 `VERSION` 文件；提交 `chore(release): bump to X.Y.Z`。
3. **更新 CHANGELOG**：把 `[Unreleased]` 下的条目挪到 `[X.Y.Z] - YYYY-MM-DD`。
4. **打 tag**：
   ```bash
   git tag -a vX.Y.Z -m "coronet X.Y.Z"
   git push origin vX.Y.Z
   ```
5. **等待 `release.yml`**：会自动
   - 构建 Release + LTO
   - `cmake --install`
   - 打包 `coronet-X.Y.Z-linux-x86_64.tar.gz`
   - 创建 GitHub Release 并附带 tarball
6. **撰写 Release Notes**：GitHub 自动生成后手动润色，突出 Breaking changes。
7. **刷新文档**：`docs.yml` 会把新版 Doxygen 推到 Pages。
8. **回广播**：在 discussion / twitter / wechat 公告。

## 撤回（紧急）

如发现严重问题：

```bash
gh release delete vX.Y.Z
git tag -d vX.Y.Z
git push origin :refs/tags/vX.Y.Z
```

然后立即发布 `vX.Y.(Z+1)` hotfix。

## 清单（每次发布前逐项勾选）

- [ ] CI 全绿
- [ ] `CHANGELOG.md` 完整
- [ ] `VERSION` 已更新
- [ ] Doxygen 无 `@warning` 未覆盖
- [ ] 新/改公共 API 均有单测
- [ ] `scripts/run_tests.sh asan` 本地通过
- [ ] `scripts/run_tests.sh tsan` 本地通过
- [ ] `coronet_bench` 关键指标无回归
- [ ] LICENSE、NOTICE 无需更新
