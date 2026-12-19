# Xiaomi Mi 9 (cepheus) / SM8150 硬件事实表

- 阶段：阶段 1（只读侦察）
- 日期：2026-12-20
- 内核基线：ACK `android17-6.18`，`Makefile` 版本 6.18.39（本工作区 `ack-6.18/`）
- 扫描范围：`ack-6.18/`（DTS、驱动、binding、KMI 符号表、`gki_defconfig`）、4.14 downstream 源码（LineageOS `android_kernel_xiaomi_sm8150`）、Windows 驱动仓库（`qaz6750/XiaoMi9-Drivers`）、mainline 6.18 移植资料。
- 说明：本文件只记录事实与判断，不包含任何驱动实现；所有数值/引脚均标注来源，供后续 DT 草案与模块重写引用。

## 1. 总表

| 模块 | Windows 状态 | mainline 6.18 SoC 支持 | 4.14 板级事实可提取 | 计划 DT binding 类型 | 预估重写工作量 | 风险备注 |
|---|---|---|---|---|---|---|
| 触控 | ✅ 可用；仅最高 2 点触摸；关屏断电后触摸失效需重启重驱（[W1]、项目简报） | I2C Geni + TLMM 已支持；无 `st,fts` 驱动，只有 `st,stmfts`（`st,stmfts`，协议/固件模型不同） | `st,fts` FTS521 @ `qupv3_se17_i2c` 0x49；IRQ TLMM 122（0x2008，low+oneshot）；reset TLMM 12；vdd 固定 regulator（TLMM 84），avdd `pm8150l_l1`；固件 `st_fts_f1.ftb`；x/y max 1080/2340 | I2C client（`st,i2c` 或新绑定 `st,fts`），接 `&i2c17`；threaded IRQ；两个 regulator | 中 | Windows 协议/PM 不完整不可照搬；必须支持 ≥10 点（或 4.14 实际最大值）与完整 suspend/resume |
| 充电/电池 | ✅ 慢充可用（Type-C Charge: slow charging only）；无线充电 ✅（无驱动支持，仅慢充）；Battery ✅ | PM8150B Type-C（`qcom,pm8150b-typec`）6.8 支持；RPMh regulator、SPMI/ADC 支持；**无** `pm8150b-charger` / `pm8150b-fg` / SMB1390 / P9220 驱动（`qcom_battmgr` 走 ADSP PMIC GLINK，`qcom_smbx` 只覆盖 pmi8998/pm660） | PM8150B charger+FG（电池曲线 3300 mAh：ATL/Coslight）；`usb-icl` 2.8 A、`fcc` 4.8 A、`fv` 4.4 V；SMB1390 电荷泵（i2c se4 + SPMI slave）；IDT P9220 无线充 @ se4 0x3b，IRQ 90、enable 104、WPC det `pm8150b_gpios 7`；`ext_5v_boost` `pm8150b_gpios 12` | 新 vendor binding：PM8150B charger/fg（SPMI 子节点 + IIO ADC 消费者 + power_supply）、SMB1390 I2C、IDT P9220 I2C；电池曲线放 DT 或模块表 | 高（无线充/快充更高） | 主线无现成驱动；JEITA/热管理/截止电压等 PM 路径复杂；可先做慢充 + 电量计，快充/无线充分阶段 |
| 传感器 | ✅（加速度、指南针、陀螺仪、倾角、光线、磁力计、方向） | 6.18 有 `st_lsm6dsx`（含 `st,lsm6ds3tr-c`）、`ak8975`（含 `asahi-kasei,ak09918`）；**无 TCS3701 驱动/binding**；SLPI remoteproc 有 `qcom,sm8150-slpi-pas`，但无 Linux SSC/传感器框架 | 芯片（Device Info HW）：ACCEL/GYRO `lsm6ds3c`（LSM6DS3TR-C）、ALSPS `tcs3701`、MAG `ak0991x`（AK09918）；4.14 DTS **无 AP 侧传感器节点**，由 SLPI/SSC（`qcom,msm-ssc-sensors`，`slpi` 固件）管理 | 若走 AP 直连：IIO（`st,lsm6ds3tr-c`、`asahi-kasei,ak09918`）+ TCS3701 新 binding；若走 SLPI：需 SSC/FastRPC 方案（无主线框架） | 高 | 关键未决：I2C 总线/IRQ 归属（SLPI 还是 AP）未确认；TCS3701 无主线驱动；4.14 板级数值需从 vendor 驱动/SSC 配置补 |
| 面板/显示 | ✅ GPU 支持；EA8076-F1mp-cmd 主支持，F1p2-cmd 可用，其余未测试；亮度控制 ✅ | 显示引擎完整：`qcom,sm8150-mdss`、`qcom,sm8150-dpu`、`qcom,sm8150-dsi-ctrl`、`qcom,dsi-phy-7nm-8150`、`qcom,sm8150-dispcc`、GPU `qcom,adreno-640.1`；**无 EA8076 panel 驱动/binding** | 面板 `dsi_samsung_fhd_ea8076_f1mp_cmd` / `f1p2_cmd` / `f1p2_2_cmd` / `f1_cmd` / `ea8076_cmd`，1080×2340 AMOLED cmd；TE TLMM 8、reset TLMM 6；vci 固定 regulator（TLMM 21）、vdd_boost `pm8150b_gpios 5`；DCS 背光 2..2047；4 lane | DSI panel 节点（新绑定 `samsung,ea8076`），接 `&mdss_dsi0` 输出端点；reset/te gpios、vci/vddio/boost supplies、backlight | 中 | 需从 4.14 panel dtsi/vendor 驱动提取初始化序列与时序并自写 panel 驱动；DSC/CPHY 不需要（EA8076 cmd 4-lane） |
| 音频 | ✅ 扬声器、听筒、上下麦克风 | `wcd934x` codec、`cs35l41` codec 在树；**无 SM8150 LPASS/ASoC machine 驱动**（`sound/soc/qcom` 仅有 sdm845/sm8250 等）；QDSP6/AudioReach 组件存在但未接 SM8150；mainline-status Audio 未标支持版本（WIP） | `snd_934x`（WCD934x codec）+ `quat_i2s`；CS35L41 @ se4 0x40（reset TLMM 89、IRQ TLMM 10、boost 参数）；另见 TAS2557 @0x4c（可能为其它变体）；USB-C 模拟开关 GPIO 35/58、SBU UART 25、ADC2 142 | ASoC sndcard 节点 + codec/amp 子节点（WCD934x SLIMbus/I2S、CS35L41 I2C）+ LPASS/Q6DSP/AudioReach 链路；需新 machine binding | 极高 | 依赖 ADSP 固件/AudioReach 拓扑；SM8150 LPASS 主线未完成，投入最大的模块之一 |
| NFC | ❌ 不可用 | 无 `qcom,nq-nci` 驱动/binding（仅有 `nxp,nxp-nci-i2c` 等通用 NCI）；I2C Geni 支持 | `qcom,nq-nci` @ `qupv3_se9_i2c` 0x28；IRQ TLMM 47；FIRM TLMM 48；CLKREQ TLMM 113；EN 存在冲突：cepheus overlay 写 TLMM 103，而 `xiaomi/base/sm8150-pinctrl.dtsi` 把 `nfc_enable_active` 设为 GPIO 41+48、sdx50 common 写 VEN 41（与简报“41/42/48 使能”一致，需裁决）；ESE 42 被注释 | I2C client 新 binding（NXP NQ-NCI），接 `&i2c9`；IRQ + enable/firmware/clkreq gpios + pinctrl | 中 | Windows 无可用 NFC 驱动，寄存器资料少；需核对 NXP 具体型号（PN553/SN100 系列）与 ESE 是否需要；I2C 驱动需自写 |
| WiFi/BT | ✅ WiFi、Bluetooth | WiFi：`ath10k` SNOC 支持 `qcom,wcn3990-wifi`（CONFIG_ATH10K_SNOC）；BT：`hci_qca` 支持 `qcom,wcn3990-bt`；`sm8150.dtsi` 有 `wifi@18800000`（disabled）；`gki_defconfig` 中 `WLAN_VENDOR_ATH` 未开、`BT_HCIUART_QCA=y`（BT=m） | BT `qca,wcn3990`：core `pm8150_l7`、pa `pm8150l_l2`、ldo `pm8150l_l11`；UART `qupv3_se12_2uart`/`qupv3_se13_4uart` 使能；WiFi 复用 `wlan_mem` reserved-memory（`sm8150.dtsi` 已有节点，board 侧需 enable + supplies + 固件） | 复用上游 binding：`qcom,wcn3990-wifi`（`qcom,ath10k.yaml`）+ `qcom,wcn3990-bt`（`qualcomm-bluetooth.yaml`）；soc 节点已有，仅需板级 enable/supply | 低–中 | 主要风险是固件/board-2.bin 与 Android vendor 分区路径；驱动本身主线已有 |
| Modem | ✅ Cellular Data | `qcom,sm8150-mpss-pas` remoteproc 已支持（`qcom_q6v5_pas`）；MHI/QRTR/GLINK/SMP2P 在树；**IPA v4.1 无支持**（`ipa_main.c` 无 sm8150 兼容项，`ipa_data` 无 v4.1，`sm8150.dtsi` 无 IPA 节点） | `qcom,sm8150-mpss-pas` + `mpss_mem`（0x8e000000 0x9600000）；modem 固件在 vendor 分区；4.14 用 MHI/IPA/rmnet；IPA 数据路径为 SM8150 IPA v4.1 | remoteproc（已有绑定）+ 后续需新增 IPA v4.1 DT 节点/binding + rmnet/QMI 用户态 | 极高 | 缺少 IPA v4.1 主线支持是硬阻塞；Android RIL/QMI 栈依赖多；Windows 可用仅说明硬件与固件存在 |
| UFS | ✅ UFS | `ufs-qcom` 支持 `qcom,sm8150-ufshc`、`qcom,sm8150-qmp-ufs-phy`；ICE 在树支持 legacy `reg-names="std","ice"` 与 standalone `qcom,ice` phandle（`devm_of_qcom_ice_get`） | `ufshc_mem`/`ufsphy_mem`：vcc `pm8150_l10`、vccq2 `pm8150_s4`、vddp-ref-clk `pm8150_l9`、vdda-phy `pm8150_l5`、vdda-pll `pm8150l_l3`；lanes-per-direction=2；`qcom,ufs-phy-qmp-v4` | UFS 节点（`sm8150.dtsi` 已有，需 enable + supplies）；ICE 方案待定（见 §3.1） | 低 | 启动关键路径；ICE binding 与简报要求存在冲突（6.18 本地 binding 不支持 sm8150 standalone 兼容项）；需确认后实现 |

