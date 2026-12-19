# 阶段 1 参考源摘录与链接（只存摘录/结论，不存整仓源码）

- 日期：2026-12-20
- 规则：参考源码仅作事实提取，未复制任何 vendor/Windows 代码片段进入仓库；后续实现为自写代码。

## 4.14 downstream（LineageOS `android_kernel_xiaomi_sm8150`，分支 `lineage-22.2`）

- 仓库：https://github.com/LineageOS/android_kernel_xiaomi_sm8150/tree/lineage-22.2
- 关键路径（均通过 raw.githubusercontent.com 只读查阅）：
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/cepheus/cepheus-sm8150.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/cepheus/cepheus-pinctrl.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/cepheus/cepheus-audio-overlay.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/common/xiaomi-sm8150-common.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/common/xiaomi-sdx50-sm8150-common.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/common/smb1390.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/base/sm8150.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/base/sm8150-pinctrl.dtsi`
  - `arch/arm64/boot/dts/qcom/Makefile`（`cepheus-sm8150-overlay.dtbo-base := sm8150-xiaomi.dtb ...`）

摘录要点：
- Touch: `fts@49` `st,fts`, IRQ `<122 0x2008>`, reset `<12>`, VDD fixed reg `tlmm 84`, AVDD `pm8150l_l1`, `st_fts_f1.ftb`.
- NFC: `nq@28` `qcom,nq-nci`, IRQ `<47>`, FIRM `<48>`, CLKREQ `<113>`; VEN 在 cepheus overlay 为 `tlmm 103`，在 xiaomi-sdx50 common 为 `tlmm 41`，base pinctrl 覆盖 `nfc_enable_active` pins 为 `gpio41/gpio48`。
- Wireless charger: `idtp9220@3b` `idt,p9220` @ se4, IRQ `<90>`, enable `<104>`, wpc-det `<pm8150b_gpios 7>`.
- Charge pump: `smb1390` @ se4（由 `smb1390.dtsi` 定义），slave 中断 SPMI `0x2 0xC5`。
- Audio amp: `cs35l41@40` @ se4, reset `<89>`, IRQ `<10>`; 另有 `tas2557@4c`（IRQ `<60>`，可能为其它变体）。
- Panel: `dsi_samsung_fhd_ea8076_f1mp_cmd` / `f1p2_cmd` / `f1p2_2_cmd` / `f1_cmd` / `ea8076_cmd`; TE `<8>`, reset `<6>`; `disp_vci_vreg` `<21>`; `vdd_boost_vreg` `<pm8150b_gpios 5>`; DCS 背光 2..2047.
- BT: `bt_wcn3990` (`qca,wcn3990`), supplies `pm8150_l7` / `pm8150l_l2` / `pm8150l_l11`; UART se12/se13 enabled.
- UFS: `ufshc_mem` supplies `pm8150_l10`, `pm8150_s4`, `pm8150_l9`; `ufsphy_mem` `pm8150_l5`, `pm8150l_l3`, `qcom,ufs-phy-qmp-v4`.

## Windows 驱动仓库

- 仓库：https://github.com/qaz6750/XiaoMi9-Drivers
- `Status.md`（main）：Touch/Battery/Cellular/WiFi/BT/UFS/GPU/USB/Sensor ✅；Type-C Charge “Slow charging only.”；Wireless charge “Although it does not have driver support, it can still be used. Slow charging only.”；NFC ❌；Fingerprint ❌；Camera ⚠️；Future Development 列 “Improve the multi-finger input experience of the touch driver.”、“Implement basic control over the wireless charging chip.”。
- `components/QC8150/README.md`（来自 WOA-Project `windows_silicon_qcom_hana` BSP）：列出非功能项含 “NFC (QRD)”、“SMB1355 and SMB1390 dual mode (MTP)”、“Type-C role detection (very unreliable)”、“Command Mode MIPI DSI Display Panels with Display Stream Compression turned off” 等。
- 目录结构：`components/QC8150/Drivers/{Audio,Battery,Bluetooth,Camera,Cellular,Graphics,SOC,Subsystems,USB,USBFn,USBHost,VibrationMotor,...}`；`components/Devices/Cepheus/{Drivers,Extensions,Firmware,Platform,Settings,Setup}`（仅目录清单，未取二进制）。

## 芯片识别（Device Info HW）

- https://deviceinfohw.ru/devices/item.php?item=78919
- https://deviceinfohw.ru/devices/item.php?item=33628
- 关键值：LCM `dsi_samsung_fhd_ea8076_f1p2_cmd_display`；TOUCHSCREEN `fts`；ACCEL/GYRO `lsm6ds3c`；ALSPS `tcs3701`；MAG `ak0991x`；CHARGER `idtp9220`；NFC `nq-nci`；AUDIO `cs35l41`；FINGERPRINT `goodix`；WIFI `wcn3990`；MODEM `1.0.c3-...`。

## mainline / postmarketOS

- https://linux-msm.github.io/mainline-status/soc/sm8150 ：SM8150 支持版本（UFS 5.6、UFS ICE 5.14、DSI 6.3、GPU 5.9、WLAN 5.11、USB Type-C 6.8、USB OTG 6.8、PCIe 5.19、Remoteproc 5.6、FastRPC 5.16、TSENS 5.9、LMH 5.18 等）；Audio/LPASS、Camera、Video 未列支持版本。
- https://wiki.postmarketos.org/wiki/Xiaomi_Mi_9_(xiaomi-cepheus) ：cepheus 主线可用 USB Networking、Battery、Partial Screen、Touch；Audio/Camera/WiFi/BT/GPS/Modem/Sensors 标为 Untested；Kernel package `linux-xiaomi-cepheus`（out-of-tree）。
- cepheus 初始 DTS 补丁：https://lore.kernel.org/linux-arm-msm/b017d65e-35cc-4415-a5a1-ccf7d56bb3c7@linaro.org/T/ （reserved-memory 覆盖、simple-framebuffer 1080×2340、gpio-keys、vph_pwr、vreg_s4a_1p8、regulator 等）。
- postmarketOS SoC 页面（SM8150）：https://wiki.postmarketos.org/wiki/Qualcomm_Snapdragon_855_(SM8150) （Audio wcd934x WIP、IPA v4.1 WIP 等）。
- EA8076 panel 补丁（未合入）：https://lists.freedesktop.org/archives/dri-devel/2025-July/516761.html 、https://lore.kernel.org/linux-devicetree/20250723145208.338162-4-alicja.michalska@9elements.com/ 。
- UniXNU-cepheus 实测：https://github.com/didazhiqian/UniXNU-cepheus1 （LCM `dsi_samsung_fhd_ea8076_f1p2_cmd_display`、touch `ST-FTS compatible="st,fts" I2C 0x49 FTS521`）。

## 本地 6.18 树（`ack-6.18/`）

- 详见 `docs/hardware-facts.md` §1/§2 引用路径；关键结论：无 cepheus DTS；`gki_defconfig` 仅核心（未启用 SM8150 平台驱动）；UFS ICE 为 legacy 形态且 binding 不列 sm8150 standalone 兼容项；IPA 无 v4.1/sm8150；无 EA8076/PM8150B charger/TCS3701/NQ-NCI/P9220 驱动。
