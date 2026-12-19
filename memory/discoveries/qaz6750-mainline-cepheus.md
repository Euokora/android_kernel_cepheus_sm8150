# qaz6750/linux-downstream 主线 cepheus 移植侦察（6.18.y / 7.1.y）

- 记录日期：2026-12-20
- 来源：`https://github.com/qaz6750/linux-downstream`（fork of `gregkh/linux`），分支 `linux-xiaomi-6.18.y`（tip `01df741146fe`，基于 Linux 6.18.44）、`linux-xiaomi-7.1.y`（默认分支，tip `37c7d8e08ece`）、`linux-xiaomi-7.2.y`（tip `58e7295cfeca`，仅稳定版）、`linux-xiaomi-6.15.y`、`linux-xiaomi-6.16.y`；另 `qaz6750/kernel_linux_6.6`（分支 `kernel_6.6`）与其 README 状态表。
- 性质：只读侦察摘录。数字与路径均来自上述分支的原始文件/提交，不构成可复制代码。

## 1. 分支组织与补丁栈

- `linux-xiaomi-6.18.y` 在 `Linux 6.18.44`（`1efe5d048a39`）之上有约 75 个非上游提交，全部为板级/SoC 级支持（cepheus + raphael）：DTS、defconfig、驱动、binding、SoC dtsi 节点。
- `linux-xiaomi-7.1.y` 同样携带 cepheus：`arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts` 与 6.18.y **完全一致（diff 为 0）**；驱动/配置有小幅适配。
- `linux-xiaomi-7.2.y` 当前为纯 7.2.3 稳定树（无 cepheus 文件）——即“新版本分支先跟稳定基线，再前移板级补丁”的节奏。
- `linux-xiaomi-6.18.y` 的 cepheus 相关文件：
  - `arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`（1166 行，BSD-3-Clause，`Copyright (c) 2024, Zeyan Li`），`sm8150-xiaomi-raphael.dts`
  - `arch/arm64/boot/dts/qcom/sm8150-wcd9340.dtsi`、`sm8150.dtsi` 增补（5925 行 vs 本地 ACK 6.18.39 的 5406 行）
  - `arch/arm64/configs/cepheus_defconfig`（8149 行，header 显示由 6.15.0 生成后持续手改；`raphael_defconfig`）
  - 驱动：`drivers/input/touchscreen/fts_521/`、`drivers/gpu/drm/panel/panel-samsung-ea8076-f1mp.c`、`panel-ss-ea8076-global.c`、`drivers/power/supply/idtp9220.c`、`qcom_smbx.c`（增补 smb5）、`qcom_fg.c`、`drivers/input/misc/qcom-spmi-haptics.c`、`sound/soc/qcom/sm8150.c`、`sound/soc/codecs/tfa9872.c`、`drivers/net/ipa/`（增补 4.1）、`drivers/media/platform/qcom/camss/`（增补 SM8150）、`Documentation/devicetree/bindings/media/qcom,sm8150-camss.yaml`、`.../crypto/qcom,inline-crypto-engine.yaml`（增补 sm8150 兼容项）、`.../net/qcom,ipa.yaml`（增补）。

## 2. 补丁/驱动清单（6.18.y，摘录关键提交）

