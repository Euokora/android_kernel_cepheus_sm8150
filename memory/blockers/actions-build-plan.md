# 阻塞/待确认：GitHub Actions 构建方案（Kleaf 环境缺失 + workflow 首次写入需确认）

- 日期：2026-12-19
- 状态：等待用户确认 workflow 草案（规则：Actions workflow 首次写入前必须确认，并给出预计磁盘/时间占用）

## 侦察事实

- `ack-6.18/BUILD.bazel` 通过 `load("//build/kernel/kleaf:kernel.bzl", ...)` 引用 Kleaf，
  但 `ack-6.18/` 内**没有** `build/` 目录（Kleaf 在独立的 kernel/build 仓库，上游通过 repo manifest 组合）。
- `build.config.gki.aarch64` 等文件是废弃桩（source 会 exit 1）。
- gki_defconfig：`CONFIG_KALLSYMS_ALL=y`、`CONFIG_KPROBES=y`、`CONFIG_MODULE_SIG=y`、`CONFIG_LOCALVERSION="-4k"`。
- 本地为 8GB 内存 Windows 主机，按规则不做任何完整构建。

## 候选构建路线

- 路线 A（Kleaf，贴合阶段 2 描述）：workflow 中用 bazelisk + 下载/检出 kernel/build（固定 commit，作为工具链），
  将本仓库内核源码链接为 workspace 的 `common/`，运行 `tools/bazel run //common:kernel_aarch64_dist -- --destdir=...`。
  - 预计磁盘：Bazel 输出 + 源码 + 工具链 约 35–50 GB（ubuntu-latest 可用约 14 GB free，需先清理 /usr/share/dotnet、/opt/ghc、
    Android SDK 等 runner 大目录释放磁盘，仍可能接近上限）。
  - 预计时间：冷构建 60–90 分钟；8GB 内存的本地机不参与。
  - 风险：Kleaf 版本与 ACK 6.18 需要匹配特定 kernel/build 分支；本地无法预演，首次失败概率较高。
- 路线 B（make + AOSP 预编译 clang，推荐先跑通）：workflow 用 `apt` 装依赖，下载 AOSP prebuilt clang 工具链（允许的"下载工具链"），
  `make ARCH=arm64 LLVM=1 O=out gki_defconfig` + `make -j$(nproc) Image` + `make modules`。
  - 预计磁盘：约 15–25 GB（清理 runner 后足够）。
  - 预计时间：25–50 分钟（16GB RAM 下用 LTO=none/thin 视内存而定）。
  - 风险：ACK 6.18 GKI 是否完全支持纯 make 构建需在 Actions 上验证；模块构建/厂商模块 target 后续再评估 Kleaf。
- 路线 C：两条路线都准备，先 B 验证 Image 与命名，再 A 验证 Kleaf/vendor 模块/ramdisk。

## 待用户确认

1. 选择构建路线（A/B/C）；
2. 确认 workflow 草案与资源预估后，才写入 `.github/workflows/`。

## 其他关联

- 阶段 0 步骤 11（GKI Image 和模块构建验证）依赖本项；在确认前无法完成该步骤。
