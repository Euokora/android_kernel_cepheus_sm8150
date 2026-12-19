# 阻塞/待确认：GitHub 仓库如何承载 ack-6.18 源码

- 日期：2026-12-19
- 状态：等待用户决策
- 影响：首次 push、GitHub Actions 检出方式

## 现状

- 远程仓库 `https://github.com/Euokora/android_kernel_cepheus_sm8150` 目前返回 404（未创建或不可见）。
- 项目根目录 `E:/Cepheus/android_kernel_cepheus_sm8150` 是本地 git 仓库（AEBC08 身份，origin 已指向上述 URL）。
- `ack-6.18/` 是独立的浅克隆 git 仓库（保留 `.git` 与基线 commit `af886cd3...`，其上已有新 commit `f9f3f8b03`）。
- git 不允许外层仓库跟踪内嵌仓库里的文件（`git add -f ack-6.18/<file>` 会被静默忽略，只能得到 gitlink，clone 后没有内核源码）。
  因此若根仓库直接推送到 GitHub，Actions 检出后将拿不到 ack-6.18/ 的源码。

## 可选方案

- 方案 A（单内核仓库，推荐）：GitHub 仓库即内核仓库。把 `ack-6.18/.git` 的 remote 设为该 GitHub 仓库，
  由用户从 ack-6.18/ 推送基线 + 我们的提交；工作区根下的 `device/`、`vendor_modules/`、`scripts/`、`.github/`、
  `memory/`、`docs/` 需要纳入同一仓库（即放在 ack-6.18/ 内对应路径，或仅 meta 资料留在外部根目录）。
  - 优点：与"先推基线引用、再推新 commit"的 2 GiB 分步推送提示吻合；Actions 直接使用仓库内内核源码。
  - 缺点：与 project.md 中 `ack-6.18/` 作为工作区子目录的目录图不一致，需要明确这些目录在仓库内的实际路径。
- 方案 B（根仓库包含内核源码，需调整 .git 结构）：把 ack-6.18 工作树内容作为根仓库普通文件提交。
  与规则 2a"ack-6.18/.git 必须保留浅克隆基线"冲突，除非用户明确同意改变 `.git` 布局（例如把 ack-6.18/.git 上移/改用 GIT_DIR 方案），不推荐。
- 方案 C（仅元数据仓库）：根仓库只提交 memory/docs/scripts/device/vendor_modules，ack-6.18/ 被 .gitignore 忽略。
  Actions 无法从仓库内取得内核源码，违反"workflow 只能使用仓库内已提交的 ack-6.18/ 源码"。

## 当前临时处理

- 根仓库 `.gitignore` 暂时忽略 `/ack-6.18/`，避免误提交 gitlink。
- 等待用户确认采用方案 A 还是其他布局后再调整。
