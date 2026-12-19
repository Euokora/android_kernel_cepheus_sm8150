# 决策：GitHub 仓库为 SHA-256 对象格式，本地仓库由 SHA-1 转换

- 日期：2026-12-19
- 状态：已实施并推送
- 相关：`memory/decisions/2026-12-19-github-layout-option-b.md`

## 事实

- 用户创建的 GitHub 仓库 `Euokora/android_kernel_cepheus_sm8150` 是 **SHA-256 对象格式**仓库
  （`git ls-remote` 协议广告：`object-format=sha256`，空仓库，`HEAD -> refs/heads/main` unborn）。
- 本地根仓库最初用默认 SHA-1 初始化，push 报
  `fatal: the receiving end does not support this repository's hash algorithm`。

## 处理

1. 在临时目录用 `git fast-export --all | git --git-dir=.git-new fast-import`（`git init --object-format=sha256 --bare`）
   将 4 个提交转换为 SHA-256 对象格式（commit 哈希改变，message/author/时间不变）。
2. 将旧 `.git`（SHA-1）整体移至 `E:/Cepheus/root-repo-sha1-backup-2026-12-19.git` 留档；新 `.git` 替换并配置
   `core.bare=false`、`core.autocrlf=false`、`core.longpaths=true`、`user=AEBC08`、`origin`、`main` 跟踪。
3. **fast-import 在 Windows 上静默丢弃了 13 个小写路径**（与对应大写路径仅差大小写，如 `xt_dscp.h` 与 `xt_DSCP.h`）。
   已从 SHA-1 备份仓库取出原始 blob 内容，以 `git hash-object -w` + `git update-index --index-info`（100644）
   在提交 `0aa90d993288...` 中恢复；恢复后 `ack-6.18` 树条目 92028（90785 100644 / 1157 100755 / 86 120000），
   路径集合与 SHA-1 备份树完全一致（`comm -23` 为空）。
4. `git push -u origin main` 成功（sha256 → sha256，~1m40s），触发 `build-gki` workflow（run 50488603535）。

## 结果

- 根仓库当前 HEAD：`0aa90d993288ec025bbf22dee7d19865f774a9bea028cea0b00a6f0371e97800`（SHA-256，12 位节选 `0aa90d993288`）。
- 之前的 SHA-1 commit 哈希（`1d3d94327`、`964094304` 等）仅存在于历史文档/bundle 说明中，已作废；
  内核版本字符串由构建时 `git rev-parse --short=12 HEAD` 动态计算，不受影响。
- 本地 index 对 86 个符号链接与 28 个大小写冲突相关路径设置了 `assume-unchanged`（仅本地 index 标志），
  避免 NTFS 下 `git status` 噪声；Linux 检出为完整正确的树。
