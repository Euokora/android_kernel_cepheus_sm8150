# USB 调试通道：USB 2.0 DWC3 gadget + PM8150B Type-C + CDC ACM 内核控制台

- 日期：2026-12-20
- 状态：**已写入（配置/DT/卡刷包 cmdline），待 CI 与真机验证**
- 目标：在没有显示、没有 adb 的阶段，通过 USB 串口（PC 侧 `/dev/ttyACM*`）读取内核日志，建立最小调试通道。

## 1. 硬件事实

- **USB 2.0 only**：qaz6750/linux-downstream `linux-xiaomi-6.18.y` 的 cepheus DTS 明确注释 `USB 2.0 only`，并把 `usb_1_dwc3` 的 `phys` 覆盖为仅 `usb_1_hsphy`、`maximum-speed = "high-speed"`，wrapper 设置 `qcom,select-utmi-as-pipe-clk`。因此本阶段不启用 `usb_1_qmpphy`（QMP USB3/DP combo），避免缺失 SS pipe clock/DP 依赖。
- 节点（`sm8150.dtsi`，默认 disabled）：
  - `usb_1: usb@a6f8800`（`qcom,sm8150-dwc3`/`qcom,dwc3` wrapper，`a600000.dwc3` 对应 Android cmdline `androidboot.usbcontroller=a600000.dwc3`）
  - `usb_1_dwc3: usb@a600000`（`snps,dwc3`；HS PHY `usb_1_hsphy`，SMMU `apps_smmu 0x140`）
  - `usb_1_hsphy: phy@88e2000`（`qcom,sm8150-usb-hs-phy` + `qcom,usb-snps-hs-7nm-phy`；本地 binding 要求 `vdda-pll-supply`、`vdda33-supply`、`vdda18-supply`）
- 供电（qaz cepheus 6.18 DTS 与 `sm8150-hdk/mtp` 交叉核对）：
  - HS PHY `vdda-pll` = PM8150 L5A 0.88 V（与 UFS PHY `vdda-phy` 共用，已有 `vreg_l5a_0p875`）
  - HS PHY `vdda33` = PM8150 L2A 3.072 V（`vreg_l2a_3p1`，源 BOB）
  - HS PHY `vdda18` = PM8150 L12A 1.8 V（`vreg_l12a_1p8`，源 SMPS5 `vreg_s5a_2p0`）
- Type-C（PM8150B，SPMI USID 2）：`qcom,pm8150b-typec`（`drivers/usb/typec/tcpm/qcom/`，需父 PMIC 的 regmap，来自 `qcom,spmi-pmic` MFD）；`pm8150b_vbus`（`qcom,pm8150b-vbus-reg`，500–3000 mA）作为 `vdd-vbus-supply`；`vdd-pdphy-supply` = L2A 3.1 V。qaz cepheus DTS 的 `usb-c-connector` 配置为 dual power/data role、5000 mA source/sink PDO。

## 2. 已写入的 DT（`sm8150-xiaomi-cepheus.dts`）

- `&apps_rsc regulators-0`：新增 `vdd-s5-supply = <&vph_pwr>`、`vdd-l7-l12-l14-l15-supply = <&vreg_s5a_2p0>` 及 `smps5`、`ldo2`（3.072 V）、`ldo12`（1.8 V）；`ldo5` 复用给 HS PHY `vdda-pll`。
- `&usb_1_hsphy`：`status = "okay"`、三个 supply（按本地 binding 命名）。
- `&usb_1`：`qcom,select-utmi-as-pipe-clk`、`status = "okay"`。
- `&usb_1_dwc3`：`dr_mode = "otg"`、`usb-role-switch`、`maximum-speed = "high-speed"`、`phys = <&usb_1_hsphy>`、`phy-names = "usb2-phy"`。
- `&usb_1_dwc3_hs` ↔ `pm8150b_hs_in`（`usb-c-connector` `port@0`）。
- `&pm8150b_vbus`：`status = "okay"`、500–3000 mA。
- `&pm8150b_typec`：`status = "okay"`、`vdd-pdphy-supply = <&vreg_l2a_3p1>` + `connector` 子节点（`usb-c-connector`、dual power/data、PDO 列表、port@0）。
- 未启用 `usb_1_qmpphy`、未写 `dtbo/vbmeta`；不改变现有 boot 分区布局。

## 3. 配置（`device/xiaomi/cepheus/cepheus.config`）

```
CONFIG_QCOM_PDC=y
CONFIG_USB_DWC3_QCOM=y
CONFIG_PHY_QCOM_USB_SNPS_FEMTO_V2=y
CONFIG_USB_ROLE_SWITCH=y
CONFIG_SPMI=y
CONFIG_SPMI_MSM_PMIC_ARB=y
CONFIG_MFD_SPMI_PMIC=y
CONFIG_REGULATOR_QCOM_USB_VBUS=y
CONFIG_TYPEC_QCOM_PMIC=y
CONFIG_USB_G_SERIAL=y
CONFIG_U_SERIAL_CONSOLE=y
```

