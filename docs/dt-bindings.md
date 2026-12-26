# 设备树节点与 binding 依据

- 阶段：阶段 2（最小可启动 GKI + first-stage init）
- 日期：2026-12-20
- 约束：`ack-6.18/` 内每个新增/修改的 DT 节点都必须有 binding 依据（项目规则）；本文件记录节点 → binding 文件映射与修改说明，供 `dtbs_check` 与后续阶段审计。

## 1. 修改的 binding

| binding 文件 | 修改 | 依据 |
|---|---|---|
| `Documentation/devicetree/bindings/crypto/qcom,inline-crypto-engine.yaml` | 兼容项列表新增 `qcom,sm8150-inline-crypto-engine` | 阶段 1 硬件事实（`docs/hardware-facts.md` §6）；qaz6750 `linux-downstream` 6.18.y 提交 `f049d1e694c6` 同做法；`drivers/soc/qcom/ice.c` 的 OF 表匹配 `qcom,inline-crypto-engine` |
| `Documentation/devicetree/bindings/ufs/qcom,ufs.yaml` | sm8150/sdm845/sm6350 分支允许 8–9 个 clocks、1–2 个 reg；仅无 `qcom,ice` 的 legacy 节点强制 9 clocks + 2 reg + `reg-names` | `drivers/ufs/host/ufs-qcom.c` 使用 `devm_of_qcom_ice_get()`；`ice.c` 支持 standalone phandle（`qcom,ice`）与 legacy `ice` reg 两种形态；本地 `qcom,ufs.yaml` 原先强制 legacy 形态，与项目阶段 2 简报的 standalone ICE 要求冲突，故最小化放宽 sm8150 分支，legacy 约束保留 |
| `Documentation/devicetree/bindings/arm/qcom.yaml` | sm8150 兼容项枚举新增 `xiaomi,cepheus` | cepheus 板级 DTS `compatible = "xiaomi,cepheus", "qcom,sm8150"`；facts 来自 4.14 overlay 与 qaz6750 主线 cepheus DTS |
| `Documentation/devicetree/bindings/input/touchscreen/st,fts.yaml`（新增，自写） | 新 binding：`compatible = "st,fts"`；`reg`、`interrupts`、`reset-gpios`、`vdd-supply`、`avdd-supply`、`touchscreen-max-contact-count`（uint32，1..10，默认 10）、`wakeup-source`；引用 `touchscreen.yaml`（`touchscreen-size-x/y`）；`unevaluatedProperties: false` | 阶段 3 触控模块（`docs/modules/touch.md`）；4.14 overlay / qaz cepheus DTS 的 `st,fts@49` 节点事实；`touchscreen-max-contact-count` 在 6.18 `touchscreen.yaml` 无标准定义，故在自写 binding 中定义 |

## 2. 新增/修改的 DT 节点（`sm8150.dtsi`）

| 节点 | 关键属性 | binding |
|---|---|---|
| `ice: crypto@1d90000`（新增） | `compatible = "qcom,sm8150-inline-crypto-engine", "qcom,inline-crypto-engine"`; `reg = <0 0x01d90000 0 0x8000>`; `clocks = <&gcc GCC_UFS_PHY_ICE_CORE_CLK>` | `crypto/qcom,inline-crypto-engine.yaml` |
| `ufs_mem_hc: ufshc@1d84000`（修改） | `reg = <0 0x01d84000 0 0x2500>`；移除 `reg-names`、`ice_core_clk` 时钟；新增 `qcom,ice = <&ice>` | `ufs/qcom,ufs.yaml` + `ufs/qcom,ufs-common.yaml` |

## 3. 新增板级节点（`arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`）

