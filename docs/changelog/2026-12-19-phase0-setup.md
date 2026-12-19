# Changelog — 2026-12-19（阶段 0 会话）

## 仓库与骨架

- 初始化项目根 git 仓库（`E:/Cepheus/android_kernel_cepheus_sm8150`）：
  - `user.name=AEBC08`、`user.email=743727279@qq.com`、`core.autocrlf=false`
  - `remote.origin.url=https://github.com/Euokora/android_kernel_cepheus_sm8150.git`（仓库尚未在 GitHub 创建，未 push）
- 创建目录骨架：`memory/{decisions,discoveries,blockers,references}`、`docs/{modules,changelog}`、`scripts/`、
  `device/xiaomi/cepheus/`、`vendor_modules/`、`references/{downstream-4.14,windows-drivers,mainline-patches}`、`.github/workflows/`。
- 新增 `scripts/verify_kernel_tree.sh`。

## ack-6.18 基线

- 浅克隆 `git clone --depth 1 --single-branch -b android17-6.18 https://android.googlesource.com/kernel/common ack-6.18`
  - HEAD/baseline = `af886cd3b23be3b19c732d788e40124fb196c29d`（Kevin Athey，2026-12-18，`ANDROID: fuse-bpf: gate backing file lookup on connection attributes`）
  - 内核版本 6.18.39，文件数 91839（.git 除外），`.git/shallow` 保留
- `scripts/verify_kernel_tree.sh` 首次运行：**PASS**（详见 `memory/discoveries/kernel-baseline.md`）
- 仓库级 git 配置（ack-6.18）：`user.name=AEBC08`、`user.email=743727279@qq.com`、`core.autocrlf=false`、`core.longpaths=true`
- Windows NTFS 大小写不敏感造成 13 对同名路径冲突文件，已对 13 个 tracked 路径设置 `assume-unchanged` 使 `git status` 干净（仅本地 index 标志，详见 kernel-baseline.md）

## BakaSU 内嵌（`CONFIG_KSU=y`，不启用 SUSFS/KPM）

- 核实官方集成路径（BakaSU main @ `07ca95c7633ef9eacdad4690c25487610b5720ef`，`kernel/` 为 GPL-2.0-only）：
  仅 `kernel/` 进入内核树，GPL-3.0 部分不进入；Tracepoint Syscall Redirect（GKI 2.0 默认）不需要修改 fs/kernel/security 源码；
  上游 Kconfig/Kbuild 无 KPM 符号。
- ack-6.18 commit `f9f3f8b03`：`drivers: kernelsu: inline BakaSU kernel snapshot — tree verified, build pending CI`
  - 新增 `drivers/kernelsu/`（176 文件）、`drivers/Makefile` +1、`drivers/Kconfig` +1、`gki_defconfig` +4
  - `drivers/kernelsu/Kbuild` 适配：移除 `.git` 检查与 `git fetch --unshallow`，固定版本常量（commit count 4637 → KSU_VERSION 35337，tag `v4.1.0`，sha `07ca95c7`）
- 内嵌后 `scripts/verify_kernel_tree.sh`：**PASS**（文件数 92015，HEAD=f9f3f8b035b6ce9ac3066a2ef7ed59b0c84bef59）
- 完整构建/modpost：待 Actions（尚未写 workflow，见 blockers/actions-build-plan.md）

## 待用户确认（blockers）

1. `memory/blockers/github-repo-layout.md` — GitHub 仓库如何承载 ack-6.18 源码（根仓库 vs 内核仓库）
2. `memory/blockers/kernel-naming-confirmation.md` — 内核版本命名的实现方式与短哈希长度（12/16）
3. `memory/blockers/actions-build-plan.md` — Actions 构建路线（Kleaf / make+clang / 两者）与 workflow 写入确认

## 内核版本命名规则（用户确认：12 位、实现方式由我决定）

- ack-6.18 commit `70140cc59`：`scripts/setlocalversion` 增加工程专属分支——
  在 kernel 树 git 根目录构建时输出 `6.18.39-Euokora-<HEAD 前12位>`；子目录/--no-local/非 git 调用保持上游逻辑。
- 本地验证：根目录 → `6.18.39-Euokora-f9f3f8b035b6`；子目录/--no-local → 上游回退；`sh -n` 语法 OK。
- 决策记录：`memory/decisions/2026-12-19-kernel-naming.md`。

## Actions 构建（用户确认：按推荐路线）

- 路线：make + AOSP 预编译 clang（`clang-r639965`，稀疏检出）+ `LLVM=1`，
  `gki_defconfig` → `Image modules`，断言 `kernel.release` 与 Image banner 为 `6.18.39-Euokora-<12位>`，
  校验 `CONFIG_KSU=y`、`CONFIG_KSU_TRACEPOINT_HOOK=y`、`# CONFIG_KSU_SUSFS is not set`、KMI 符号表未改动。
- workflow 已写入 `.github/workflows/build-gki.yml`（artifact 名 `kernel-<KVER>`）。
  预计磁盘 15–25 GB、25–50 分钟（用户已确认）。
