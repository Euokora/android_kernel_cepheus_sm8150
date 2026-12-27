# 阶段 4 批次 1：按键 / LED / NFC / WiFi / Bluetooth（7.3 树内驱动启用）

- 日期：2026-12-27
- 内核基线：ACK `android18-7.3-lts`（Linux 7.3.6）
- 范围：仅启用 7.3 树内已有的上游驱动（板级 DTS + 配置片段 + 模块打包），不新增/改写驱动源码，保持 `ack-7.3/` 洁净基线。
- 硬件事实来源：`docs/hardware-facts.md`、`memory/discoveries/qaz6750-mainline-cepheus.md`、`qaz6750/linux-downstream`（`linux-xiaomi-7.1.y` 分支 `sm8150-xiaomi-cepheus.dts`，只读参考）。所有节点均按 7.3 树内 binding 重新编写并通过 `dtbs_check`（由 CI 验证）。

## 1. 按键（gpio-keys + PMIC power/resin）

| 节点 | 关键属性 | binding |
|---|---|---|
| 根 `gpio-keys` | `compatible = "gpio-keys"`；`pinctrl-0 = <&vol_up_pin_a &ai_key_pin_a>` | `input/gpio-keys.yaml` |
| `key-vol-up` | `gpios = <&pm8150_gpios 6 GPIO_ACTIVE_LOW>`；`KEY_VOLUMEUP`；`wakeup-source`；`debounce-interval = <15>` | 同上 |
| `key-ai` | `gpios = <&tlmm 97 GPIO_ACTIVE_LOW>`；`KEY_HOMEPAGE`；`wakeup-source`；`debounce-interval = <39>` | 同上 |
| `&pon_pwrkey` / `&pon_resin` | `status = "okay"`；resin `linux,code = <KEY_VOLUMEDOWN>` | `input/qcom,pm8941-pwrkey.yaml` |
| pinctrl | `vol_up_pin_a`（`pm8150_gpios` gpio6，normal，input-enable，pull-up）；`ai_key_pin_a`（tlmm gpio97，gpio，pull-up，input-enable） | `pinctrl/qcom,pmic-gpio.yaml` / `pinctrl/qcom,sm8150-pinctrl.yaml` |

配置：`CONFIG_KEYBOARD_GPIO=y`（gki 已有）、`CONFIG_INPUT_PM8941_PWRKEY=y`（`cepheus.config` 新增）。
模块：无（全部内建，不依赖固件）。

## 2. LED（PM8150L flash + LPG）

| 节点 | 关键属性 | binding |
|---|---|---|
| `&pm8150l_flash` | `led-0`：白色、`led-sources = <1>`、200 mA torch / 1000 mA flash / 1.28 s；`led-1`：黄色、`led-sources = <2>` 同参数 | `leds/qcom,spmi-flash-led.yaml`（`qcom,pm8150l-flash-led`） |
| `&pm8150l_lpg` | `led@2` / `led@3`：红色、`LED_FUNCTION_STATUS`、`function-enumerator` 0/1（通道 1 未用） | `leds/leds-qcom-lpg.yaml`（`qcom,pm8150l-lpg`） |

配置：`NEW_LEDS/LEDS_CLASS/LEDS_CLASS_FLASH/LEDS_CLASS_MULTICOLOR=y`，`LEDS_QCOM_FLASH=m`、`LEDS_QCOM_LPG=m`。
模块：`leds-qcom-flash.ko`、`leds-qcom-lpg.ko`（LPG 依赖 PWM，`PWM=y` 内建；经 depmod 闭包打包）。

## 3. NFC（NXP NCI over i2c9）

| 节点 | 关键属性 | binding |
|---|---|---|
| `&i2c9` | `clock-frequency = <100000>`；`status = "okay"`（QUPv3 SE9，`qup_i2c9_default` 用 gpio39/40） | `i2c/qcom,geni-i2c.yaml` |
| `nfc@28` | `compatible = "nxp,nxp-nci-i2c"`；`reg = <0x28>`；IRQ tlmm47（上升沿）；`enable-gpios = <&tlmm 103>`；`firmware-gpios = <&tlmm 48>`；pinctrl 103/48/113 | `net/nfc/nxp,nci.yaml` |
| pinctrl | `nfc_default`（gpio48/103/113，gpio，pull-up）；`nfc_sleep`（gpio48/103/113，gpio，bias-disable） | `pinctrl/qcom,sm8150-pinctrl.yaml` |

