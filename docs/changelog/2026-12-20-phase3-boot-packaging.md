# 阶段 3 补充：cepheus 旧分区模式确认、boot 卡刷包与触控 I2C 依赖修复

- 日期：2026-12-20
- 触发：用户询问当前产物是否符合 cepheus 旧分区模式（无 init_boot、只有 boot + retrofit super），是否可在产物中打包卡刷包，以及当前硬件支持与最小启动可行性。

## 1. 分区与启动镜像事实结论

- cepheus 原厂/4.14 为 **A-only 非动态分区**；retrofit 动态分区的 ROM 增加 `super`，但 `boot` 仍是独立物理分区（不在 super 内），**没有** `init_boot`、`vendor_boot`、A/B slot。
- 参考 LineageOS `sm8150-common` `BoardConfigCommon.mk`（cepheus，非 VAB 分支）：`BOARD_BOOT_HEADER_VERSION := 2`、`BOARD_INCLUDE_DTB_IN_BOOTIMG := true`、`BOARD_KERNEL_SEPARATED_DTBO := true`、`BOARD_BOOTIMAGE_PARTITION_SIZE := 134217728`、`BOARD_DTBOIMG_PARTITION_SIZE := 33554432`；`BOARD_KERNEL_IMAGE_NAME` 在非 legacy（动态分区）模式为 `Image`，ramdisk 为 LZ4。
- 之前的产物只有 `Image`、DTB、modules、config 和 **vendor_boot 形态**的 `vendor-ramdisk-modules-*.cpio.gz`，没有 boot 镜像或卡刷包；直接把 `Image` 写进 boot 会丢失 ramdisk，**不符合** cepheus 部署形态。`vendor_boot` ramdisk 在 cepheus 上也无分区可放。

## 2. 修改

1. `device/xiaomi/cepheus/cepheus.config`
   - 新增 `CONFIG_I2C=y`、`CONFIG_I2C_QCOM_GENI=y`、`CONFIG_QCOM_GPI_DMA=y`。
   - 原因：gki_defconfig 未启用 I2C GENI；且 i2c17（QUPv3 SE17）的 FIFO 接口被禁用，`i2c-qcom-geni` probe 必须经 `gpi_dma2` 取得 tx/rx DMA 通道，否则触控模块无法 probe。此前 CI 只验证了 `.ko` 能编译/KMI 合规，未覆盖这两项运行依赖。
2. `ack-6.18/arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`
   - 启用 `&gpi_dma2 { status = "okay"; }`（`i2c17` 的 `dmas` 引用）。
3. `.github/workflows/build-gki.yml`
   - 配置断言加入 `I2C`、`I2C_QCOM_GENI`、`QCOM_GPI_DMA`。
   - 移除无用的 `vendor-ramdisk-modules-*.cpio.gz`（cepheus 无 vendor_boot）。
   - 新增 `Package AnyKernel3 flashable zip (cepheus legacy boot)`：用仓库内 `packaging/anykernel3/` 运行时 + 新构建的 `Image`、`dtb`、`cepheus_touch.ko` 生成 `dist/cepheus-AnyKernel3-<KVER>.zip`；校验必需成员、`Image`/`dtb` 与构建产物逐字节一致、写出 `SHA256SUMS` 与 `anykernel3-contents.txt`。
4. `packaging/anykernel3/`（新增，随仓库提交，构建时不联网）
   - 最小 AnyKernel3 运行时：`META-INF/com/google/android/{update-binary,updater-script}`、`tools/{ak3-core.sh,magiskboot,busybox}`、`LICENSE` 及二进制对应许可证 `LICENSE.magisk`、`LICENSE.busybox`；上游固定 commit `41f04bdb4ee30a44e429c2c1131d5e8bb32b15f1`。
   - 自写 `anykernel.sh`：`device.name1=cepheus`、`BLOCK=/dev/block/bootdevice/by-name/boot`、`IS_SLOT_DEVICE=0`、`RAMDISK_COMPRESSION=auto`、`PATCH_VBMETA_FLAG=auto`；`dump_boot` 后把 `ramdisk/lib/modules/cepheus_touch.ko` 登记到 `/lib/modules/modules.load`（幂等），再 `write_boot` 原地重打包 boot 分区（保留现有 ROM 的 ramdisk/cmdline/header，并替换 kernel 与 DTB）。不触碰 super 内分区、不写 dtbo/vbmeta 分区。
   - 说明文档 `packaging/anykernel3/README.md` 记录来源、许可证、裁剪的可选工具（`fec`/`httools`/`lptools`/`magiskpolicy`/`snapshotupdater`）及原因。