- 这些符号均由 workflow 合并后断言 `=y`。
- `QCOM_PDC`：`sm8150.dtsi` 的 `pdc` 节点是 SM8150 标准 wakeup 中断控制器，`usb_1` 的 `interrupts-extended` 引用了 `<&pdc 9/8/6>`（dp/dm/ss HS PHY wake IRQ）；不启用该驱动时 `pdc` 的 irq domain 不存在，`of_irq_get()` 对这些中断返回 `-EPROBE_DEFER`，USB glue 无法请求 wakeup IRQ（suspend/resume 唤醒链路不完整）。已补 `CONFIG_QCOM_PDC=y`。
- `gki_defconfig` 已含 `USB_DWC3=y`、`USB_GADGET=y`、`USB_CONFIGFS*`、`TYPEC=y`、`TYPEC_TCPM=y`。

## 4. USB 串口内核日志机制

- 使用内核 legacy `g_serial`（`CONFIG_USB_G_SERIAL=y`，CDC ACM，`use_acm=true` 默认），内建 `U_SERIAL_CONSOLE`。DWC3 UDC（`a600000.usb`）就绪后 `g_serial` 自动绑定（6.18 gadget bus：driver 先注册、UDC 后出现时自动 bind），`gserial_alloc_line(0)` → `gs_console_init()` 注册 `ttyGS0` 控制台（`CON_PRINTBUFFER` 回放 log buffer）。
- `dr_mode="otg"` + `usb-role-switch` 未设置 `role-switch-default-mode` 时，DWC3 `drd.c` 默认进入 peripheral（`DWC3_GCTL_PRTCAP_DEVICE`）启动 gadget，因此即使 Type-C/TCPM 尚未完成 CC 检测也能注册 UDC；TCPM attach 后再经 connector graph 的 role-switch 链路切换角色。
- **控制台缓冲限制（源码事实）**：`u_serial.c` 的 `GS_CONSOLE_BUF_SIZE = 8192`。`register_console()` 回放时若早期 log 超过 8 KiB，只保留最先写入 FIFO 的部分（FIFO 满后新数据丢弃并计数 `missed`）；host 打开 CDC ACM 数据接口（`gs_console_connect`，通常需 PC 端打开 COM 口触发 set_alt）后开始实时输出。抓取早期 log 应在启动前就持续轮询/打开新出现的 COM 口，减少 `CON_PRINTBUFFER` 回放窗口内的丢失。
- 卡刷包 `anykernel.sh` 通过 `patch_cmdline "console=ttyGS0" "console=ttyGS0"` 在 boot cmdline 追加 `console=ttyGS0`（`patch_cmdline` 第一参数为匹配名，找不到 `console=ttyGS0` 时追加第二参数；保留原 cmdline，重复刷入幂等）。
- PC 侧：连接 USB-C 后尽快打开串口设备（Linux `/dev/ttyACM0`，Windows 设备管理器中的 USB 串行设备；CDC ACM 对波特率不敏感，常用 115200 8N1、无流控）。

### 已知限制（须在真机阶段确认）

- legacy `g_serial` 会占用第一个 UDC；Android init 的 configfs adb gadget 将无法同时绑定 UDC（`Device or resource busy` 类错误）。这是本阶段为“先拿到内核日志”的取舍；后续系统能启动后，可移除 `CONFIG_USB_G_SERIAL`/`CONFIG_U_SERIAL_CONSOLE` 与 cmdline `console=ttyGS0`，改用 configfs（adb / ACM console 属性 + 用户态脚本）并验证 adb。
- `console=ttyGS0` 在 USB 未连接/枚举前不会输出实时日志；早期日志依赖 `CON_PRINTBUFFER` 回放或 pstore/ramoops（`CONFIG_PSTORE*` 已由 gki_defconfig 启用，板级保留内存有 `ramoops@a1600000` 节点）。
- PM8150B Type-C 驱动依赖 SPMI/regmap；如 probe 失败，DWC3 role-switch 默认仍进入 peripheral/device 模式（`dr_mode=otg` + `usb-role-switch`），g_serial 仍可能枚举，但 CC/VBUS 检测可能异常；需真机日志判定。

## 5. 验证计划

- [ ] CI：配置断言、`dtbs_check`（新增 USB/Type-C/regulator 节点）、构建 `Image`、AnyKernel3 zip 生成与成员校验。
- [ ] 真机：刷入 `cepheus-AnyKernel3-<KVER>.zip`（boot 分区原地替换，先备份原 boot）。
      连接 USB-C 到 PC，打开 `/dev/ttyACM0`，应看到 `dwc3`、`usb_1`、`pm8150b-typec`、`g_serial`/`ttyGS0` 等相关内核日志；若枚举失败，反馈 PC 端是否出现 USB 设备、设备端是否可进 fastboot/恢复。
- [ ] 若 Type-C 或 USB 枚举失败：按规则 7 停止并保留完整日志（USB 串口输出或 pstore），不盲目重试。

## 真机验证补充（2026-12-20）

- 诊断镜像真机确认 USB CDC ACM（`g_serial`）枚举成功（Windows COM3，VID_0525/PID_A4A7），`ttyGS0` 控制台可从 PC 读取 6.18 启动日志（包括早期缓冲回放）。
- 注意：`GS_CONSOLE_BUF_SIZE=8192`，且 `initcall_debug` 会大幅放大日志量导致控制台丢消息；调试时不要同时开启 `initcall_debug`，并预先打开 COM 口读取。
- 之前猜测的 ICC 缺失已修复，DWC3/USB 枚举正常。