## 2. 分模块事实明细

### 2.1 触控（ST FTS / FTS521）
- 4.14 节点：`&qupv3_se17_i2c` 下 `fts@49`，`compatible = "st,fts"`，`reg = <0x49>`；主 `xiaomi_touch` 节点 `compatible = "xiaomi-touch"`。
- IRQ：`interrupts = <122 0x2008>`（TLMM 122，`IRQF_ONESHOT | IRQF_TRIGGER_LOW`）；reset `tlmm 12`；`fts,irq-flags = <0x2008>`。
- 供电：`vdd-supply = <&touch_vddio_vreg>`（fixed regulator，TLMM 84，startup-delay 4000us）；`avdd-supply = <&pm8150l_l1>`；`fts,irq-gpio-name="fts_irq"`、`fts,reset-gpio-name="fts_rst"`。
- 固件/参数：`fts,default-fw-name = "st_fts_f1.ftb"`，`fts,cfg_0` 中 `tp-vendor=<0x48>`、`limit-name="stm_fts_production_limits.csv"`；坐标上限 `fts,x-max=<1080>`、`fts,y-max=<2340>`；`fts,reset-gpio-enable`。
- 触控总线为 QUPv3 SE17：对应 6.18 `sm8150.dtsi` 的 `i2c17: i2c@c80000`（`qupv3_id_2` 下；SE17 物理基址 0xc80000）。
- mainline 6.18：`drivers/input/touchscreen/stmfts.c` 仅匹配 `st,stmfts`，仅支持标准 ST FTS 事件协议；不能直接匹配 `st,fts` FTS521 固件加载/坐标配置。
- 4.14 固件/配置文件名与 Windows 驱动仅作为寄存器初始化/时序参考；协议与 PM 必须按 6.18 input 框架重写（项目简报与 [W1] Future Development）。