| 提交 | 主题 | 文件/规模 |
|---|---|---|
| `c27f0009b529` | Initial addition of device tree for Cepheus | `sm8150-xiaomi-cepheus.dts` |
| `50dbbeeddd1d` | Add defconfig related to Cepheus | `cepheus_defconfig` |
| `38259a23b361` | input: Transplanting ST FTS V521 touchscreen driver from downstream | `drivers/input/touchscreen/fts_521/{fts.c,fts.h,fts_fw.h,fts_proc.c,fts_lib/*}`；**37948 行**，含 `CONFIG_TOUCHSCREEN_ST_FTS_V521`、`FTS_FOD_AREA_REPORT`、`TOUCHSCREEN_ST_DEBUG_FS`；**为下游驱动移植，禁止复制** |
| `a8100d7639e2` | input: fts_521: Adapt to the of_get_named_gpio API | 触摸 API 适配 |
| `b734e12a93f2` | drm/panel: samsung: Add samsung EA8076 F1MP Panel driver | `panel-samsung-ea8076-f1mp.c`（406 行 patch；无 yaml binding） |
| `34c3c7f61a68` | drm/panel: samsung-ea8076: Add missing initialization commands and update API | 面板初始化/API 修复 |
| `4f8c59d93123` | drm/panel: samsung: Add SS(samsung) EA8076 global Panel driver | `panel-ss-ea8076-global.c`（无 yaml） |
| `2f5451d8ca13` / `393794c4e0df` | (6.15.y) samsung EA8076 驱动初始/API 更新 | 同上 |
| `ccdeb3a9a82d` | power: supply: add IDT P9220 wireless receiver driver | `idtp9220.c`（535 行 patch，Kconfig `CHARGER_IDTP9220`，无 yaml） |
| `af1befa1438d` / `ea55824a79b0` | cepheus: add P9220 receiver / enable | DTS + defconfig |
| `6e5294e99b59`、`62944af883b9` | power: supply: Add driver for Qualcomm PMIC fuel gauge；power: qcom_fg: Add initial pm8150b support | `qcom_fg.c`（319 行 patch，Kconfig `BATTERY_QCOM_FG`，无 yaml） |
| `7e5876988c3d` 等 6 个 | power: supply: qcom_smbx: add smb5 support / aicl rerun / health / remove __counted_by / max current / charge-term | `qcom_smbx.c`（主树 6.18 已有 pmi8998/pm660 支持，此分支增补 smb5） |
| `e72b959e586b`、`12f06cf3e0a4`、`69b100ad5dca`、`952fd1477de7` | Input: add Qualcomm SPMI haptics driver；pm8150b: add haptics peripheral；cepheus enable haptics | `qcom-spmi-haptics.c`（766 行 patch，Kconfig `INPUT_QCOM_SPMI_HAPTICS`，无 yaml） |
| `7dfac47c8e1d`、`27bc6c5e0db5`、`c54e2c083814`、`20d285224d18`、`01604aafd006`、`3325cd871a94`、`ddabc569c3b6` | ASoC: qcom: SM8150 machine driver / slimbus / QUATERNARY_MI2S_RX / configure CS35L41 / audio DT / APR protection-domain / SLIM+q6asm fixes | `sound/soc/qcom/sm8150.c`（176 行 patch，Kconfig `SND_SOC_SM8150`，无 yaml） |
| `8b3d5a28d2b9` | sound: codecs: add TFA9872/74 codec driver | `tfa9872.c`（376 行 patch） |
| `cd78d75620df`、`7439eae42395` | drivers: net: ipa: Working support for IPA on sm8150；cepheus: Add support for IPA | 1195 行 patch：`ipa_data-v4.1.c`、`reg/ipa_reg-v4.1.c`、`ipa_main.c`、`ipa_reg.h`、`qcom,ipa.yaml`、`sm8150.dtsi` ipa 节点 |
| `fe133e516b85`、`d0ed58225afe`、`6ecc0bb888f1`、`47e4419f3be4`、`1b14435c5817` | camss: add support for SM8150；dt-bindings sm8150-camss；dtsi CAMSS+CCI 节点；CSIPHY 1.2；config 启用 CAMSS/CAMCC/CCI | `qcom,sm8150-camss.yaml`（501 行 patch）等 |
| `81ef5b187bdc`、`f049d1e694c6` | arm64: dts: qcom: sm8150: Use standalone ICE node for UFS；dt-bindings: crypto: ice: Document sm8150 inline crypto engine | `sm8150.dtsi`：删除 ufs 的 `reg-names = "std","ice"`，改为 `qcom,ice = <&ice>`；新增 `ice: crypto@1d90000`，`compatible = "qcom,sm8150-inline-crypto-engine", "qcom,inline-crypto-engine"`；yaml 兼容项列表加入 `qcom,sm8150-inline-crypto-engine` |
| `65717c4398c8`、`f6bc8f42d6e5` | sm8150: add refgen regulator / restore refgen provider on 6.18 | `refgen: regulator@88e7000`，`compatible = "qcom,sm8150-refgen-regulator", "qcom,sdm845-refgen-regulator"`；PCIe/UFS 等挂 `refgen-supply` |
| `2340c1722e3e` | arm64: dts: qcom: sm8150-xiaomi-cepheus: fix NFC enable GPIO | `enable-gpios` 由 `<&tlmm 41 GPIO_ACTIVE_HIGH>` 改为 `<&tlmm 103 GPIO_ACTIVE_HIGH>`（说明：按 downstream Xiaomi 硬件配置） |
| `2bb73913dfd0` / `119523e242d6` | cepheus: Add NFC support | `nxp,nxp-nci-i2c` 节点（走主树通用 binding，未新增 yaml） |
| `d66086f5181d` | media: rc: add SPI IR transmitter support for Cepheus | 红外发射 SPI 驱动/节点 |
| `d5c567bfae79` | drm/msm/adreno: disable private VMs on A640 | GPU 适配 |
| `1c794f8a8221`、`7f68adfc4520`、`30b538fe35e1`、`0817548b70a9`、`169b87746cf4` 等 | memory node 命名、speaker DAI、去无用 touch 属性、usb_1_dwc3_hs remote-endpoint、Update to Linux 7.1 | DTS 逐步修正（7.1 与 6.18 的 cepheus DTS 最终一致） |
| `16002f93d5d2`、`49d5b410f358`、`49f7ca83f86c`、`1455881a7e8c`、`a4fad788de9c`、`7aa9dd8c2963` 等 | cs35l41 PUP/PDN 中断轮询改固定延时、cs35l41 编为模块、移除蓝牙固件自定义地址、qrtr 编为模块、config 更新、裁剪未用驱动 | 版本适配/收敛 |

