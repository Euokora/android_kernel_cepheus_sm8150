# 阻塞/待验证：USB 串口内核日志调试通道

- 日期：2026-12-20
- 状态：**待推送 CI → 真机验证**
- 关联：`docs/modules/usb-debug.md`、`memory/decisions/2026-12-20-usb-serial-debug-console.md`、`memory/blockers/boot-image-validation.md`

## 待 CI 验证（推送后）

1. 配置断言：`USB_DWC3_QCOM`、`PHY_QCOM_USB_SNPS_FEMTO_V2`、`USB_ROLE_SWITCH`、`SPMI`、`SPMI_MSM_PMIC_ARB`、`MFD_SPMI_PMIC`、`REGULATOR_QCOM_USB_VBUS`、`TYPEC_QCOM_PMIC`、`USB_G_SERIAL`、`U_SERIAL_CONSOLE` 均为 `=y`。
2. `dtbs_check` 接受新增的 PM8150 LDO2/LDO12/SMPS5、`usb_1`/`usb_1_dwc3`/`usb_1_hsphy`、`pm8150b_vbus`、`pm8150b_typec` + `usb-c-connector` 节点。
3. 构建通过并产出新的 AnyKernel3 zip；zip 内 `anykernel.sh` 含 `patch_cmdline ... console=ttyGS0`。

## 待真机验证（失败即停，保留日志）

1. 刷入 `cepheus-AnyKernel3-<KVER>.zip`（先备份 boot）。刷前把 USB-C 连到 PC；Linux `dmesg` 应看到新 USB 设备/Cdc Acm，`/dev/ttyACM0` 打开（115200 8N1）应输出内核日志。
2. 预期关键日志：`dwc3`/`a600000.usb` probe、`usb_1_hsphy`、`pm8150b-typec`/TCPM、`g_serial` 绑定、`ttyGS0` console 注册；随后 UFS/touch 等日志。
3. 若完全没有 USB 设备枚举：记录 PC 端 `dmesg`；检查是否需调整 `pm8150b_typec`/SPMI 或回退为纯 peripheral 模式排查；不盲目反复刷机。
4. 若枚举出 CDC ACM 但无输出：确认 cmdline 已包含 `console=ttyGS0`（可从 boot header 检查或 recovery 日志），必要时用 pstore/ramoops 取日志。

## 已知限制

- legacy `g_serial` 占用 UDC，adb/configfs 无法并行；待系统启动问题解决后再切换。
- 充电/电池、显示、WiFi/BT、传感器、音频、NFC、Modem 仍未实现；最小可交互启动仍需显示与 adb。

## 补充（2026-12-20 推送前静态审计）

- 发现缺口：`CONFIG_QCOM_PDC` 未启用，但 `sm8150.dtsi` 的 `pdc` 节点被 `usb_1` 的 `interrupts-extended`（`<&pdc 9/8/6>`）引用；无 PDC 驱动时 `of_irq_get()` 返回 `-EPROBE_DEFER`，USB wakeup IRQ 无法建立。已在 `cepheus.config` 增加 `CONFIG_QCOM_PDC=y` 并在 workflow 断言；PDC 同时为 suspend/resume 唤醒链所需。
- 其他静态确认：`ARM_SMMU_QCOM` 由 `def_tristate y`（`ARCH_QCOM=y`）自动启用并 `select QCOM_SCM`，`apps_smmu` 支持 `qcom,sm8150-smmu-500`；`dm-linear.o` 随 `BLK_DEV_DM=y` 无条件编译，super 动态分区所需 DM/verity/ext4/f2fs/erofs 均为 `=y`；`MODULE_SIG=y` 但未设 `MODULE_SIG_FORCE`，未签名 vendor 模块可加载；LineageOS cepheus boot 分区 128 MiB、header v2，AnyKernel3 尺寸余量充足。
- `g_serial` 控制台缓冲 `GS_CONSOLE_BUF_SIZE=8192`：早期启动日志回放仅保留约 8 KiB，需在启动时尽快打开 PC 端 COM 口捕获后续实时日志（详见 `docs/modules/usb-debug.md` §4）。
