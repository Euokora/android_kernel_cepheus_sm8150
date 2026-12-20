# 阶段 3 补充：推送前最小启动静态审计与 QCOM_PDC 补齐

- 日期：2026-12-20
- 触发：用户询问“现在能做到最低启动要求了吗？可以的话就推送吧，我将设备插入 PC 你来调试”。
- 结论：按项目 `project.md` 阶段 2 的验收定义，当前构建以“内核启动到 first-stage init 并通过 USB 串口读取日志”为目标；静态审计发现并补齐了 USB wakeup IRQ 依赖缺口 `CONFIG_QCOM_PDC`，其余启动依赖（UFS/ICE/时钟/RPMh 电源/SMMU/I2C/触控模块/boot 卡刷包）已就绪。显示、充电/电池、WiFi/BT 等未实现，真机结果待验证。

## 1. 静态审计结论（本次未改代码部分）

- **boot/分区**：LineageOS cepheus（A-only，Retrofit 动态分区、非 VAB）`BOARD_BOOT_HEADER_VERSION=2`、`BOARD_INCLUDE_DTB_IN_BOOTIMG=true`、`BOARD_BOOTIMAGE_PARTITION_SIZE=128 MiB`；`super` 为 9.1 GB 动态分区，boot 独立。AnyKernel3 方案匹配；`BLK_DEV_DM=y` 自带 `dm-linear.o`（`dm-mod-y` 无条件包含），`DM_VERITY`/`EXT4_FS`/`F2FS_FS`/`EROFS_FS` 均 `=y`。
- **模块加载**：`MODULE_SIG=y`、未启用 `MODULE_SIG_FORCE`，未签名 vendor 模块可加载；`MODVERSIONS=y`，KMI 符号检查已覆盖。
- **IOMMU**：`ARM_SMMU_QCOM` 为 `def_tristate y` 且 `depends on ARCH_QCOM (y)` 并 `select QCOM_SCM`；`arm-smmu-qcom.c` 匹配 `qcom,sm8150-smmu-500`。UFS/USB/QUP 节点的 `iommus` 依赖满足。
- **USB 角色切换**：`dwc3/drd.c` 在 `usb-role-switch` 且未指定 `role-switch-default-mode` 时默认 peripheral（`DWC3_GCTL_PRTCAP_DEVICE`）并启动 gadget；`tcpm` 通过 `connector` fwnode 的 graph role-switch 与 DWC3 关联。gadget bus 支持 g_serial 先注册、UDC 后出现时自动绑定。
- **控制台**：`u_serial.c` `GS_CONSOLE_BUF_SIZE=8192`，`CON_PRINTBUFFER` 回放受 8 KiB FIFO 限制；PC 端需尽快打开 COM 口以接收后续实时日志。
- **启动命令/配置**：ROM 原 cmdline 含 `androidboot.hardware=qcom`、`androidboot.usbcontroller=a600000.dwc3`、`androidboot.fstab_suffix=qcom` 等，AK3 保留并追加 `console=ttyGS0`。

## 2. 本次修改

1. `device/xiaomi/cepheus/cepheus.config`
   - 新增 `CONFIG_QCOM_PDC=y`：`sm8150.dtsi` 的 `pdc` 节点被 `usb_1` 的 `interrupts-extended` 引用（`<&pdc 9/8/6>`）；未启用时 `pdc` irq domain 不存在，`of_irq_get()` 返回 `-EPROBE_DEFER`，USB wakeup IRQ 无法建立（suspend/resume 唤醒链不完整）。
2. `.github/workflows/build-gki.yml`
   - 配置断言列表加入 `QCOM_PDC`。
3. `docs/modules/usb-debug.md`
   - 配置清单补 `CONFIG_QCOM_PDC=y` 及原因；补充 g_serial 绑定/默认 peripheral/8 KiB 控制台缓冲源码事实。
4. `memory/blockers/usb-serial-debug-validation.md`
   - 追加推送前静态审计结论。
5. `memory/decisions/2026-12-20-usb-serial-debug-console.md` 追加 PDC 说明与启动验收边界（见该文件新增段落）。

## 3. 质量自检

- 错误路径/资源：本次仅配置与文档；PDC 驱动为树内已有 IRQCHIP 驱动（`IRQCHIP_MATCH("qcom,pdc")`，支持 `qcom,sm8150-pdc`），不新增自写代码。
- DT：未改 DTS；`pdc` 节点沿用 `sm8150.dtsi`（无 `status = "disabled"`，默认启用），不引入新 dtbs_check 规则面。
- KMI：未新增 vendor 模块符号；既有 `cepheus_touch` KMI 检查覆盖。
- 本地验证：`sh -n packaging/anykernel3/anykernel.sh`、`sh scripts/verify_kernel_tree.sh`、LF/换行检查；未本地编译（规则 19/20）。

## 4. 验证状态

- [ ] 推送后 Actions CI（配置断言含 `QCOM_PDC`、`dtbs_check`、Image/模块/AnyKernel3 构建）待跑。
- [ ] 真机：刷入 `cepheus-AnyKernel3-<KVER>.zip` 后采集 USB 串口日志（PC 端尽快打开 COM 口），按规则 7 失败即停并保留完整日志。