### 2.2 充电/电池/无线充电
- 电池：PM8150B FG（`pm8150b_fg`）；`qcom,battery-data` 含 `f1-atl-3300mah`、`f1-coslight-3300mah`、`fg-gen4-batterydata-alium-3600mah`；截止电压 3400 mV、空电 3100 mV、截止电流 200 mA、JEITA 启用。
- 充电：`pm8150b_charger` 配置 `qcom,sec-charger-config = <1>`、`usb-icl-ua=2800000`、`fcc-max-ua=4800000`、`fv-max-uv=4400000`、`dc-icl-ua=1000000`、多组 thermal mitigation 表、`qcom,support-wireless`、`dpdm-supply=<&usb2_phy0>`；ADC 通道 `ADC_MID_CHG_DIV6`、`ADC_USB_IN_V_16`、`ADC_USB_IN_I`、`ADC_SBUX`、`ADC_VPH_PWR`、`ADC_CHG_TEMP`。
- 电荷泵：`smb1390`（`&qupv3_se4_i2c` 引入 `common/smb1390.dtsi`，另有 `smb1390_slave` SPMI 中断 `0x2 0xC5`）；`smb1390_charger` 使用 `ADC_AMUX_THM2` 读 `cp_die_temp`。
- 无线充：IDT P9220 `idt,p9220@3b` @ `qupv3_se4_i2c`，`idt,irq=<&tlmm 90>`、`idt,enable=<&tlmm 104>`、`idt,wpc-det=<&pm8150b_gpios 7 GPIO_ACTIVE_HIGH>`；pinctrl `power_good_default`、`idt_int_*`、`idt_enable_*`。
- USB/OTG：`ext_5v_boost`（`pm8150b_gpios 12`，cepheus overlay 中 `status="ok"`）、`pm8150b_pdphy` `vbus-supply=<&ext_5v_boost>`；`usb2_phy0` 参数覆盖序列 `<0x84 0x70 0x2c 0x74>`；excon `extcon_usb1`（`pm8150_gpios 10/9`、`tlmm 101`）。
- 6.18 现状：`drivers/usb/typec/tcpm/qcom` 支持 `qcom,pm8150b-typec`；电源/电池仅 `qcom_battmgr`（pmic_glink/ADSP）与 `qcom_smbx`（pmi8998/pm660），无 PM8150B AP 侧 charger/FG、SMB1390、P9220 驱动。PMIC ADC（`qcom-spmi-adc5`）与 RPMh regulator 已支持。

