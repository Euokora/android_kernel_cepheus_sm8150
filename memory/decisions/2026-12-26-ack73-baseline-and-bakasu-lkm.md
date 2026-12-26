# 决策：升级到 ACK 7.3 LTS；BakaSU 改为 LKM 由 AnyKernel3 写入 ramdisk

- 日期：2026-12-26
- 状态：用户拍板，执行中
- 关联：`project.md`、`memory/discoveries/kernel-baseline.md`、`packaging/anykernel3/anykernel.sh`

> 更新（2026-12-26 晚）：用户要求 `ack-7.3/` 保持干净 ACK 基线，BakaSU 不得 vendored 进内核树。第 3 条改为树外 LKM：源码位于 `third_party/bakasu/`，`ack-7.3/drivers/kernelsu/` 与 `drivers/Kconfig`/`Makefile` 接入已移除，内核 `.config` 不含 `CONFIG_KSU*`。详见 `memory/decisions/2026-12-26-clean-ack-baseline-bakasu-out-of-tree.md`。

## 决定

1. 移除 `ack-6.18/`（android17-6.18，6.18.39 基线退役），拉取 ACK 7.3 LTS 作为 `ack-7.3/`：
   - 分支 `android18-7.3-lts`，当前 Makefile 版本 `7.3.6`，基线 commit `eeb97cbfb69f326d2a90a3de6db6b4c7a95b3bf7`（另有 `android18-7.3` = 7.3.2，非 LTS，不采用）。
   - 7.3 的 KMI 符号列表目录仍为 `gki/aarch64/symbols/`（base、db845c、desktop、kunit、virtual_device），结构与 6.18 相同。
2. 按 7.3 重新适配 KMI / 板级适配：6.18 已有的板级改动（sm8150.dtsi UFS power-domain + standalone ICE + refgen、sm8150-xiaomi-cepheus.dts、EA8076 panel 驱动与 binding、st,fts.yaml、qcom.yaml/ufs.yaml/inline-crypto-engine.yaml 增补、u_serial.c 128KiB console 缓冲、cepheus.config）逐个迁移到 7.3 并通过 dtbs_check / KMI 检查。
3. **BakaSU 不再内置（不再 `CONFIG_KSU=y`）**，改为 LKM：
   - BakaSU 内核源码随树 vendored 在 `ack-7.3/drivers/kernelsu/`（GPL-2.0-only）；
   - 配置 `CONFIG_KSU=m` + `CONFIG_KSU_TRACEPOINT_HOOK=y`（Tracepoint Syscall Redirect，GKI 2.0 下 LKM 唯一支持），禁止 SUSFS/KPM；
   - GitHub Actions 构建产出 `kernelsu.ko`，打包进 AnyKernel3；`anykernel.sh` 刷机时写 `$RAMDISK/lib/modules/kernelsu.ko` 并在 `modules.load` 注册 `kernelsu.ko`，由 first-stage init 加载。
4. 全部构建（Image / modules / 7.3 DTB / dtbs_check / vendor 模块 / kernelsu.ko / AnyKernel3）一律走 GitHub Actions；本地禁止编译。
5. `project.md` 已按新状态重写（ACK 7.3 LTS、BakaSU LKM、全 Actions 构建、当前状态与阶段 A–D）。

## 理由

- 用户明确要求：移除 6.18，拉取最新 ACK 7.3 LTS，重新适配 7.3 KMI；BakaSU 不再内置、改 LKM 并经 AnyKernel3 写入 ramdisk；构建全部通过 GitHub workflow；更新过期 project.md。
- 6.18 阶段真机已证明内核可启动、USB g_serial 控制台与 DRM boot log 可用；UFS power-domain 修复生效；first-stage init 因 by-name/system 失败（6.7s 早期日志被 8KB 串口缓冲丢失，根因待再验证）——7.3 上需重新验证。

## 备份

- 设备当前为原厂 4.14 ROM（CP2A.260605.016 / 4.14.357-XTurbo-v3.0），adb root 可用。
- 刷前备份：`E:/Cepheus/artifacts/backup-20261226/boot-backup-cepheus-20261226.img`（128MiB）、`dtbo-backup-cepheus-20261226.img`（32MiB），SHA-256 与 12-20 备份一致。

## 补充（2026-12-27）

- CI run `51978980141` 暴露：BakaSU LKM 在 7.3 下编译/链接通过但 modpost 报 69 个未导出符号；
  这些符号在 7.3 ACK 源码中无 EXPORT_SYMBOL，属 KernelSU LKM 设计（设备侧由 ksuinit/lkmloader
  依据 /proc/kallsyms 改写 .ko 符号后再加载）。因此 `modules.load` 直接 insmod 方案不可行，
  `kernelsu.ko` 现仅作为 artifact 产出，不注入 ramdisk；LKM loader 集成另立任务。
  详见 `memory/discoveries/bakasu-lkm-loader.md`。