配置：`NFC=m`、`NFC_NCI=m`、`NFC_NXP_NCI=m`、`NFC_NXP_NCI_I2C=m`。
模块：`nfc.ko`、`nci.ko`、`nxp-nci.ko`、`nxp-nci-i2c.ko`。
风险备注：4.14 ROM 的 NFC 驱动是 `qcom,nq-nci`，用户态 HAL 可能走厂商节点/ioctl；上游 `nxp-nci` 是标准 NCI 字符设备，能否被该 ROM 的 NFC HAL 直接使用需 ROM 移植阶段确认（内核探测本身不依赖固件，固件由用户在打开设备时加载）。

## 4. WiFi（WCN3990 / ath10k SNOC）

| 节点 | 关键属性 | binding |
|---|---|---|
| `&wifi`（`sm8150.dtsi` 已有 `wifi@18800000`，原 disabled） | `status = "okay"`；`vdd-0.8-cx-mx = l1a 0.752 V`；`vdd-1.8-xo = l7a 1.8 V`；`vdd-1.3-rfa = l2c 1.304 V`；`vdd-3.3-ch0 = l11c 3.0–3.312 V`；`qcom,calibration-variant = "xiaomi_cepheus"` | `net/wireless/qcom,ath10k.yaml`（`qcom,wcn3990-wifi`） |
| regulator 补充 | `regulators-0` 新增 `vdd-l1-l8-l11-supply`、`vreg_l1a_0p75`、`vreg_l7a_1p8`；`regulators-1` 新增 `vdd-l7-l11-supply`、`vreg_l2c_1p3`、`vreg_l11c_3p3` | `regulator/qcom,rpmh-regulator.yaml` |

配置：`WLAN_VENDOR_ATH=y`、`ATH10K=m`、`ATH10K_SNOC=m`（GKI 默认关闭 ATH）。
模块：`ath10k_snoc.ko` 及其 depmod 闭包（`ath10k_core`、`mac80211`、`cfg80211`、`rfkill`、`ath`、`libarc4` 等，由 CI 自动解析）。
风险备注：ath10k 使用 linux-firmware 的 WCN3990 固件（与 4.14 vendor qcacld 固件格式不同），且 Android Wi-Fi HAL 通常绑定 vendor qcacld 驱动；内核驱动可加载/探测，但实际联网与 HAL 对接属 ROM 移植阶段工作（见 `memory/blockers/ack73-feature-runtime-firmware.md`）。

## 5. Bluetooth（WCN3998 / hci_qca over uart13）

| 节点 | 关键属性 | binding |
|---|---|---|
| `&uart13`（QUPv3 SE13，`qcom,geni-uart`） | `pinctrl-0/-1 = qup_uart13_default/sleep`（gpio43/44/45/46，function `qup13`）；`status = "okay"`；alias `hsuart0` | `serial/qcom,serial-geni-qcom.yaml` |
| `bluetooth` 子节点 | `compatible = "qcom,wcn3998-bt"`；`vddio = l1a`、`vddxo = l7a`、`vddrf = l2c`、`vddch0 = l11c`；`max-speed = <3200000>` | `net/bluetooth/qcom,wcn3990-bt.yaml` |

配置：`BT=m`、`BT_HCIUART=m`、`BT_HCIUART_QCA=y`（与 gki_defconfig 一致，`cepheus.config` 固定取值）。
模块：`hci_uart.ko`、`bluetooth.ko` 及闭包。
风险备注：hci_qca 在设备探测/打开阶段通过 `request_firmware` 请求 WCN3998 固件；模块在 first-stage init 加载时 `/vendor` 尚未挂载，若无固件会 probe 失败（不影响启动，但 BT 不可用）。用户态 Android BT 栈走 vendor HAL，同为 ROM 移植阶段待解决项。

## 6. 模块打包与加载链路

