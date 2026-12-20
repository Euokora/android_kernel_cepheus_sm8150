# 阻塞/待验证：cepheus boot 卡刷包与最小启动

- 日期：2026-12-20
- 状态：**等待推送触发 CI → 真机验证**（本轮未推送）
- 关联：`docs/changelog/2026-12-20-phase3-boot-packaging.md`、`packaging/anykernel3/README.md`、`memory/decisions/2026-12-20-cepheus-legacy-boot-packaging.md`

## 待 CI 验证（推送后）

1. 配置断言 `CONFIG_I2C=y`、`CONFIG_I2C_QCOM_GENI=y`、`CONFIG_QCOM_GPI_DMA=y` 通过；`dtbs_check` 接受 `&gpi_dma2` 启用。
2. `Package AnyKernel3 flashable zip` 步骤成功：`dist/cepheus-AnyKernel3-<KVER>.zip` 生成，成员齐全，`Image`/`dtb` 与构建产物一致；`update-binary`/`magiskboot`/`busybox` 在 git 中保持可执行位。
3. artifact 中不再有 `vendor-ramdisk-modules-*.cpio.gz`，包含新的 AnyKernel3 zip。

## 待真机验证（失败即停，保留日志）

1. recovery（TWRP/Lineage）刷入 `cepheus-AnyKernel3-<KVER>.zip`：能 dump boot、解析 header v2 + DTB + LZ4 ramdisk、重打包成功、大小不超过原 boot.img/分区（若报 `New image larger than target partition` 或 `Splitting image failed`，返回完整 recovery 日志）。
2. 首次启动：UFS/ICE 探测、regulator/pinctrl/clock/SMMU 探测；内核是否到 first-stage init；若启动失败，提供 UART/pstore/ramoops 日志或至少 fastboot `dmesg`?（见下）。
3. 现有 ROM 的 dtbo overlay 与自写 DTB 是否兼容；若出现 dtbo/overlay 相关启动失败，记录并评估空 dtbo 或替换 dtbo 方案。
4. 触控模块是否被 first-stage init 从 boot ramdisk `/lib/modules/modules.load` 加载并 probe；若未加载，待 USB/adb 可用后手动 `insmod cepheus_touch.ko` 并取 `dmesg`。

## 最小启动缺口（尚未实现）

- 显示：`CONFIG_DRM_MSM` 未启用，无 EA8076 panel 驱动/节点，无画面输出。
- USB/ADB：`USB_DWC3_QCOM`、`PHY_QCOM_QMP_USB`、PM8150B Type-C 等未启用，无 USB 板级 DT/节点，无 adb/日志通道；UART2 已设 console 但未配置 UART2 pinctrl，是否可用未确认。
- 充电/电池：无 PM8150B charger/FG 驱动；系统可能无法正常充电管理/电量显示。
- 其他：WiFi/BT、传感器、音频、NFC、Modem/IPA、摄像头、指纹未实现；ROM vendor 分区内 4.14 内核模块不能加载到 6.18。

## 建议下一步（待用户确认优先级）

1. 先推送当前提交验证 CI 产出卡刷包，并做一次真机 boot-only 尝试（只替换 boot，可随时 fastboot 回刷原 boot.img）。
2. 若需可观测的最小启动：优先补 USB/ADB（dwc3-qcom + QMP USB PHY + PM8150B Type-C + DT/配置）或 UART2 pinctrl + ramoops；再补显示（EA8076 panel + DRM MSM）。

## 补充（2026-12-20 12:xx）：USB 串口调试通道

- 新增 USB 2.0 gadget + HS PHY + PM8150B Type-C + SPMI/regmap/vbus 配置和 DT，`g_serial`（CDC ACM）+ `U_SERIAL_CONSOLE`，AK3 `patch_cmdline` 追加 `console=ttyGS0`，用于无显示/adb 时读取内核日志。详见 `docs/modules/usb-debug.md`、`memory/blockers/usb-serial-debug-validation.md`。
- 仍待推送触发 CI 与真机验证；`g_serial` 占用 UDC，后续系统启动后需切换/关闭才能用 configfs adb。