| 节点/覆盖 | 关键属性 | binding |
|---|---|---|
| `/` 根节点 | `model = "Xiaomi Mi 9"`; `compatible = "xiaomi,cepheus", "qcom,sm8150"`; `chassis-type = "handset"`; `qcom,msm-id = <339 0x20000>`; `qcom,board-id = <37 0>`; `qcom,pmic-name = "PM8150"` | `arm/qcom.yaml`（`xiaomi,cepheus`）；vendor bootloader 匹配属性见 `docs/hardware-facts.md` §6 |
| `aliases` / `chosen` | `serial0 = &uart2`; `stdout-path = "serial0:115200n8"` | 通用 `chosen`/aliases 约定（同 `sm8150-mtp.dts`） |
| `memory@80000000` | 覆盖 dtsi 占位 `reg`：`<0 0x80000000 0 0x3cc00000>`, `<1 0x40000000 0 0xc0000000>`, `<0 0xc0000000 0 0x80000000>`；`device_type = "memory"` | 通用 `/memory` 约定（`docs/hardware-facts.md` §6，用户已确认） |
| `reserved-memory` 删除 + 重加 | 删除 dtsi 默认 `tz_mem`/`rmtfs_mem`/`adsp_mem`/`mpss_mem`/`venus_mem`/`slpi_mem`/`ipa_fw_mem`/`ipa_gsi_mem`/`gpu_mem`/`spss_mem`/`cdsp_mem`；重加 Cepheus 地址/大小 | `reserved-memory/*` |
| `ramoops@a1600000` | `compatible = "ramoops"`; `reg = <0 0xa1600000 0 0x800000>`; `console-size = <0x400000>`; `pmsg-size = <0x200000>`; `no-map` | `reserved-memory/ramoops.yaml` |
| `rmtfs_mem@fe101000` | `compatible = "qcom,rmtfs-mem"`; `reg = <0 0xfe101000 0 0x300000>`; `qcom,client-id = <1>`; `qcom,vmid = <15>` | `reserved-memory/qcom,rmtfs-mem.yaml` |
| `vph_pwr` / `vreg_s4a_1p8` | `compatible = "regulator-fixed"` | `regulator/fixed-regulator.yaml` |
| `&apps_rsc` → `regulators-0`（PM8150 a） | `compatible = "qcom,pm8150-rpmh-regulators"`；子节点 `smps6`、`ldo5`、`ldo9`、`ldo10`（`regulator-min/max-microvolt`、`regulator-initial-mode`） | `regulator/qcom,rpmh-regulator.yaml` |
| `&apps_rsc` → `regulators-1`（PM8150L c） | `compatible = "qcom,pm8150l-rpmh-regulators"`；子节点 `bob`、`smps8`、`ldo3` | `regulator/qcom,rpmh-regulator.yaml` |
| `&tlmm` | `gpio-reserved-ranges = <0 4>, <126 4>`（NFC SPI / 指纹 SPI） | `pinctrl/qcom,sm8150-pinctrl.yaml`（继承 `qcom,sm8150-pinctrl` 通用 pinctrl binding） |
| `&qupv3_id_1` | `status = "okay"` | `soc/qcom,geni-se.yaml`（已由 `sm8150.dtsi` 节点引用） |
| `&uart2` | `status = "okay"` | `serial/qcom,geni-se.yaml`（`qcom,geni-debug-uart`） |
| `&ufs_mem_hc` | `status = "okay"`; `vcc-supply = <&vreg_l10a_2p5>`; `vccq-supply = <&vreg_l9a_1p2>`; `vccq2-supply = <&vreg_s4a_1p8>`; `*-max-microamp` | `ufs/qcom,ufs.yaml` |
| `&ufs_mem_phy` | `status = "okay"`; `vdda-phy-supply = <&vreg_l5a_0p875>`; `vdda-pll-supply = <&vreg_l3c_1p2>` | `phy/qcom,sc8280xp-qmp-ufs-phy.yaml`（含 `qcom,sm8150-qmp-ufs-phy`） |
| `vreg_touch_vddio: regulator-touch-vddio`（阶段 3） | `compatible = "regulator-fixed"`；1.8 V；`startup-delay-us = <4000>`；`enable-active-high`；`regulator-boot-on`；`gpios = <&tlmm 84 GPIO_ACTIVE_HIGH>` | `regulator/fixed-regulator.yaml`；硬件事实 `docs/hardware-facts.md` §2.1/§6（TLMM 84 使能，startup-delay 4000 µs） |
| `&apps_rsc` → `regulators-1` 追加 `vreg_l1c_1p8: ldo1`（阶段 3） | `vdd-l1-l8-supply = <&vreg_s4a_1p8>`；`ldo1`：1.8 V、`RPMH_REGULATOR_MODE_HPM` | `regulator/qcom,rpmh-regulator.yaml`；对照 `sm8150-mtp.dts` 同节点 |
| `&tlmm` 触摸 pinctrl（阶段 3） | `touchscreen_active`（gpio122/gpio12，gpio，drive 8，pull-up）；`touchscreen_int_sleep`（gpio122，gpio，drive 2，pull-down，input-enable）；`touchscreen_reset_sleep`（gpio12，gpio，drive 2，bias-disable，output-low） | `pinctrl/qcom,sm8150-pinctrl.yaml`；qaz cepheus DTS `ts_active`/`ts_int_suspend`/`ts_reset_suspend` 事实 |
| `&qupv3_id_2`（阶段 3） | `status = "okay"` | `soc/qcom,geni-se.yaml`（`sm8150.dtsi` 已有节点） |
| `&i2c17`（阶段 3） | `clock-frequency = <400000>`；`status = "okay"`；`i2c17: i2c@c80000`（`qupv3_id_2` 下，QUPv3 SE17） | `i2c/qcom,geni-i2c.yaml`（`qcom,geni-i2c`，`sm8150.dtsi` 已有节点）；总线号/地址来自 4.14 overlay 与 `sm8150.dtsi` |
| `&i2c17` → `touchscreen@49`（阶段 3） | `compatible = "st,fts"`；`reg = <0x49>`；`interrupt-parent = <&tlmm>`；`interrupts = <122 IRQ_TYPE_LEVEL_LOW>`；`reset-gpios = <&tlmm 12 GPIO_ACTIVE_LOW>`；`vdd-supply = <&vreg_touch_vddio>`；`avdd-supply = <&vreg_l1c_1p8>`；`pinctrl-names = "default", "sleep"`（`touchscreen_active` / `touchscreen_int_sleep` + `touchscreen_reset_sleep`）；`touchscreen-size-x = <1080>`；`touchscreen-size-y = <2340>`；`touchscreen-max-contact-count = <10>`；`wakeup-source` | `input/touchscreen/st,fts.yaml`（新）；`docs/modules/touch.md` §1/§3；`docs/hardware-facts.md` §2.1/§6 |