5. 文档/记忆：`docs/modules/touch.md`（配置依赖、gpi_dma2、验证状态/风险）、`docs/changelog/2026-12-20-phase3-boot-packaging.md`（本文件）、`memory/decisions/2026-12-20-cepheus-legacy-boot-packaging.md`、`memory/blockers/boot-image-validation.md`。

## 3. 当前硬件支持与最小启动判断（截至本次修改）

- 已编译/已启用（均未真机验证）：UFS 控制器 + QMP UFS PHY + standalone ICE + RPMh regulators（UFS 供电 L5/L9/L10/S4/L3）、GCC/RPMh 时钟、TLMM pinctrl、apps SMMU、GENI debug UART（uart2 console）、I2C GENI + GPI DMA（本次补上）。
- 触控 FTS521：`cepheus_touch.ko` 已编译并通过 KMI 检查；本次补上 I2C/GPI DMA 依赖后可 probe（仍缺固件加载、未真机验证）。
- 未实现/未启用：显示（DRM_MSM 未启用、无 EA8076 panel 驱动，相关节点 disabled；无显示输出）、USB/ADB（`USB_DWC3_QCOM`、QMP USB PHY、PM8150B Type-C 未启用且无 DT）、WiFi/BT（驱动未启用/无板级 DT）、充电/电池（无 charger/FG 驱动）、传感器（无 AP 节点/驱动）、音频（无 SM8150 ASoC machine）、NFC、Modem/IPA v4.1、摄像头、指纹。
- **最小启动结论**：还不能达到“可用的最小启动”。当前最多只能尝试内核启动到 first-stage init（依赖 boot ramdisk 与 UFS/DTB 正常），但没有显示（黑屏）且没有 USB/ADB（也没有确认可用的 UART2 pinmux），用户无法观察或交互；此外 ROM 的 vendor 分区/内核模块是按 4.14 构建，4.14 `.ko` 不能在 6.18 加载，必须由 6.18 内置或自写模块覆盖。下一步最小验证闭环建议先补 USB（DWC3-QCOM + QMP USB PHY + PM8150B Type-C + DT，获得 adb/日志）或 UART2 pinctrl + ramoops 读取；随后再补显示/面板。

## 4. 质量自检

- 配置/DT：`CONFIG_I2C`/`I2C_QCOM_GENI`/`QCOM_GPI_DMA` 由 CI 合并后断言 `=y`；`&gpi_dma2` 仅启用已有 SoC 节点，无新增 binding/属性；`dtbs_check` 由 CI 重新验证（本次未本地构建）。
- 打包脚本：`set -euo pipefail`，必需成员逐一断言，`Image`/`dtb` 与构建产物 `cmp` 一致，工具可执行位在生成 zip 前后均有断言；失败即退出。
- 运行时：`anykernel.sh` 仅写 boot 分区，保留原 ramdisk/cmdline；`modules.load` 仅在缺少 `cepheus_touch.ko` 时追加（幂等）；不写 super 内分区/dtbo/vbmeta 分区；`sh -n` 通过。
- 第三方：固定上游 commit 与许可证（`LICENSE`、`LICENSE.magisk`、`LICENSE.busybox`），未引入网络构建依赖。
- 未满足/待验证项已写入 `memory/blockers/boot-image-validation.md`（CI 未跑、真机未验、dtbo/ramdisk 模块加载与最小启动缺口）。

## 5. 待真机验证与风险

- 未推送，新 workflow 尚未经 CI 验证。
- AK3 在 cepheus 的 TWRP/Lineage recovery 上解包/重打包 header v2、LZ4 ramdisk、输出 boot-new.img 大小是否 ≤ 现有 boot 分区；`dtb` 替换后与现有 ROM 的 `dtbo` 分区叠加是否兼容（本次不写 dtbo；若启动失败先记录日志/尝试空 dtbo 或回刷原 dtbo）。
- boot ramdisk 内 `/lib/modules/modules.load` 能否被该 ROM 的 first-stage init 读取；若不支持，先解决 USB/adb 后手动 `insmod cepheus_touch.ko`。
- 触控 v1 仍不加载 `/vendor/firmware/st_fts_f1.ftb`，CRC/CX 初始化风险保留（见 `memory/blockers/touch-v1-device-validation.md`）。