## 3. 硬件事实摘录（`sm8150-xiaomi-cepheus.dts`，6.18.y 与 7.1.y 相同）

### 3.1 机型标识 / 内存 / 保留内存
- `model = "xiaomi Mi 9"`；`compatible = "xiaomi,cepheus", "qcom,sm8150-cdp", "qcom,sm8150"`；`qcom,msm-id = <339 0x20000>`；`qcom,board-id = <37 0>`；`qcom,pmic-name = "PM8150"`。
- `memory@80000000`：`<0 0x80000000 0 0x3cc00000>`, `<1 0x40000000 0 0xc0000000>`, `<0 0xc0000000 0 0x80000000>`；`ddr_device_type = <0x08>`。
- 保留内存（覆盖 `sm8150.dtsi` 默认值，全部 `no-map`）：
  - `tz_mem@86200000` 0x5500000；`adsp_mem@8be00000` 0x2200000；`mpss_mem@8e000000` 0x9600000；`venus_mem@97600000` 0x500000；`slpi_mem@97b00000` 0x1400000；`ipa_fw_mem@98f00000` 0x10000；`ipa_gsi_mem@98f10000` 0x5000；`gpu_mem@98f15000` 0x2000；`spss_mem@99000000` 0x100000；`cdsp_mem@99100000` 0x1400000；`cdsp_sec_mem@a4c00000` 0x3c00000；`rmtfs_mem@fe101000` 0x300000（`qcom,rmtfs-mem`，`qcom,client-id=<1>`，`qcom,vmid=<15>`）。
  - `ramoops@a1600000` 0x800000（`console-size` 0x400000，`pmsg-size` 0x200000）。
- 电池：`simple-battery`，`charge-full-design-microamp-hours = <3200000>`，`energy-full-design-microwatt-hours = <12300000>`，`voltage-min-design-microvolt = <3400000>`，`voltage-max-design-microvolt = <4400000>`。
- 固定 regulator：`vreg_disp_vci`（gpio `<&tlmm 21 0>`，boot-on）、`vreg_touch_vddio`（`<&tlmm 84 0>`，startup-delay 4000us，boot-on）、`vreg_vdd_boost`（`<&pm8150b_gpios 5 0>`，always-on）、`vreg_s4a_1p8`（fixed 1.8V，vin=vph_pwr）、`vph_pwr`（3.7V）。
- RPMh regulator 标签（`pm8150-rpmh-regulators` / `pm8150l-rpmh-regulators`）：`l1a 0p75`、`l2a 3p1`、`l3a 0p8`、`l5a 0p875`、`l6a 1p2`、`l7a 1p8`、`l9a 1p2`、`l10a 2p5`、`l11a 0p8`、`l12a 1p8`、`l13a 2p7`、`l14a 1p8`、`l15a 1p7`、`l16a 2p7`、`l17a 3p0`、`s8c 1p3`、`l1c 1p8`、`l2c 1p3`、`l3c 1p2`、`l4c 1p8`、`l5c 1p8`、`l6c 2p9`、`l7c 3p0`、`l8c 1p8`、`l9c 2p9`、`l10c 3p3`、`l11c 3p3`、`bob`。