### 2.3 传感器
- 芯片（Device Info HW 实测页面）：ACCELEROMETER `lsm6ds3c`（LSM6DS3TR-C，ST 6 轴 IMU）、GYROSCOPE 同芯片、ALSPS `tcs3701`（ams 光感/接近）、MAGNETOMETER `ak0991x`（AK09918）。
- 4.14 软件模型：`sm8150.dtsi` 有 `ssc_sensors: qcom,msm-ssc-sensors`、`qcom,firmware-name = "slpi"`；在已检查的 overlay（`cepheus-sm8150.dtsi`、`xiaomi-sm8150-common.dtsi`、`xiaomi-sdx50-sm8150-common.dtsi`、`cepheus-sm8150-camera-sensor-mtp.dtsi`、`xiaomi/base/sm8150.dtsi`、4.14 `sm8150.dtsi`）未发现 AP 侧 `lsm6ds`/`tcs3701`/`ak0991x` 节点，传感器由 SLPI/SSC 子系统管理。
- 标准 I2C 地址（通用芯片规格，仅作后续验证起点）：LSM6DS3TR-C 0x6A/0x6B，AK09918 0x0C，TCS3701 0x39（需板级确认）。
- 6.18 驱动：`st,lsm6ds3tr-c` 在 `st_lsm6dsx_i2c` 的 OF 表（`ST_LSM6DS3TRC_ID`）；`asahi-kasei,ak09918` 在 `ak8975.c`；`tcs3701` 无驱动/binding；`qcom,sm8150-slpi-pas` 在 `qcom_q6v5_pas`（但 Linux 侧无 SSC IIO/传感器接口）。

### 2.4 面板/显示
- 面板名称（4.14 overlay）：`dsi_samsung_fhd_ea8076_f1mp_cmd`、`dsi_samsung_fhd_ea8076_f1p2_cmd`、`dsi_samsung_fhd_ea8076_f1p2_2_cmd`、`dsi_samsung_fhd_ea8076_f1_cmd`、`dsi_samsung_fhd_ea8076_cmd`；`&sde_dsi` `vcie-supply = <&disp_vci_vreg>`。
- 引脚/电源：TE `qcom,platform-te-gpio = <&tlmm 8>`、reset `qcom,platform-reset-gpio = <&tlmm 6>`；`disp_vci_vreg`（fixed，TLMM 21，4000us）、`touch_vddio_vreg`/disp_vddio（TLMM 84）、`vdd_boost_vreg`（`pm8150b_gpios 5`，always-on）；面板电源表 `dsi_amoled_panel_pwr_supply` / `dsi_amoled_panel_pwr_external_supply`。
- 背光：`bl_ctrl_dcs`，`bl-min-level=2`，`bl-max-level=2047`。
- mainline 6.18：显示控制器/PHY/DISPCC/GPU 节点与驱动齐全（`sm8150.dtsi` 中默认 disabled）；无 `panel-samsung-ea8076.c` 与对应 binding（仅见 2025-07 列表补丁，未合入）；Dimensity/其他 Samsung panel 驱动不可直接复用。`simple-framebuffer`（1080×2340，stride 1080*4，a8r8g8b8）已在 mainline cepheus 初始 DTS 中存在（ACK 树未包含 cepheus DTS，见 §3.3）。

### 2.5 音频
- 4.14：`&snd_934x`（WCD934x），`quat_i2s` 路由，`qcom,msm-mbhc-usbc-audio-supported=<1>`；`cs35l41@40` @ `qupv3_se4_i2c`（reset `tlmm 89`、IRQ `tlmm 10`、boost 4000 mA/1000 nH/15 uF、`gpio-config2`）；另存在 `tas2557@4c`（IRQ TLMM 60）节点，可能为不同硬件变体；USB-C 模拟开关 `wcd_usbc_analog_en1` GPIO 35、`en2` GPIO 58、`sbu_uart_en` GPIO 25、`adc2_switch_gpio` GPIO 142。
- 6.18：`sound/soc/codecs/wcd934x.c`、`cs35l41.c`、`tas2552.c` 存在；`sound/soc/qcom/` 无 SM8150 machine 驱动（有 sdm845/sm8250/sc7180/sc7280/sc8280xp 等）；无 `qcom,sm8150` ASoC 兼容项；ADSP remoteproc/GLINK 在树，但 AudioReach/Q6DSP 对 SM8150 未配置。

### 2.6 NFC
- 4.14 节点：`&qupv3_se9_i2c` 下 `nq@28`，`compatible = "qcom,nq-nci"`，`reg = <0x28>`；`qcom,nq-irq=<&tlmm 47>`、`qcom,nq-firm=<&tlmm 48>`、`qcom,nq-clkreq=<&tlmm 113>`、`interrupts=<47 0>`、`interrupt-names="nfc_irq"`。
- 使能引脚冲突：
  - `cepheus-sm8150.dtsi`：`qcom,nq-ven = <&tlmm 103 0x00>`；pinctrl-0 用 `nfc_int_active &nfc_enable_active &nfc_clk_req_active`；
  - `xiaomi/base/sm8150-pinctrl.dtsi`：重定义 `nfc_enable_active/suspend` 的 pins 为 `gpio41`、`gpio48`；
  - `xiaomi-sdx50-sm8150-common.dtsi`：`qcom,nq-ven = <&tlmm 41>`；
  - `cepheus-pinctrl.dtsi` 注释写“41: NFC ENABLE 42: ESE Enable”，但实际 `nfc_enable_active` mux pins 为 `gpio48, gpio103`；
  - 结论：VEN 可能是 GPIO 41（pinctrl 覆盖 + sdx50 common + 项目简报），cepheus overlay 的 103 可能是过期/变体值；需在阶段 4 NFC 前以 vendor NFC 驱动或硬件测量裁决，DT 草案阶段需用户确认。
- 6.18：无 `qcom,nq-nci` 兼容项/驱动；仅有通用 `nxp,nxp-nci-i2c` 等。

