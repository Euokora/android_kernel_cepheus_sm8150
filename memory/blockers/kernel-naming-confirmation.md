# 阻塞/待确认：内核版本命名规则实现方式与短哈希长度

- 日期：2026-12-19
- 状态：等待用户确认（project.md "人工把关环节"明确列出）
- 目标格式：`<内核版本>-Euokora-<提交ID节选>`，如 `6.18.39-Euokora-a1b2c3d4e5f6`；短哈希默认 12 位。

## 侦察事实

- `ack-6.18/Makefile`：VERSION=6, PATCHLEVEL=18, SUBLEVEL=39 → 内核版本 `6.18.39`。
- `arch/arm64/configs/gki_defconfig` 第 1 行：`CONFIG_LOCALVERSION="-4k"`。若不处理，release 会带 `-4k`，不符合目标格式。
- `scripts/setlocalversion`：最终输出 `${KERNELVERSION}${file_localversion}${config_localversion}${LOCALVERSION}${scm_version}`。
- ACK 6.18 的 `build.config.gki*` 已是废弃桩（source 即报错），构建系统为 Kleaf/Bazel；仓库内不含 `build/kernel/kleaf`（通常来自 kernel/build 仓库）。
- 上游 Kleaf（kernel/build 仓库提交 26a89895…）会自行改写 CONFIG_LOCALVERSION 为 `<原值><android_release><kmi-gen><STABLE_SCMVERSION>`，
  并用 `scripts/setlocalversion` 计算 STABLE_SCMVERSION。因此若走 Kleaf，最终 release 字符串会被 Kleaf 再加工。

## 候选实现

- 方案 1（推荐，构建系统无关）：修改 `scripts/setlocalversion`，在其末尾增加本项目分支：
  当 `git rev-parse --short=12 HEAD` 可用时，直接输出 `${KERNELVERSION}-Euokora-<12位>`；
  同时把 gki_defconfig 的 `CONFIG_LOCALVERSION="-4k"` 改为空/移除，避免 `-4k` 混入。
  若走 Kleaf，还需确认 Kleaf 的注入是否覆盖该结果（可能需在 Kleaf 参数/规则层面传 local_version）。
- 方案 2：通过 `CONFIG_LOCALVERSION` 在构建时传入（Kleaf `--local_version` / 工作流生成 config fragment）。
  不修改 setlocalversion，但依赖具体构建系统的参数语义，且提交 ID 随 commit 变化，必须由构建脚本每次计算。
- 短哈希长度：默认 12 位（`git rev-parse --short=12 HEAD`）；可选 16 位。

## 需要用户确认

1. 实现方式选方案 1 还是方案 2（或 Kleaf `--local_version` 的具体用法）；
2. 短哈希长度 12 或 16。
确认后写入 `memory/decisions/2026-12-19-kernel-naming.md` 并实施。
