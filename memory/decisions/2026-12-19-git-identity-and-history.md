# 决策：git 身份、历史保留与远程仓库

- 日期：2026-12-19
- 状态：已采纳
- 相关规则：project.md 规则 2 / 2a / 2b / 2c、Git 配置与提交规范

## 决策内容

1. **保留 ack-6.18/ 的浅克隆 .git，不重新 init。**
   - ack-6.18/ 由 `git clone --depth 1 --single-branch -b android17-6.18 https://android.googlesource.com/kernel/common ack-6.18` 得到，`.git` 内含 `shallow` 文件与上游基线 commit。
   - 禁止 `rm -rf .git`、`git init`、`git fetch --unshallow` 等任何会重建或改写历史的行为。
   - 若 ack-6.18/ 被损坏，只能由用户手工重新 clone，Agent 不得自行拉取。

2. **新 commit 的 author 和 committer 统一为 `AEBC08 <743727279@qq.com>`。**
   - 已写入项目根目录 git 配置：
     - `git config user.name "AEBC08"`
     - `git config user.email "743727279@qq.com"`
   - 应用于 ack-6.18/ 的新提交；应用他人 patch 时用 `git commit --author="..."` 保留原作者，committer 仍为 AEBC08。

3. **基线 commit 不 amend、不 rebase、不修改 author/hash。**
   - 基线 commit 的 author 保持上游原样。
   - 所有工作通过在其之上追加新 commit 完成；回退只用 `git revert` 或 `git reset --hard` 到已知良好提交。

4. **不自动 push。**
   - 不执行 `git push` / `git push --force`；push 由用户在项目根目录手工执行。
   - 首次 push 可能超过 GitHub 2 GiB 单次限制，由用户决定分步推送方式。

5. **远程仓库地址**：`https://github.com/Euokora/android_kernel_cepheus_sm8150.git`
   - 已在项目根目录执行 `git remote add origin https://github.com/Euokora/android_kernel_cepheus_sm8150.git`。
   - 2026-12-19 侦察时该 GitHub 仓库返回 404（尚未由用户创建或尚不可见），不影响本地 git 配置。

## 补充说明（2026-12-19 侦察结论）

- 工作区根目录原本只有 project.md，没有 `ack-6.18/`，也不是 git 仓库。本会话按用户指示（"初始化仓库，拉取所需的文件"）创建了项目根仓库并浅克隆了 ack-6.18/。
- 项目根仓库与 ack-6.18/ 嵌套仓库的关系（GitHub 上提交 ack-6.18 源码的方式）属于待用户确认事项，记录在 `memory/blockers/` 中，不影响本地后续阶段工作。

## 补充（2026-12-19，方案 B 定案后）

- 用户选择 GitHub 仓库布局**方案 B**（根仓库 = GitHub 仓库），明确豁免规则 2a 的"保留 ack-6.18/.git 浅克隆基线"：
  `ack-6.18/.git` 已在打包 bundle（`E:/Cepheus/ack-6.18-baseline-and-commits-2026-12-19.bundle`）并导出
  `docs/patches/` 后移除，`ack-6.18/` 作为根仓库普通目录提交。详见 `2026-12-19-github-layout-option-b.md`。
- 其余身份/历史规则不变：新提交 author/committer 为 AEBC08 <743727279@qq.com>；不自动 push；push 由用户在项目根目录执行。