继承自 `sm8150.dtsi` 并由本阶段配置启用、未改写的节点（binding 均为树内现有文件）：`cpus`（`arm/arm,psci-1.0` / CPU）、`intc`（`interrupt-controller/qcom,pdc` + `arm,gic-v3`）、`timer`（`arm,armv8-timer`）、`apps_rsc`（`soc/qcom,rpmh-rsc.yaml`）、`rpmhcc`（`clock/qcom,rpmhcc.yaml`）、`rpmhpd`（`power/qcom,rpmpd.yaml`）、`gcc`（`clock/qcom,gcc-sm8150.yaml`）、`apps_smmu`（`iommu/arm,smmu.yaml`）、`ufs_mem_hc`/`ufs_mem_phy`、`scm`（`firmware/qcom,scm.yaml`）、`smem`（`reserved-memory/qcom,smem.yaml`）。

## 4. 待后续阶段补齐 binding 的节点（本阶段未加入 DTS）

触控、按键、LED、NFC、WiFi、Bluetooth 节点已在阶段 3/阶段 4 批次 1 加入（见 §3、§6、§7）。充电/电池、传感器、音频、Modem、相机、GPU、haptics、无线充等节点尚未加入；对应阶段先补 binding 文档并通过 dtbs_check 后再加入，不引用未验证的兼容项。

## 5. 阶段 3 补充：USB 2.0 调试通道（`sm8150-xiaomi-cepheus.dts`）

