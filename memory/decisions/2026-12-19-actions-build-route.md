# 决策：Actions 构建路线（make + AOSP 预编译 clang 先行）

- 日期：2026-12-19
- 状态：已采纳（用户确认：由我决定，按推荐路线），workflow 已写入 `.github/workflows/build-gki.yml`
- 相关：`memory/blockers/actions-build-plan.md`、`memory/decisions/2026-12-19-kernel-naming.md`

## 决策

阶段 0/先期验证采用 **纯 make + AOSP 预编译 clang** 在 GitHub Actions 上构建 `Image` + `modules`：

- 工具链：AOSP `platform/prebuilts/clang/host/linux-x86` 的 `clang-r639965`（稀疏检出该目录），
  `LLVM=1` 全 LLVM 工具链；`scripts/min-tool-version.sh` 要求 LLVM >= 15.0.0，r639965（Clang 21 代）满足。
- 依赖：apt 安装 `bc bison flex libssl-dev libelf-dev cpio rsync zip unzip zstd lz4 xz-utils dwarves python3 perl kmod openssl device-tree-compiler`。
- 构建：`make O=out ARCH=arm64 LLVM=1 gki_defconfig` → `make -j$(nproc) Image modules`。
- 版本校验：`out/include/config/kernel.release` 必须等于 `6.18.39-Euokora-<HEAD 前12位>`，
  且 `Image` 内 `Linux version <该字符串> ` 存在；同时断言 `CONFIG_KSU=y`、`CONFIG_KSU_TRACEPOINT_HOOK=y`、
  `# CONFIG_KSU_SUSFS is not set`、`gki/aarch64/symbols` 无改动。
- 产物：`Image-<KVER>`、`System.map-<KVER>`、`config-<KVER>`、`modules-<KVER>.tar.gz`、`build-<KVER>.log`，
  artifact 名称 `kernel-<KVER>`。

## 理由

- ack-6.18 仓库内没有 `build/kernel/kleaf`（Kleaf 位于独立 kernel/build 仓库），
  纯 make 路线不依赖 Kleaf workspace 组合，首次跑通概率高、磁盘/时间占用小（预计 15–25 GB / 25–50 分钟；
  用户已确认该预估）。
- gki_defconfig 未开启 LTO（`arch/Kconfig` 默认 `LTO_NONE`），hosted runner 16 GB 内存可承受。
- 与命名规则（scripts/setlocalversion）天然契合：make 走根目录调用分支，直接得到目标格式。

## 后续（阶段 2 再评估）

- Kleaf/Bazel 路线（下载/检出固定 commit 的 kernel/build 作为 Kleaf 工具链，磁盘 35–50 GB，冷构建 60–90 分钟）
  留待验证 vendor 模块 `.ko`、`.ko` 目标注册与 vendor ramdisk 时再引入。
- 用户在 Q&A 中提到目标 ROM 不只是 AOSP，还需适配 HyperOS 4 厂商定制；后续阶段在 GKI 模块/设备树层面预留，
  不改变当前最小可启动优先的路线。

## 待解决前提

- workflow 中 `KERNEL_DIR: .` 假设 GitHub 仓库根即内核树根（仓库布局方案 A）。
  布局未定前该 workflow 尚不能在实际仓库上运行，见 `memory/blockers/github-repo-layout.md`。
