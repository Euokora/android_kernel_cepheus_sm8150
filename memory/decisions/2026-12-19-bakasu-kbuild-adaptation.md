# 决策：BakaSU 内嵌时 Kbuild 的最小适配

- 日期：2026-12-19
- 状态：已实施（ack-6.18 commit `f9f3f8b035b6ce9ac3066a2ef7ed59b0c84bef59`）
- 相关：`memory/discoveries/bakasu-integration.md`

## 背景

BakaSU 官方 `kernel/setup.sh` 把仓库 clone 到 `KernelSU/`，再把 `drivers/kernelsu` 作为指向
`KernelSU/kernel` 的符号链接，构建时依赖 `KernelSU/.git`。本项目要求：

- 源码完整内嵌在 ack-6.18/ 中随仓库提交（不依赖子模块/外部 clone）；
- 构建过程（尤其 GitHub Actions）不得执行任何 git fetch / clone；
- 版本号稳定可复现。

直接复制 `kernel/` 到 `drivers/kernelsu/` 会触发上游 Kbuild 的两处问题：

1. `$(error ...)`：`$(KSU_SRC)/../.git` 不存在 → 拒绝构建（"use BakaSU as a git submodule"）。
2. `$(shell cd $(KSU_SRC); [ -f ../.git/shallow ] && git fetch --unshallow)`：构建时联网 fetch，违规。
3. 版本号 `KSU_VERSION`、`KSU_TAG_NAME`、`KSU_COMMIT_SHA`、`KSU_BRANCH_NAME` 均由 git 命令现场计算。

## 决策

仅修改 `drivers/kernelsu/Kbuild` 中与 git 有关的版本计算块，其余 BakaSU 源码逐字保留：

- 删除 `.git` 存在性检查与 `git fetch --unshallow`；
- 用内嵌快照的固定常量替代 git 查询：
  - `KSU_LOCAL_VERSION := 4637`（上游 main 在快照 commit 的 `git rev-list --count HEAD`，来自完整历史克隆的临时副本计算）
  - `KSU_VERSION := 30000 + 4637 + 700 = 35337`
  - `KSU_TAG_NAME := v4.1.0`（该 commit 无 tag，上游 Kbuild 自身 fallback 值）
  - `KSU_COMMIT_SHA := 07ca95c7`（上游 commit 的 8 位短哈希）
  - `KSU_BRANCH_NAME := main`
- 在 Kbuild 注释中写明上游仓库、commit `07ca95c7633ef9eacdad4690c25487610b5720ef`（2026-12-19）及取值依据。

## 上游其他接入点（与 setup.sh 一致）

- `drivers/Makefile` 末尾追加：`obj-$(CONFIG_KSU) += kernelsu/`
- `drivers/Kconfig` 末尾 `endmenu` 之前插入：`source "drivers/kernelsu/Kconfig"`
- `arch/arm64/configs/gki_defconfig` 末尾追加：
  ```
  CONFIG_KSU=y
  # CONFIG_KSU_SUSFS is not set
  ```
  （KPM 在上游 Kconfig 无对应符号，不存在启用可能。）

## 备选方案与否决理由

- 保留 BakaSU 为 git submodule：Actions 需要 clone/fetch，违反约束；且内嵌要求不满足。
- 保留 `KernelSU/.git` 元数据进仓库：不可行且无必要。

## 验证

- 内嵌后 `scripts/verify_kernel_tree.sh`：PASS（文件数 92015）。
- `drivers/kernelsu` 176 个文件 == 上游 `git ls-files kernel` 176 个文件。
- `EXPORT_SYMBOL` 匹配 0 处；构建文件内无残留 git/网络调用。
- 完整构建（Image + modpost + 模块）：待 GitHub Actions 验证（本地 8GB 不构建）。
