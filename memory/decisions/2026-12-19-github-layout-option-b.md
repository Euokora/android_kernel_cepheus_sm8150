# 决策：GitHub 仓库布局采用方案 B（根仓库 = GitHub 仓库）

- 日期：2026-12-19
- 状态：已采纳（用户在 3 个方案中明确选择方案 B）
- 涉及规则豁免：规则 2a（ack-6.18/.git 保留浅克隆基线）由用户选择方案 B 时明确豁免

## 决策内容

1. **项目根目录仓库（`E:/Cepheus/android_kernel_cepheus_sm8150`）就是 GitHub 仓库**
   `https://github.com/Euokora/android_kernel_cepheus_sm8150`（已公开、为空仓库，尚未 push）。
   `ack-6.18/` 作为根仓库内的普通目录提交，工作区目录结构与 project.md 一致，push 在项目根目录执行。

2. **`ack-6.18/.git` 移除，移除前已完成三重复原留档**：
   - 完整 git bundle：`E:/Cepheus/ack-6.18-baseline-and-commits-2026-12-19.bundle`（284 MB，含基线 commit
     `af886cd3b23be3b19c732d788e40124fb196c29d` 树对象与两个新 commit `f9f3f8b03`、`70140cc59`；
     因原仓库是浅克隆，直接 clone bundle 会因缺少基线父提交失败，恢复时需从 upstream 重新浅克隆或
     `git fetch <bundle>` 后接上引用）。
   - 两个新增 commit 的补丁：`docs/patches/0001-*.patch`、`docs/patches/0002-*.patch`。
   - 基线 commit hash、clone 命令与验证输出记录在 `memory/discoveries/kernel-baseline.md`。
   - 因此根仓库首个提交直接包含内核源码快照（无上游 ACK 历史），后续修改继续以普通提交记录。

3. **保持上游树逐字节一致**：
   - Windows NTFS 大小写不敏感导致 13 对同名路径只有一个落盘；提交时用上游 index 的 13 个 blob（100644）
     通过 `git update-index --index-info` 精确写回根仓库 index，Linux 检出后 13 对文件内容与上游完全一致。
   - 1157 个 `100755` 可执行脚本与 86 个 `120000` 符号链接通过同一方式从上游 index 恢复 mode（Windows 工作区
     无法表达 exec 位/符号链接）。
   - 根仓库跟踪的 `ack-6.18/` 条目数应为 92028（= 上游 91852 tracked + BakaSU 176）。

4. **workflow 适配**：`.github/workflows/build-gki.yml` 的 `KERNEL_DIR` 改为 `ack-6.18`；
   内核版本字符串的提交 ID 取自根仓库 HEAD（`git rev-parse --short=12 HEAD`），
   `scripts/setlocalversion` 的判定条件改为"srctree 是包含顶层 `VERSION =`/`PATCHLEVEL =` Makefile 的
   git 工作树内内核树根"，不再要求 srctree 等于 git top-level。

5. **`scripts/verify_kernel_tree.sh` 适配**：第 6 项检查改为接受两种形态之一——`ack-6.18/.git` 存在，
   或根仓库 index 已跟踪 `ack-6.18/Makefile`。

## 后果

- 项目历史的"基线 commit"变为根仓库的首个合并快照提交（commit message 中注明基线 hash 与来源 URL），
  不再是上游 ACK commits 的直接延续；规则 2c 的"先推基线引用再推新 commit"不再适用。
- 根仓库首个提交体积较大（92k 文件 / 约 1 GB 工作树，pack 约数百 MB），首次 push 可能接近/超过 GitHub
  单次 2 GiB 推送限制，届时由用户决定分步推送或调整 http.postBuffer。