### 2.7 WiFi/BT（WCN3990）
- 4.14：`bt_wcn3990` `compatible="qca,wcn3990"`，`qca,bt-vdd-core-supply=<&pm8150_l7>`、`qca,bt-vdd-pa-supply=<&pm8150l_l2>`、`qca,bt-vdd-ldo-supply=<&pm8150l_l11>`；`qupv3_se12_2uart`、`qupv3_se13_4uart` status ok。
- `sm8150.dtsi`（6.18）已有 `wifi: wifi@18800000`（`compatible="qcom,wcn3990-wifi"`，`memory-region=<&wlan_mem>`，12 个中断，iommus，`status="disabled"`）。
- 6.18 驱动/binding：`drivers/net/wireless/ath/ath10k/snoc.c`（`qcom,wcn3990-wifi`）；`drivers/bluetooth/hci_qca.c`（`qcom,wcn3990-bt`）；binding `qcom,ath10k.yaml`、`qualcomm-bluetooth.yaml`；`gki_defconfig` 中 `WLAN_VENDOR_ATH` 未启用、BT 为 `m` 且 `BT_HCIUART_QCA=y`。

### 2.8 Modem
- 4.14：`&mhi_0 { mhi,fw-name = "debug.mbn"; }`；modem 资源 `mpss_mem`（0x8e000000/0x9600000，cepheus 重写后）；modem 固件与 QMI/IPA/rmnet 在 vendor 侧。
- 6.18：`sm8150.dtsi` 有 `qcom,sm8150-mpss-pas`（`qcom_q6v5_pas`，`sm8150-mpss-pas` 用 `mpss_resource_init`）；MHI host、QRTR、GLINK/SMP2P 均在树；`drivers/net/ipa` 无 `qcom,sm8150-ipa` 兼容项、无 IPA v4.1 数据表、无 sm8150 IPA DT 节点（SM8150 为 IPA v4.1；现支持 v3.1/v3.5.1/v4.2/v4.5/v4.7/v4.9/v4.11/v5.0/v5.5）。

### 2.9 UFS
- 4.14：`&ufshc_mem`：`vdd-hba-supply=<&ufs_phy_gdsc>`、`vcc-supply=<&pm8150_l10>`（2.95–2.96 V，750 mA）、`vccq2-supply=<&pm8150_s4>`（750 mA）、`qcom,vddp-ref-clk-supply=<&pm8150_l9>`；`&ufsphy_mem`：`compatible="qcom,ufs-phy-qmp-v4"`、`vdda-phy-supply=<&pm8150_l5>`、`vdda-pll-supply=<&pm8150l_l3>`、max current 90200/19000 uA；`lanes-per-direction=<2>`。
- 6.18：`sm8150.dtsi` 的 `ufs_mem_hc: ufshc@1d84000`（`qcom,sm8150-ufshc`，reg 含 `std` 0x1d84000 与 `ice` 0x1d90000，`clock-names` 含 `ice_core_clk`）、`ufs_mem_phy: phy@1d87000`（`qcom,sm8150-qmp-ufs-phy`）均 `status="disabled"`；`drivers/ufs/host/ufs-qcom.c` 调 `devm_of_qcom_ice_get()` 支持 legacy `ice` reg 或 `qcom,ice` phandle。

## 3. 阶段 1 发现的关键差异与未决项（需阶段 2/4 前确认）

### 3.1 UFS standalone ICE 与本地 6.18 binding 冲突（重要）
- 项目要求阶段 2：“UFS 节点严格按 6.18 的 standalone ICE binding 描述：独立 `crypto@1d90000` 节点，UFS 通过 `qcom,ice = <&ice>` 引用”。
- 本地 6.18 实际：
  - `Documentation/devicetree/bindings/crypto/qcom,inline-crypto-engine.yaml` 的兼容列表**不含** `qcom,sm8150-inline-crypto-engine`（只列 qcs8300/sa8775p/sc7180/sc7280/sm8450/sm8550/sm8650/sm8750）；
  - `Documentation/devicetree/bindings/ufs/qcom,ufs.yaml` 的 sm8150 条件仍要求 `reg` 2 项（`std`,`ice`）+ `reg-names`；
  - `sm8150.dtsi` 的 UFS 节点即 legacy 形态（`reg-names="std","ice"`，无 `qcom,ice`）；
  - `drivers/soc/qcom/ice.c` 的 `of_match` 只有 `qcom,inline-crypto-engine`（作为 fallback 可匹配第二 compatible），`devm_of_qcom_ice_get()` 同时支持 legacy 与 phandle。
- 结论：若按简报写 standalone ICE 节点，dtbs_check 会因兼容列表与 binding 不匹配失败，除非同时向 `ack-6.18` 增补 binding/驱动支持（涉及修改参考源与驱动，属较大决策）。需用户确认：(a) 阶段 2 使用现有 6.18 合法形态（legacy `std`+`ice`）先保证 dtbs_check 通过；或 (b) 允许新增 `qcom,sm8150-inline-crypto-engine` 兼容项/绑定支持后使用 standalone 形态。建议 (a) 先启动，(b) 作为后续 KMI/上游兼容工作单独立项。

### 3.2 NFC 使能引脚冲突
- 见 §2.6；需在 NFC 模块文档/DTS 草案阶段裁决 `nq-ven` = GPIO 41 还是 103。