| 节点/覆盖 | 关键属性 | binding |
|---|---|---|
| `&apps_rsc regulators-0` 追加 | `vdd-s5-supply = <&vph_pwr>`；`vdd-l7-l12-l14-l15-supply = <&vreg_s5a_2p0>`；`smps5`（1.904–2.0 V）；`ldo2`（3.072 V、HPM）；`ldo12`（1.8 V、HPM） | `regulator/qcom,rpmh-regulator.yaml`；qaz cepheus 6.18 DTS 与 `sm8150-hdk.dts` 的 PM8150 L2/L12/S5 事实 |
| `&usb_1_hsphy` | `status = "okay"`；`vdda-pll-supply = <&vreg_l5a_0p875>`；`vdda33-supply = <&vreg_l2a_3p1>`；`vdda18-supply = <&vreg_l12a_1p8>` | `phy/qcom,usb-snps-femto-v2.yaml`（`qcom,sm8150-usb-hs-phy` + `qcom,usb-snps-hs-7nm-phy`） |
| `&usb_1` | `qcom,select-utmi-as-pipe-clk`；`status = "okay"` | `usb/qcom,dwc3.yaml`（`qcom,sm8150-dwc3`） |
| `&usb_1_dwc3` | `dr_mode = "otg"`；`usb-role-switch`；`maximum-speed = "high-speed"`；`phys = <&usb_1_hsphy>`；`phy-names = "usb2-phy"` | `usb/snps,dwc3.yaml` + `usb/qcom,dwc3.yaml` |
| `&usb_1_dwc3_hs` ↔ `pm8150b_hs_in` | 端点互连（`remote-endpoint`） | `usb/usb-c-connector.yaml`（`port@0`） |
| `&pm8150b_vbus` | `status = "okay"`；`regulator-min-microamp = <500000>`；`regulator-max-microamp = <3000000>` | `regulator/qcom,usb-vbus-regulator.yaml`（`qcom,pm8150b-vbus-reg`） |
| `&pm8150b_typec` + `connector` | `status = "okay"`；`vdd-pdphy-supply = <&vreg_l2a_3p1>`；`connector`：`usb-c-connector`、dual power/data、`PDO_FIXED`/`PDO_VAR`、port@0 `pm8150b_hs_in` | `usb/qcom,pmic-typec.yaml` + `connector/usb-connector.yaml`（`usb-c-connector`） |

## 6. 阶段 3 补充：显示与屏幕内核日志（`sm8150.dtsi` / `sm8150-xiaomi-cepheus.dts`）

| 节点/覆盖 | 关键属性 | binding |
|---|---|---|
| `sm8150.dtsi` 新增 `refgen` | `compatible = "qcom,sm8150-refgen-regulator", "qcom,sdm845-refgen-regulator"`；`reg = <0x0 0x088e7000 0x0 0x60>` | `regulator/qcom,sdm845-refgen-regulator.yaml`（已有 `qcom,sm8150-refgen-regulator` enum） |
| `&mdss_dsi0` / `&mdss_dsi1`（dtsi） | `refgen-supply = <&refgen>` | `display/msm/dsi-controller-main.yaml`（`refgen-supply`） |
| 根节点 `vreg_disp_vci` | `regulator-fixed`；`enable-active-high`；`regulator-boot-on`；`gpios = <&tlmm 21 GPIO_ACTIVE_HIGH>` | `regulator/fixed-regulator.yaml` |
| `&apps_rsc regulators-0` 追加 | `vdd-l13-l16-l17-supply = <&vreg_bob>`；`ldo13`（2.704V、HPM，panel VCI）；`ldo14`（1.8–1.88V、HPM，panel VDDIO） | `regulator/qcom,rpmh-regulator.yaml`；qaz cepheus 6.18 DTS / `sm8150-hdk.dts` |
| `&tlmm` 新增 pinctrl | `sde_dsi_active`/`sde_dsi_suspend`（gpio5/6/7，gpio）；`sde_te_active`/`sde_te_suspend`（gpio8，`mdp_vsync`） | `pinctrl/qcom,sm8150-pinctrl.yaml`（states 通用） |
| `&mdss` | `status = "okay"` | `display/msm/qcom,sm8150-mdss.yaml`（`qcom,sm8150-mdss`） |
| `&mdss_dsi0` | `status = "okay"`；`vdda-supply = <&vreg_l3c_1p2>`；`panel@0` | `display/msm/dsi-controller-main.yaml`（`qcom,sm8150-dsi-ctrl` + `qcom,mdss-dsi-ctrl`） |
| `&mdss_dsi0` `panel@0` | `compatible = "samsung,ea8076-f1mp"`；`vddio-supply = <&vreg_l14a_1p8>`；`vcie-supply = <&vreg_disp_vci>`；`vci-supply = <&vreg_l13a_2p7>`；`reset-gpios = <&tlmm 6 GPIO_ACTIVE_LOW>`；`pinctrl-names = "panel_active", "panel_suspend"`；`pinctrl-0 = <&sde_dsi_active &sde_te_active>`；`pinctrl-1 = <&sde_dsi_suspend &sde_te_suspend>` | `display/panel/samsung,ea8076-f1mp.yaml`（自写） |
| `&mdss_dsi0_out` | `data-lanes = <0 1 2 3>`；`remote-endpoint = <&panel_in>` | `display/msm/dsi-controller-main.yaml`（graph endpoint） |
| `&mdss_dsi0_phy` | `status = "okay"`；`vdds-supply = <&vreg_l5a_0p875>` | `display/msm/dsi-phy-7nm.yaml`（`qcom,dsi-phy-7nm-8150`） |