1. `cepheus.config` 将上述驱动设为 `=m`（按键驱动内建）。
2. workflow 的 `Stage in-tree feature modules for boot ramdisk` 步骤：
   - 调用 `scripts/resolve_ramdisk_modules.py` 扫描 `out/` 下全部内建 `.ko`；
   - 对入口模块 `ath10k_snoc hci_uart nxp-nci-i2c leds-qcom-lpg leds-qcom-flash` 由 `scripts/resolve_ramdisk_modules.py` 依据 `out/Module.symvers` 的导出提供者与各 `.ko` 的未定义符号（`llvm-nm -u`）推导模块间依赖并后序输出依赖闭包，写入 `dist/ramdisk_modules/cepheus-modules.load`，并把闭包内 `.ko` 复制到 `dist/ramdisk_modules/`；
   - 任一入口模块解析失败或缺失即 CI 失败。
3. AnyKernel3 打包：把 `dist/ramdisk_modules/*` 放入 zip 的 `ramdisk/lib/modules/`；打包步骤校验每个 `.ko` 与 `cepheus-modules.load` 都在 zip 内且内容一致。
4. `anykernel.sh`：刷机时把 `cepheus-modules.load` 中的模块名按顺序追加到 ramdisk `/lib/modules/modules.load`（去重），由 first-stage init 按依赖顺序 insmod。
5. 既有 `cepheus_touch.ko` 注入逻辑不变。BakaSU `kernelsu.ko` 保留未导出符号，**禁止**加入 `modules.load`；2026-12-27 新增 BakaSU 侧加载器适配：workflow 构建 `dist/lkmloader`（原创 freestanding C，见 `packaging/lkmloader/`）并额外产出 `cepheus-AnyKernel3-${KVER}-bakasu.zip`（`$AKHOME/lkmloader` + ramdisk 根 `kernelsu.ko`）。`anykernel.sh` 仅在该两文件存在时把 `/init` 备份为 `/init.real`、将 `lkmloader` 装为 `/init`；`lkmloader` 挂载 `/proc`，按 `/proc/kallsyms` 把全部 `SHN_UNDEF` 改写为 `SHN_ABS`+运行时地址，`init_module` `/kernelsu.ko`（参数 `/ksu_config` + `block_modules=`）后 `execve` `/init.real`，任何失败仅写 `/dev/kmsg` 并继续交回 init。普通 zip 仍不含 BakaSU、不改 `/init`。ACK 内核树未改动。

## 7. 验证状态

- 本地：DTS 括号/标签引用检查通过；`anykernel.sh`、`scripts/verify_kernel_tree.sh` `sh -n` 通过；workflow YAML 解析与所有 `run` 块 `bash -n` 通过；`verify_kernel_tree.sh` PASS（洁净基线检查通过）。
- CI run `51978980141`（提交 `50d473523`）：配置断言、Image/modules/DTB 构建、release/UTS/banner、`dtbs_check`、vendor modules 全部通过；失败在 BakaSU modpost（未导出符号），导致后续打包步骤未执行。已按用户决定调整：模块符号门禁改对照 `out/Module.symvers`，BakaSU 加 `KBUILD_MODPOST_WARN=1` 且不注入 ramdisk。
- CI run `51992706391`（提交 `9d8aca927`）**全部通过**：BakaSU、模块符号检查（out/Module.symvers）、`scripts/resolve_ramdisk_modules.py` 依赖闭包暂存、AnyKernel3 打包校验与 artifact 上传。产物：`kernel-7.3.6-Euokora-9d8aca927124`（约 129.8 MB）。
- 卡刷包内已确认包含 `cepheus_touch.ko`、`cepheus-modules.load` 与闭包内建模块（WiFi/BT/NFC/LED），不含 BakaSU `kernelsu.ko`（仅作为 `dist/vendor_modules/kernelsu.ko` artifact）。
- 2026-12-27：新增 `lkmloader` 与可选 `-bakasu` zip（含 `lkmloader`/`kernelsu.ko`）；本地通过 anykernel.sh/YAML 语法检查；CI run `52033882720`（提交 `6a3582d41`）**全流程通过**（含 `Build BakaSU LKM loader (static aarch64)` 与两 zip 打包校验），artifact `kernel-7.3.6-Euokora-6a3582d414d7`。建议先刷普通包验证批次 1，再单独测试 `-bakasu` 包（BakaSU 在 7.3 的运行时兼容性未知，刷前确认 `E:/Cepheus/artifacts/backup-20261226/` 备份和 `E:/Cepheus/artifacts/backup-20261226/boot-backup-cepheus-20261226.img`）。
- 真机：待用户安排。