### 3.3 ACK 6.18.39 树中没有 `sm8150-xiaomi-cepheus.dts`，且 `gki_defconfig` 极简
- 本地 `arch/arm64/boot/dts/qcom/` 只有 sm8150-hdk/mtp/microsoft-surface-duo/sony-kumano 等，无 cepheus；mainline 初始 cepheus 支持（575 行 DTS，reserved-memory 重写、simple-framebuffer、gpio-keys、regulator 等）来自 lore 补丁，需在阶段 2 作为参考自写进 `ack-6.18`（不得直接复制 4.14 vendor DTS；上游 DTS 为 BSD-3-Clause，可改写）。
- `gki_defconfig` 仅启用核心（653 行 =y / 74 行 =m）：`PINCTRL_SM8150`、`QCOM_CLK_RPMH`、`COMMON_CLK_QCOM`、`QCOM_RPMH`、`ARM_SMMU`、`I2C_QCOM_GENI`、`SPI_QCOM_GENI`、`QCOM_TSENS`、`DRM_MSM`、`UFS_QCOM`、`PHY_QCOM_QMP_UFS`、`ATH10K_SNOC`、`SND_SOC_QCOM` 等均未启用（阶段 0 的 Image 只验证了核心 + BakaSU）。阶段 2 需要新增 device 配置片段（或在 defconfig 中启用最小子集），这是阶段 2 的首要设计点。

### 3.4 传感器访问模型未定
- 4.14 将传感器交给 SLPI/SSC，AP 侧无 DTS 节点；6.18 虽然支持 LSM6DS3TR-C/AK09918 的 IIO 驱动，但若总线归 SLPI 独占则 AP 无法直接 probe；需确认硬件/固件归属，或采用 SLPI/FastRPC 方案（工作量大）。

### 3.5 其他
- 4.14 `cepheus-sm8150-camera-sensor-mtp.dtsi` 中相机节点较多但不在本阶段硬件表范围；Windows 相机状态 ⚠️（bin 配置待修），主线 camss 在 6.18 无 SM8150 兼容项（扫描未命中），暂不列入优先级。
- 指纹（Goodix 光学屏下，`goodix,fingerprint`，reset TLMM 37、IRQ TLMM 120、pwr TLMM 125）Windows ❌，且主线/Android 生物识别依赖 TEE，明确不在本阶段范围。
- GPS/位置（Windows ✅）未列入表；4.14 有 `qcom,sm8150-mpss-pas` 同源定位子系统（GNSS 走 modem），随 Modem 一并评估。
- 4.14 `sm8150-xiaomi` 基础 DTS 使用 `qcom,board-id = <0 0>` 与 overlay `qcom,board-id = <37 0>`；mainline cepheus DTS 写 `qcom,board-id = <37 0>`（bootloader 选板需要）。

## 4. 优先级与风险判断建议（待用户确认）

按“用户价值 / 主线就绪度 / 风险”建议阶段 4 重写顺序（与项目文档的默认建议略有调整）：

1. **触控（必做，阶段 3 首个模块）**：硬件事实最全，input/MT 框架成熟；主要成本是 FTS521 固件与协议重写、10 点触摸与完整 PM。
2. **面板/显示（背光）**：显示引擎已在主线，只缺 EA8076 panel 驱动；比音频/Modem 风险低，用户感知强。
3. **WiFi/BT**：主线驱动现成，主要是板级 DT + 固件/配置启用；投入最小、收益高。
4. **充电/电池**：先做 PM8150B 慢充 + 电量计（power_supply），再评估 SMB1390 快充与 P9220 无线充；工作量高但电池健康必需。
5. **传感器**：先解决 SLPI/AP 访问模型；若可 AP 直连，LSM6DS3TR-C/AK09918 可复用 IIO 驱动，仅 TCS3701 需新写。
6. **NFC**：驱动协议小但无主线、Windows 无参考，且 VEN 引脚待裁决；可独立成模块。
7. **音频**：依赖 LPASS/Q6DSP/AudioReach 与 ADSP 固件，主线未就绪，风险最高，建议放最后（或仅做 codec 探测/最小验证）。
8. **Modem**：被 IPA v4.1 缺失硬阻塞，且 Android RIL/QMI 栈复杂；建议等 IPA v4.1 或上游进展后再投入。
9. **UFS**：阶段 2 最小启动必需，但驱动已就绪，不属于阶段 4 重写项；仅需解决 ICE 绑定策略与供电/时钟 DT。

> 请用户确认/调整上述优先级与风险判断；确认前不进入阶段 2 的代码修改。

## 5. 来源索引

- 本地 `ack-6.18/`（提交 `1d3d94327` 及后续 CI 修复）：
  - `arch/arm64/boot/dts/qcom/sm8150.dtsi`（节点/兼容项/status）
  - `arch/arm64/configs/gki_defconfig`（启用项统计）
  - `Documentation/devicetree/bindings/ufs/qcom,ufs.yaml`、`Documentation/devicetree/bindings/crypto/qcom,inline-crypto-engine.yaml`、`Documentation/devicetree/bindings/clock/qcom,gcc-sm8150.yaml`
  - `drivers/soc/qcom/ice.c`、`drivers/ufs/host/ufs-qcom.c`、`drivers/clk/qcom/*sm8150*`、`drivers/pmdomain/qcom/rpmhpd.c`、`drivers/gpu/drm/msm/disp/dpu1/catalog/dpu_5_0_sm8150.h`、`sound/soc/qcom/`、`sound/soc/codecs/`、`drivers/iio/imu/st_lsm6dsx/`、`drivers/iio/magnetometer/ak8975.c`、`drivers/input/touchscreen/stmfts.c`、`drivers/bluetooth/hci_qca.c`、`drivers/net/wireless/ath/ath10k/snoc.c`、`drivers/net/ipa/ipa_main.c`、`drivers/remoteproc/qcom_q6v5_pas.c`、`drivers/power/supply/`