- 决策记录：`memory/decisions/2026-12-19-actions-build-route.md`。
- 阻塞：workflow 的 `KERNEL_DIR: .` 依赖 GitHub 仓库布局（见 blockers/github-repo-layout.md），布局确认前无法实际运行。

## GitHub 仓库布局：方案 B（用户选择）

- 根仓库 = GitHub 仓库；`ack-6.18/` 纳入根仓库跟踪。`ack-6.18/.git` 在备份 bundle（E:/Cepheus/）与
  `docs/patches/` 后移除（用户豁免规则 2a）。
- 通过 `git update-index --index-info` 从上游 index 恢复：13 对大小写冲突文件的缺失 blobs、
  1157 个 100755、86 个 120000（Windows NTFS 无法表达 exec/symlink）。
- `scripts/verify_kernel_tree.sh` 第 6 项改为"ack-6.18/.git 或根仓库跟踪 ack-6.18/Makefile"二选一；
  workflow `KERNEL_DIR: ack-6.18`；`scripts/setlocalversion` 判定条件适配子目录内核树。

## 布局 B 落地提交

- 根仓库 `main` 分支提交 `1d3d94327`：`repo: import ACK 6.18.39 kernel tree under ack-6.18 (layout B) — tree verification PASS`
  - `ack-6.18/` 92028 条目纳入根仓库（90785 100644 / 1157 100755 / 86 120000），blob/mode 与上游 index 完全一致
  - 全固定 bundle 留档：`E:/Cepheus/ack-6.18-baseline-and-commits-2026-12-19.bundle`（284 MB）
  - 仓库 pack 约 286 MB（97567 objects），首次 push 预计小于 2 GiB 单次限制
- 待用户执行：在项目根目录 `git push -u origin main`（会触发 build-gki workflow）

## CI 迭代记录（SHA-256 仓库 + 首次 GKI 构建）

- 推送：`git push -u origin main` 成功（sha256→sha256，~1m40s）。
- 仓库是 GitHub SHA-256 对象格式：本地经 `fast-export | fast-import` 转换为 sha256（旧 sha1 `.git` 备份在
  `E:/Cepheus/root-repo-sha1-backup-2026-12-19.git`），并修复 fast-import 丢弃的 13 个小写大小写冲突路径。
- workflow 修复链（每次均单一诊断原因后修复）：
  1. `actions/checkout@v4` 不支持 sha256 仓库 → 升级 `@v7`；
  2. 默认 shell 无 pipefail，`make ... | tee` 掩盖构建失败 → 显式 `set -eo pipefail` 并加失败注解诊断；
  3. 验证 banner 的 `strings | grep -m1` SIGPIPE → 改为直接 `grep -a -o` + `head -n1`；
  4. `scripts/gendwarfksyms` 缺 `dwarf.h` → apt 增加 `libdw-dev`；
  5. `drivers/kernelsu/preinit/runner/runner.c` 缺 `uapi/supercall.h` → 发现 BakaSU 顶层 `uapi/` 依赖（规则 13 阻塞，
     见 memory/blockers/bakasu-uapi-headers-license.md，等待用户确认）。
- 已验证项：`out/include/config/kernel.release` == `6.18.39-Euokora-<12位 HEAD>`（CI 实测通过）。

## BakaSU uapi 头文件（规则 13 报告 → 用户确认）

- 规则 13 报告与用户确认记录：`memory/decisions/2026-12-19-bakasu-uapi-headers.md`。
- `drivers/kernelsu/include/uapi`（10 字节残留文件）替换为目录，内含 6 个原样头文件
  （app_profile/feature/ksu/selinux/sulog/supercall，SPDX 均为 GPL-2.0-only WITH Linux-syscall-note）。

## CI 构建最终通过（阶段 0 步骤 11 完成）

- 运行：run 50499836113（commit `bcc4bc1e38ed`），结论 **success**（job 155820501158，耗时约 23 分钟，2 个 artifact）。
- 全部步骤成功：Checkout → Free disk space → Install deps（含 libdw-dev）→ Download AOSP clang-r639965 →
  Resolve version → gki_defconfig（断言 CONFIG_KSU=y / TRACEPOINT / SUSFS unset）→
  Build `Image modules`（`set -eo pipefail`）→ kernel.release 校验 → UTS_RELEASE + Image banner 校验 →
  产物存在 → KMI 符号表未变 → 收集并上传 artifact。
- 产物：`kernel-6.18.39-Euokora-bcc4bc1e38ed`（62,878,610 bytes，含 Image/System.map/config/modules tar/build log），
  另有 `diagnostics-*`（诊断文件）。
- 关键验证结果（CI 实测）：
  - `out/include/config/kernel.release` = `6.18.39-Euokora-bcc4bc1e38ed`（命名规则生效）；
  - Image 内 `Linux version 6.18.39-Euokora-bcc4bc1e38ed` 匹配；
  - `gki/aarch64/symbols` 无改动；
  - modules 构建（含 modpost）通过，无未解析符号导致失败。
- 备注：期间修复的构建/CI 问题依次为：actions/checkout sha256 支持(@v7)、pipefail 显式开启、
  banner 校验 SIGPIPE、libdw-dev（dwarf.h）、BakaSU uapi 头文件（规则 13 用户确认）、artifact tar 路径前缀。
