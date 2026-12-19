# 阻塞/待确认：GitHub 仓库布局（根仓库 vs 内核仓库）

- 日期：2026-12-19
- 状态：等待用户选择方案
- 更新：用户已把 https://github.com/Euokora/android_kernel_cepheus_sm8150 设为公开并拥有完全控制权；
  `git ls-remote origin` 返回空（仓库存在但没有任何分支/提交，尚无 push）。

## 技术约束

- `ack-6.18/` 是独立浅克隆仓库（`.git` + 基线 `af886cd3...`，新提交 `f9f3f8b03`、`70140cc59`），规则 2a 要求保留其 `.git`。
- git 不支持外层仓库跟踪内嵌仓库中的文件（`git add -f ack-6.18/<file>` 会被忽略，只能得到无内容的 gitlink）。
- 因此"根仓库直接 push + ack-6.18 目录内容在 GitHub 上可被 Actions 使用"无法同时成立。

## 方案 A（推荐）：GitHub 仓库 = 内核仓库

- 把工作区根下的项目资产移入 `ack-6.18/`（内核树相邻新增目录，不改动任何内核源码文件）：
  `device/`、`vendor_modules/`、`scripts/`、`memory/`、`docs/`、`references/`、`.github/`、`.gitignore`、`project.md`。
- `ack-6.18` 的 remote origin 指向 GitHub 仓库；由用户从 ack-6.18 推送基线 commit + 新 commit（可分批推送以避开 2 GiB 限制）。
- 好处：规则 2/2a/2b 全部保留；GitHub 仓库根即内核树根，`//common:kernel_aarch64` 类 Kleaf 目标、`.github/workflows/build-gki.yml`
  （`KERNEL_DIR: .`）天然可用；后续 Kleaf 的 device/ 目录约定也吻合。
- 代价：workspace 根目录只剩 project.md 与 ack-6.18/；push 实际在 ack-6.18/ 内执行（与"不在 ack-6.18 内 push、项目根目录 push"
  字面不符，需用户确认把 ack-6.18 视作项目根）。

## 方案 B：根仓库 = GitHub 仓库（保持 project.md 目录图）

- 把 `ack-6.18` 变为根仓库内的普通目录：需要移除 `ack-6.18/.git`（可先 `git bundle create` 留档基线历史），
  根仓库一次提交全部内容；push 在项目根目录执行，workflow 用 `KERNEL_DIR: ack-6.18`。
- 代价：违反规则 2a（ack-6.18/.git 保留浅克隆基线）与"基线 commit 保持上游 author/hash 单独推送"的设想，需用户明确豁免；
  GitHub 历史中不再有上游 ACK 的基线 commit（只有首个合并提交）。

## 方案 C：双分支（main=根仓库，kernel 分支=ack-6.18）

- 同一 GitHub 仓库推两个分支；workflow 在 main 上通过 actions/checkout 检出同一仓库的 kernel 分支到 ack-6.18/。
- 代价：workflow 中需 fetch 内核源码（虽然是本仓库自己的分支），与"workflow 只能使用仓库内已提交的源码、不 fetch"
  的字面要求有摩擦，Kleaf 目标也较别扭；不推荐。

## 当前临时状态

- 根仓库暂以 `.gitignore` 忽略 `/ack-6.18/`，workflow 暂存在根仓库 `.github/workflows/build-gki.yml`（`KERNEL_DIR: .`）。
- 用户确认方案后按所选布局调整目录、workflow 文件位置与 git 配置。