- 4.14 downstream（LineageOS `android_kernel_xiaomi_sm8150`，分支 `lineage-22.2`）：
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/cepheus/cepheus-sm8150.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/cepheus/cepheus-pinctrl.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/cepheus/cepheus-audio-overlay.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/common/xiaomi-sm8150-common.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/common/xiaomi-sdx50-sm8150-common.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/overlay/common/smb1390.dtsi`
  - `arch/arm64/boot/dts/qcom/xiaomi/base/sm8150.dtsi`、`sm8150-pinctrl.dtsi`
  - `arch/arm64/boot/dts/qcom/sm8150-xiaomi.dts`、`arch/arm64/boot/dts/qcom/Makefile`（overlay 基座 `sm8150-xiaomi.dtb`）
- Windows 驱动仓库：`https://github.com/qaz6750/XiaoMi9-Drivers`，`Status.md`、`components/QC8150/README.md`、`components/QC8150/Drivers/*`（Battery/Audio/USB 等包目录）
- 设备芯片识别：Device Info HW Mi 9 页面（`lsm6ds3c`、`tcs3701`、`ak0991x`、`idtp9220`、`wcn3990`、`nq-nci`、`cs35l41`、`goodix`、`fts`）：
  - https://deviceinfohw.ru/devices/item.php?item=78919
  - https://deviceinfohw.ru/devices/item.php?item=33628
- mainline 状态与 cepheus 移植：
  - https://linux-msm.github.io/mainline-status/soc/sm8150
  - https://wiki.postmarketos.org/wiki/Xiaomi_Mi_9_(xiaomi-cepheus)
  - cepheus 初始 DTS 邮件列表：https://lore.kernel.org/linux-arm-msm/b017d65e-35cc-4415-a5a1-ccf7d56bb3c7@linaro.org/T/
  - EA8076 panel 驱动评审（未合入）：https://lists.freedesktop.org/archives/dri-devel/2025-July/516761.html
  - UniXNU-cepheus 实测记录（panel/touch 字符串）：https://github.com/didazhiqian/UniXNU-cepheus1
- Windows 触摸缺陷：[W1] `Status.md` “Future Development: Improve the multi-finger input experience of the touch driver.”；2 点上限与关屏断电失效另见项目简报（`project.md` 触摸模块参考边界）。

## 6. 补充交叉验证（2026-12-20，qaz6750/linux-downstream 主线 cepheus 分支）