## 7. 阶段 4 批次 1 补充：按键 / LED / NFC / WiFi / Bluetooth

| 节点/覆盖 | 关键属性 | binding |
|---|---|---|
| 根 `gpio-keys` + `key-vol-up` / `key-ai` | PM8150 GPIO6 音量上（active-low）、TLMM97 AI 键（`KEY_HOMEPAGE`）；`wakeup-source`；`debounce-interval` 15/39 | `input/gpio-keys.yaml` |
| `&pon_pwrkey` / `&pon_resin` | `status = "okay"`；resin `linux,code = <KEY_VOLUMEDOWN>` | `input/qcom,pm8941-pwrkey.yaml` |
| `&pm8150_gpios` `vol_up_pin_a` | gpio6，`normal`，`power-source = <1>`，`input-enable`，`bias-pull-up` | `pinctrl/qcom,pmic-gpio.yaml` |
| `&pm8150l_flash` | `led-0` 白色 `led-sources = <1>`、`led-1` 黄色 `<2>`；200 mA torch / 1000 mA flash / 1.28 s | `leds/qcom,spmi-flash-led.yaml` |
| `&pm8150l_lpg` | `led@2` / `led@3` 红色 `LED_FUNCTION_STATUS`，`function-enumerator` 0/1 | `leds/leds-qcom-lpg.yaml` |
| `&i2c9` → `nfc@28` | `nxp,nxp-nci-i2c`，0x28；IRQ TLMM47 上升沿；`enable-gpios = <&tlmm 103>`；`firmware-gpios = <&tlmm 48>`；pinctrl 103/48/113 | `net/nfc/nxp,nci.yaml` |
| `&uart13` → `bluetooth` | `qcom,wcn3998-bt`；`vddio/vddxo/vddrf/vddch0 = l1a/l7a/l2c/l11c`；`max-speed = <3200000>`；`qup_uart13_default/sleep`（gpio43–46，`qup13`） | `serial/qcom,serial-geni-qcom.yaml` + `net/bluetooth/qcom,wcn3990-bt.yaml` |
| `&wifi` | `status = "okay"`；`vdd-0.8-cx-mx = l1a`、`vdd-1.8-xo = l7a`、`vdd-1.3-rfa = l2c`、`vdd-3.3-ch0 = l11c`；`qcom,calibration-variant = "xiaomi_cepheus"` | `net/wireless/qcom,ath10k.yaml`（`qcom,wcn3990-wifi`） |
| `&apps_rsc` 新增 regulator | `regulators-0`：`vdd-l1-l8-l11-supply`、`vreg_l1a_0p75`（0.752 V）、`vreg_l7a_1p8`（1.8 V）；`regulators-1`：`vdd-l7-l11-supply`、`vreg_l2c_1p3`（1.304 V）、`vreg_l11c_3p3`（3.0–3.312 V） | `regulator/qcom,rpmh-regulator.yaml` |
| `&tlmm` 新增 pinctrl | `ai_key_pin_a`（gpio97）、`nfc_default/sleep`（gpio48/103/113）、`qup_uart13_default/sleep`（gpio43–46） | `pinctrl/qcom,sm8150-pinctrl.yaml`（states 通用） |
