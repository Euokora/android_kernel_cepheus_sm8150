# 阶段 3 补充：USB 串口内核日志调试通道（USB 2.0 + Type-C + g_serial console）

- 日期：2026-12-20
- 触发：用户要求“继续适配驱动吧，至少要能做到通过 usb 串口读取到内核日志，不然不好调试”。
- 结论：以 USB 2.0 DWC3 gadget（cepheus 硬件仅 USB 2.0）+ SNPS femto HS PHY + PM8150B Type-C 为基础，启用 legacy `g_serial`（CDC ACM）与 `U_SERIAL_CONSOLE`，并在 AnyKernel3 卡刷包 cmdline 追加 `console=ttyGS0`；PC 侧 `/dev/ttyACM*` 可直接读取内核日志（不依赖显示或 adb）。

## 修改

1. `device/xiaomi/cepheus/cepheus.config`
   - 新增 `USB_DWC3_QCOM`、`PHY_QCOM_USB_SNPS_FEMTO_V2`、`USB_ROLE_SWITCH`、`SPMI`、`SPMI_MSM_PMIC_ARB`、`MFD_SPMI_PMIC`、`REGULATOR_QCOM_USB_VBUS`、`TYPEC_QCOM_PMIC`、`USB_G_SERIAL`、`U_SERIAL_CONSOLE`（均 `=y`）。
2. `ack-6.18/arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`
   - `#include <dt-bindings/usb/pd.h>`。
   - `&apps_rsc regulators-0`：新增 S5/SMPS5 与 L2A/L12A（HS PHY `vdda33`/`vdda18` 及 PD PHY 供电）；补齐 `vdd-s5-supply`、`vdd-l7-l12-l14-l15-supply`。
   - 启用 `&usb_1_hsphy`（`vdda-pll`/`vdda33`/`vdda18`，按本地 femto-v2 binding）、`&usb_1`（`qcom,select-utmi-as-pipe-clk`）、`&usb_1_dwc3`（`dr_mode="otg"`、`usb-role-switch`、`maximum-speed="high-speed"`、仅 `usb2-phy`）；`&usb_1_dwc3_hs` ↔ `pm8150b_hs_in`。
   - 启用 `&pm8150b_vbus`（500–3000 mA）、`&pm8150b_typec`（`vdd-pdphy-supply` + `usb-c-connector` dual-role PDO/port@0）。
   - 不启用 `usb_1_qmpphy`（USB 2.0 only，避免 SS PHY/DP 依赖）。
3. `.github/workflows/build-gki.yml`
   - 配置断言追加上述 10 个符号。
4. `packaging/anykernel3/anykernel.sh`
   - `dump_boot` 后 `patch_cmdline "console=ttyGS0" "console=ttyGS0"`（幂等追加；保留原 cmdline）。
5. 文档/记忆：`docs/modules/usb-debug.md`、`docs/dt-bindings.md` §5、`docs/changelog/2026-12-20-phase3-usb-serial-debug.md`、`memory/decisions/2026-12-20-usb-serial-debug-console.md`、`memory/blockers/usb-serial-debug-validation.md`、`packaging/anykernel3/README.md` 更新。

## 质量自检

- 配置：所有新符号在 workflow 合并后逐一断言 `=y`；gki 已有的 `USB_DWC3`/`USB_GADGET`/`TYPEC`/`TYPEC_TCPM`/`USB_CONFIGFS*` 保持不动。
- DT：仅启用树内已有 SoC 节点，新增 PM8150 RPMh 子节点符合 `qcom,pm8150-rpmh-regulators`；HS PHY 属性按本地 binding 命名（`vdda-pll`/`vdda33`/`vdda18`，未照搬 qaz 的 `vdd`/`vdda-phy-dpdm`）；Type-C/connector 属性剪裁自 qaz cepheus 参考。`dtbs_check` 待 CI。
- 运行时：`g_serial` 内建 + `U_SERIAL_CONSOLE`；`ttyGS0` console 在 g_serial 绑定 UDC 时注册并回放 log buffer；cmdline 修改通过 AK3 官方 `patch_cmdline`；不改动 boot 分区布局、不写 super/dtbo/vbmeta。
- 已知取舍：legacy `g_serial` 占用 UDC，Android configfs adb 不能同时绑定；后续系统可启动后需切换（见 `docs/modules/usb-debug.md` §4/§5 与 blocker）。
- 本地验证：`sh -n packaging/anykernel3/anykernel.sh`、LF 检查、`scripts/verify_kernel_tree.sh`；未本地编译（规则 19/20）。

## 验证状态

- [ ] CI（需推送）：配置断言、`dtbs_check`（USB/Type-C/regulator 节点）、Image、AnyKernel3 zip 生成与成员/字节校验。
- [ ] 真机：刷入 `cepheus-AnyKernel3-<KVER>.zip`，PC 打开 `/dev/ttyACM*` 读取 `dwc3`/`usb_1`/`pm8150b-typec`/`g_serial`/`ttyGS0` 日志；失败按规则 7 停止并保留日志。