- 来源：`qaz6750/linux-downstream` 分支 `linux-xiaomi-6.18.y`（tip `01df741146fe`，Linux 6.18.44 之上约 75 个 cepheus/raphael 补丁）与 `linux-xiaomi-7.1.y`（`37c7d8e08ece`）；完整摘录见 `memory/discoveries/qaz6750-mainline-cepheus.md`，项目清单见 `memory/references/qaz6750-projects.md`。以下仅列对 §1–§4 的修正/新增。
- **NFC（修正 §1/§2.6 计划）**：主线分支改用通用 `nxp,nxp-nci-i2c`（`&i2c9` 0x28，IRQ `<47 IRQ_TYPE_EDGE_RISING>`，`enable-gpios = <&tlmm 103>`，`firmware-gpios = <&tlmm 48>`）；提交 `2340c1722e3e` 把 enable 从 41 改为 **103**（“按 downstream Xiaomi 硬件配置”）。本地 ACK 6.18 已有 `nxp-nci` 驱动与 `nxp,nci.yaml`（支持 enable/firmware-gpios），无需新写 binding。初版“倾向 41 / 新写 qcom,nq-nci binding”暂被取代，等待用户确认（B3）。
- **UFS ICE（修正 §1/§3.1）**：主线分支 `81ef5b187bdc` 采用 `ice: crypto@1d90000`（`compatible = "qcom,sm8150-inline-crypto-engine", "qcom,inline-crypto-engine"`）+ UFS 节点 `qcom,ice = <&ice>`，并在 in-tree `qcom,inline-crypto-engine.yaml` 追加 sm8150 兼容项（`f049d1e694c6`）；与 `project.md` 阶段 2 简报一致，B2 推荐由 A 改为 B（待用户确认）。
- **Modem（修正 §4 第 8 项）**：IPA v4.1 已有主线外可工作补丁 `cd78d75620df`（1195 行：`ipa_data-v4.1.c`、`reg/ipa_reg-v4.1.c`、`qcom,sm8150-ipa`、`qcom,ipa.yaml` 更新），不再是“无任何支持”；但 Android RIL/QMI 栈与固件仍复杂，工作量高。
- **音频（更新 §2.5）**：主线分支新增 176 行的 `sound/soc/qcom/sm8150.c`（`qcom,sm8150-sndcard`）、`sm8150-wcd9340.dtsi`（slim217,250，IRQ TLMM123，`reset-gpios = <&tlmm 143>`）、APR/`q6afe`/`q6asm`/`q6adm` 与 slimbus 节点、CS35L41 配置（`&i2c4` 0x40，IRQ TLMM10 level-low，reset TLMM89，VA=`s4a_1p8`/VP=`vph_pwr`，boost 4000mA/1000nH/15uF）；其最新提交 `df60108000ee` 删除了全部麦克风配置。说明扬声器路径有先例，风险仍高（ADSP 固件/SoC dtsi 增补）。
- **传感器（维持未决）**：`sm8150-xiaomi-cepheus.dts`（6.18.y 与 7.1.y 相同）无任何传感器/IIO 节点，`remoteproc_slpi` 为 `disabled`；主线 cepheus 移植未解决 AP 侧传感器（B4 维持）。
- **SoC 级缺口**：qaz 的 `sm8150.dtsi` 为 5925 行（本地 ACK 6.18.39 为 5406 行），增补含 `uart13`、`refgen: regulator@88e7000`（`qcom,sm8150-refgen-regulator`）、APR/WCD9340/slimbus、`ipa@1e00000`、`cci0/cci1/camss@ac65000`、standalone ICE；阶段 2 只应纳入启动必需项。
- **板级数值交叉核对（与 4.14 一致项/新项）**：
  - reserved-memory：`tz_mem@86200000/0x5500000`、`adsp_mem@8be00000/0x2200000`、`mpss_mem@8e000000/0x9600000`、`venus_mem@97600000/0x500000`、`slpi_mem@97b00000/0x1400000`、`ipa_fw_mem@98f00000/0x10000`、`ipa_gsi_mem@98f10000/0x5000`、`gpu_mem@98f15000/0x2000`、`spss_mem@99000000/0x100000`、`cdsp_mem@99100000/0x1400000`、`cdsp_sec_mem@a4c00000/0x3c00000`、`rmtfs_mem@fe101000/0x300000`（client-id 1，vmid 15）、`ramoops@a1600000/0x800000`。
  - 机型标识：`qcom,msm-id = <339 0x20000>`、`qcom,board-id = <37 0>`、`compatible = "xiaomi,cepheus", "qcom,sm8150-cdp", "qcom,sm8150"`；为上游 binding `qcom,sm8150`/`qcom,sm8150-cdp` 所需。
  - 固定 regulator：`vreg_disp_vci`（TLMM21）、`vreg_touch_vddio`（TLMM84）、`vreg_vdd_boost`（pm8150b gpio5，always-on）、`vreg_s4a_1p8`、`vph_pwr`。
  - 电池 `simple-battery`：`3200000` uAh / `12300000` uWh / 3.4–4.4 V（与 4.14 `f1-atl-3300mah` 的 3300 mAh 有出入，需真机核对；不直接采纳）。
  - 触控：`&i2c17` 0x49，`avdd = vreg_l1c_1p8`（与 4.14 `pm8150l_l1` 对应），`vdd = vreg_touch_vddio`，reset TLMM12，IRQ TLMM122 0x2008，固件名/配置同 4.14。
  - 面板：`samsung,ea8076-f1mp`，reset TLMM6，vddio `l14a_1p8`、vcie `vreg_disp_vci`、vci `l13a_2p7`，dsi phy vdds `l5a_0p875`，4 lane。
  - WiFi：`vdd-0.8-cx-mx = vdda_wcss_pll`、`vdd-1.8-xo = l7a_1p8`、`vdd-1.3-rfa = l2c_1p3`、`vdd-3.3-ch0 = l11c_3p3`、`qcom,calibration-variant = "xiaomi_cepheus"`。
  - BT：`qcom,wcn3998-bt` @ uart13（`GIC_SPI 585` + `tlmm 46`），`vddio=l1a_0p75`、`vddxo=l7a_1p8`、`vddrf=l2c_1p3`、`vddch0=l11c_3p3`，`max-speed = <3200000>`。
  - 无线充：`idt,p9220` @ `&i2c4` 0x3b，IRQ TLMM90 edge-falling，`enable-gpios = <&tlmm 104 GPIO_ACTIVE_LOW>`，`power-good-gpios = <&pm8150b_gpios 7>`；SMB1390 注释 @ i2c4 0x10。
  - 触感：`pm8150b_haptics` vmax 2800mV、play-rate 5102us、wf_0 vmax 3600mV、pattern `[3e 3e]`、brake `[02 01 00 00]`。
  - 固件路径：`qcom/sm8150/xiaomi/cepheus/{adsp,cdsp,modem}.mbn`、`a640_zap.mbn`；`remoteproc_slpi` disabled。
  - 6.6 历史状态（`qaz6750/kernel_linux_6.6` README）：WiFi 可用、BT 大概率不可用、触摸需开机持续点屏、亮度撕裂（`dsi_err_worker: status=5`）、声音完全不可用、Type-C 慢充且模式切换不全——作为风险历史参考，不代表 6.18/7.1 现状。
- **不可照搬项**：`fts_521/` 为 4.14 下游驱动原样移植（约 3.8 万行）；panel/idtp9220/haptics/sm8150 machine/tfa9872/qcom_fg 无 yaml binding；`cepheus_defconfig` 为单体主线 defconfig（非 GKI fragment）。