### 3.2 触控（`&i2c17` = `qupv3_se17_i2c`）
- `fts@49`：`compatible = "st,fts"`；`interrupts = <122 0x2008>`；`pinctrl-0 = <&ts_active>`；`pinctrl-1 = <&ts_int_suspend &ts_reset_suspend>`；`vdd-supply = <&vreg_touch_vddio>`；`avdd-supply = <&vreg_l1c_1p8>`；`fts,pwr-reg-name = "avdd"`；`fts,bus-reg-name = "vdd"`；`fts,irq-gpio = <&tlmm 122 0x2008>`；`fts,reset-gpio-enable`；`fts,reset-gpio = <&tlmm 12 0x00>`；`fts,irq-flags = <0x2008>`；`fts,x-max = <1080>`、`fts,y-max = <2340>`；`fts,default-fw-name = "st_fts_f1.ftb"`；`fts,cfg_0 { tp-vendor = <0x48>; fw-name = "st_fts_f1.ftb"; limit-name = "stm_fts_production_limits.csv"; }`。

### 3.3 显示
- `&mdss_dsi0` → `panel@0`：`compatible = "samsung,ea8076-f1mp"`；`vddio-supply = <&vreg_l14a_1p8>`；`vcie-supply = <&vreg_disp_vci>`；`vci-supply = <&vreg_l13a_2p7>`；`reset-gpios = <&tlmm 6 GPIO_ACTIVE_LOW>`；pinctrl `panel_active/panel_suspend` = `sde_dsi_active/te_active`、`sde_dsi_suspend/te_suspend`；`mdss_dsi0_out data-lanes = <0 1 2 3>`；`mdss_dsi0_phy vdds-supply = <&vreg_l5a_0p875>`。
- GPU：`zap-shader` 固件 `qcom/sm8150/xiaomi/cepheus/a640_zap.mbn`，`memory-region = <&gpu_mem>`。
- 6.6 历史问题（`kernel_linux_6.6` README）：亮度调节时画面撕裂 + `dsi_err_worker: status=5`。

### 3.4 音频
- `&i2c4`：`cs35l41: speaker-amp@40`，`compatible = "cirrus,cs35l41"`；`VA-supply = <&vreg_s4a_1p8>`；`VP-supply = <&vph_pwr>`；`interrupts = <10 IRQ_TYPE_LEVEL_LOW>`；`reset-gpios = <&tlmm 89 GPIO_ACTIVE_HIGH>`；`cirrus,boost-peak-milliamp = <4000>`、`boost-ind-nanohenry = <1000>`、`boost-cap-microfarad = <15>`、`gpio2-src-select = <4>`、`gpio2-output-enable`；`sound-name-prefix = "Speaker"`。
- `&sound`：`compatible = "qcom,sm8150-sndcard"`；`model = "xiaomi cepheus"`；pinctrl `quat_mi2s_active & quat_mi2s_sd0_active`；`mm1-dai-link`（q6asmdai MM1）；`speaker-dai-link`（q6afedai `QUATERNARY_MI2S_RX`，sd-lines 0 → codec `<&cs35l41 0>`）。
- `&wcd9340`（`sm8150-wcd9340.dtsi`，slim@1 codec@1,0，`slim217,250`，IRQ `<&tlmm 123 LEVEL_HIGH>`，时钟 `RPMH_LN_BB_CLK2` 9.6 MHz）：`reset-gpios = <&tlmm 143 GPIO_ACTIVE_HIGH>`；vdd-buck-sido/buck/tx/rx/io 均 `<&vreg_s4a_1p8>`；`qcom,micbias1..4-microvolt = <2700000>`；MBHC 阈值（headset 2.6V、headphone 50mV、buttons 75/150/237/500 mV…）。
- `df60108000ee` 删除了所有麦克风节点配置（最近状态不含麦克风输入）。

