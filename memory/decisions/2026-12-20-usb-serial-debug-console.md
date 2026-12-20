# 决策：先用 USB 2.0 gadget + g_serial 建立内核日志调试通道

- 日期：2026-12-20
- 状态：已实现，待 CI/真机验证
- 关联：`docs/modules/usb-debug.md`、`docs/changelog/2026-12-20-phase3-usb-serial-debug.md`、`memory/blockers/usb-serial-debug-validation.md`

## 决策

1. **USB 2.0 only**：按 qaz6750 mainline cepheus DTS 的硬件事实（注释 `USB 2.0 only`）只启用 `usb_1_hsphy`，不启用 `usb_1_qmpphy`；`usb_1` wrapper 设 `qcom,select-utmi-as-pipe-clk`，`usb_1_dwc3` 设 `maximum-speed = "high-speed"`、仅 `usb2-phy`。
2. **角色与 Type-C**：`dr_mode = "otg"` + `usb-role-switch`（DWC3 默认 device/peripheral 模式，即使 Type-C/role-switch 失败也可作为 gadget 枚举）；同时启用 PM8150B Type-C + VBUS 稳压器 + SPMI/MFD 以配置 CC/PD 和后续 OTG 能力。
3. **调试日志通道**：启用 legacy `g_serial`（CDC ACM）与 `U_SERIAL_CONSOLE`，AK3 安装时 `patch_cmdline` 追加 `console=ttyGS0`。这样不依赖显示和 Android 用户态即可在 PC `/dev/ttyACM*` 看到内核 log（含 console 注册时回放的 log buffer）。
4. **明确取舍**：legacy `g_serial` 自动占用第一个 UDC，Android configfs adb 不能同时绑定；本阶段以获取早期内核日志优先。待系统/显示/USB 稳定后再移除 `USB_G_SERIAL`/`U_SERIAL_CONSOLE` 与 `console=ttyGS0`（或验证 `g_serial.enable=0`），切换到 configfs ACM/adb。
5. **不扩大范围**：不启用 USB3/DP QMP PHY，不写 dtbo/vbmeta，不改 boot 分区布局；充电/电池驱动仍不在本次范围，USB 仅用于调试数据与供电（是否慢充由硬件默认/后续 charger 驱动决定，未验证）。

## 补充（2026-12-20 推送前审计）

6. **PDC 依赖**：`usb_1` 的 `interrupts-extended` 引用 `<&pdc ...>`，PDC irq domain 需 `CONFIG_QCOM_PDC=y` 才会建立，故在 `cepheus.config` 增加该符号并在 workflow 断言；PDC 也是后续 suspend/resume 唤醒链必需。
7. **启动验收边界**：本阶段以“内核启动至 first-stage init + USB 串口可读日志”为最小启动目标；显示/充电/连接性等仍未实现，不声称完整 Android 可用。控制台回放缓存仅 8 KiB（`GS_CONSOLE_BUF_SIZE`），真机调试时 PC 端应在启动早期就打开 COM 口。