### 3.5 充电 / 无线充 / Type-C / 触感
- `&pm8150b_fg { monitored-battery = <&battery>; power-supplies = <&pm8150b_charger>; }`；`&pm8150b_charger { monitored-battery = <&battery>; }`。
- `&i2c4` 注释 `/* Qcom SMB1390 @ 10 */`、`/* IDTP9220 @ 3B */`：`wireless-power@3b`，`compatible = "idt,p9220"`，`interrupts = <90 IRQ_TYPE_EDGE_FALLING>`，`enable-gpios = <&tlmm 104 GPIO_ACTIVE_LOW>`，`power-good-gpios = <&pm8150b_gpios 7 GPIO_ACTIVE_HIGH>`，pinctrl `default/sleep`（IDT 引脚 90），`wakeup-source`。
- `&pm8150b_typec`：`vdd-vbus-supply = <&pm8150b_vbus>`、`vdd-pdphy-supply = <&vdda_usb_hs_3p1>`；`usb-c-connector` power-role/data-role dual、source PDO 5V/3A、sink PDO 5V/3A + 5–12V/3A、`op-sink-microwatt = <10000000>`；`pm8150b_vbus` 500–3000 mA。
- `&pm8150b_haptics`：`qcom,vmax-mv = <2800>`、`qcom,play-rate-us = <5102>`、`wf_0` `wf-vmax-mv = <3600>`、`wf-pattern = [3e 3e]`、`wf-brake-pattern = [02 01 00 00]`、`wf-play-rate-us = <5102>`。
- 闪光灯 `&pm8150l_flash`：led-0 白、led-1 黄，均 `led-max-microamp = <200000>`、`flash-max-microamp = <1000000>`、`flash-max-timeout-us = <1280000>`；`&pm8150l_lpg` led@2/3 红色状态灯（led@1 disabled）。
- USB：`&usb_1 { qcom,select-utmi-as-pipe-clk; }`，`&usb_1_dwc3 { dr_mode = "otg"; usb-role-switch; maximum-speed = "high-speed"; phys = <&usb_1_hsphy>; phy-names = "usb2-phy"; }`；`usb_1_dwc3_hs` → `pm8150b_hs_in`；`usb_1_hsphy` 三路 supply（`vdd_usb_hs_core`、`vdda_usb_hs_1p8`、`vdda_usb_hs_3p1`）。

### 3.6 NFC
- `&i2c9`（100 kHz）：`nfc@28`，`compatible = "nxp,nxp-nci-i2c"`（主树通用 NCI binding，**无需新 binding**）；`interrupts = <47 IRQ_TYPE_EDGE_RISING>`；`enable-gpios = <&tlmm 103 GPIO_ACTIVE_HIGH>`（`2340c1722e3e` 由 41 改成 103，说明为 downstream Xiaomi 配置）；`firmware-gpios = <&tlmm 48 GPIO_ACTIVE_HIGH>`；pinctrl `nfc_default/nfc_sleep`。
- `&tlmm`：`gpio-reserved-ranges = <0 4>, <126 4>`（注释：gpio 0..3 为 NFC SPI，126..129 为 FP SPI）。
- 注：本地 ACK 6.18 的 `drivers/nfc/nxp-nci/i2c.c` 与 `Documentation/devicetree/bindings/net/nfc/nxp,nci.yaml` 已确认支持 `nxp,nxp-nci-i2c` + `enable-gpios` + `firmware-gpios`。

### 3.7 连接（WiFi / BT / 固件路径）
- `&uart13`：`/delete-property/interrupts; interrupts-extended = <&intc GIC_SPI 585 LEVEL_HIGH>, <&tlmm 46 EDGE_FALLING>`；`bluetooth { compatible = "qcom,wcn3998-bt"; vddio-supply = <&vreg_l1a_0p75>; vddxo-supply = <&vreg_l7a_1p8>; vddrf-supply = <&vreg_l2c_1p3>; vddch0-supply = <&vreg_l11c_3p3>; max-speed = <3200000>; }`。
- `&wifi`：`vdd-0.8-cx-mx-supply = <&vdda_wcss_pll>`、`vdd-1.8-xo-supply = <&vreg_l7a_1p8>`、`vdd-1.3-rfa-supply = <&vreg_l2c_1p3>`、`vdd-3.3-ch0-supply = <&vreg_l11c_3p3>`、`qcom,calibration-variant = "xiaomi_cepheus"`。
- remoteproc 固件：`adsp.mbn`、`cdsp.mbn`、`modem.mbn` 位于 `qcom/sm8150/xiaomi/cepheus/`；`remoteproc_slpi` 为 `status = "disabled"`；`49f7ca83f86c` 删除了蓝牙固件自定义固件地址。
- 6.6 历史状态：WiFi 可用；蓝牙“很大概率无法启用”。

### 3.8 UFS / IPA / 相机 / 其它 SoC 节点
- UFS：`&ufs_mem_hc`、`&ufs_mem_phy` 使能；`sm8150.dtsi` 中改为 standalone `ice: crypto@1d90000`（`qcom,sm8150-inline-crypto-engine` + `qcom,inline-crypto-engine`），UFS 节点 `qcom,ice = <&ice>`。
- IPA：`sm8150.dtsi` 新增 `ipa: ipa@1e00000`（`compatible = "qcom,sm8150-ipa"`）、`ipa_data-v4.1.c`、`reg/ipa_reg-v4.1.c`、`qcom,ipa.yaml` 更新。
- 相机：`cci0: cci@ac4a000`、`cci1: cci@ac4b000`、`camss: camss@ac65000`（`compatible = "qcom,sm8150-camss"`）、新增 `qcom,sm8150-camss.yaml`（501 行 patch）。
- `sm8150.dtsi` 其他增补：`uart13: serial@c8c000`、`refgen: regulator@88e7000`、APR（`apr`、`q6afe@4`、`q6asm@7`、`q6adm@8`）、slimbus 节点、wcd9340 dtsi。
- 按键/其它：`vol_up_pin_a`（pm8150 gpio6）、`pon_resin` `KEY_VOLUMEDOWN`、`ai_key` GPIO 97 `KEY_HOMEPAGE`（TLMM）、`pm8150_rtc` 使用 `pm8150_sdam_2` RTC offset（`rtc-offset@bc`，4 字节）。
- **传感器**：`sm8150-xiaomi-cepheus.dts`（6.18.y 与 7.1.y）中没有任何 `lsm6ds*` / `ak0991*` / `tcs3701` / IIO 节点；`remoteproc_slpi` disabled。即主线 cepheus 移植同样未解决 AP 侧传感器访问。

## 4. 版本前移（churn）观察——给本项目的“向上兼容”输入

qaz6750 把同一套补丁从 6.15 一路带到 7.1，遇到的改动类型都是**局部 API/绑定适配**，而非重写：

| 类型 | 例子（提交/分支） |
|---|---|
| GPIO API | `input: fts_521: Adapt to the of_get_named_gpio API`（`a8100d7639e2`）；曾用 `HACK: gpiolib: Add of_get_named_gpio_flags` 后回退（6.15 分支） |
| DRM panel API | `drm/panel: samsung-ea8076: Add missing initialization commands and update API`（`34c3c7f61a68`，6.15.y `393794c4e0df`） |
| ASoC/codec API 与行为 | `ASoC: cs35l41: Replace PUP/PDN interrupt poll with fixed delay`（`16002f93d5d2`）；`ASoC: qcom: sm8150: configure Cepheus CS35L41`（`20d285224d18`）；`Revert ADSP QRTR GLink channel`（`01676369f25d`） |
| DRM/GPU 行为 | `drm/msm/adreno: disable private VMs on A640`（`d5c567bfae79`） |
| DT binding 演进 | `sm8150: Use standalone ICE node for UFS`（`81ef5b187bdc`，6.18 的 UFS binding 形态变化）；`sm8150: restore refgen provider on 6.18`（`f6bc8f42d6e5`） |
| 配置收敛 | `arm64: configs: trim unused Cepheus drivers`（`7aa9dd8c2963`）、`Update`（`a4fad788de9c`）、若干驱动改 `=m` |
| DTS 规范化 | `fix memory node name`、`fix speaker DAI`、`drop unused touch property`、`fix usb_1_dwc3_hs remote-endpoint`、`Standardize the naming of power sources`、`Update to Linux 7.1` |

## 5. 风险与不足（不能照搬处）

1. **`fts_521/` 是下游 ST 驱动原样移植（约 3.8 万行）**，带大量私有库/全局状态，与规则 9/12/15/17 冲突；`kernel_linux_6.6` README 还记录了触摸在启动阶段需持续点屏才可用的缺陷。仅可作为 FTS521 硬件命令/固件格式/PM 时序的旁证。
2. **多个新驱动没有 yaml binding**（panel、P9220、haptics、sm8150 machine、tfa9872、qcom_fg、fts_521），无法通过 dtbs_check；如果本项目采用相同 compatible，需自行编写 binding（或使用已有通用 binding，如 NFC 的 `nxp,nxp-nci-i2c`）。
3. **构建形态不同**：主线内核 + 单体 `cepheus_defconfig`（`SND_SOC_SM8150=m`，其余多为 `=y`），无 GKI/KMI、无 vendor_boot 模块划分；不能替代本项目的 GKI fragment + vendor 模块设计。
4. `qcom_fg`、`qcom_smbx` 的 smb5 支持、`idtp9220`、`qcom-spmi-haptics`、`sm8150.c` 等均为主树外补丁（非 upstream），其 API 稳定性由 qaz 自己维护；我们的实现若以其为参考，也要按 6.18 框架自行重写并做质量自检。
5. `cepheus_defconfig` 中 `CONFIG_SND_SOC_CS35L41=y`、`CONFIG_SND_SOC_TFA9872=y` 等并不区分变体；tfa9872 可能用于 raphael/其它变体（4.14 cepheus 出现的是 TAS2557@0x4c，需硬件核对）。
