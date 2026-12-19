# 阶段 1 未决事项（2026-12-20 用户裁决后状态）

- 日期：2026-12-20（初版；qaz6750 交叉验证更新；用户裁决后定稿）
- 状态：B1/B2/B3/B5 已决，B4 方向已定待技术验证；以下决定已生效（见 `memory/decisions/2026-12-20-ack-only-max-hardware-policy.md`）。
- 新参考：`memory/discoveries/qaz6750-mainline-cepheus.md`、`memory/references/qaz6750-projects.md`

## B1. 优先级与风险判断 —— 已决
- 用户裁决：**所有模块均在范围内，尽可能移植适配硬件**；可分期但不能永久排除音频/Modem/传感器。
- 采用建议顺序分期：触控（阶段 3 首个模块）→ 面板/显示 → WiFi/BT → 充电/电池 → 传感器 → NFC → 音频 → Modem；UFS 属阶段 2 启动必需，不列为重写项。后续可按实测调整。
- 风险备注（更新）：
  - Modem：IPA v4.1 有主线外可工作补丁（`cd78d75620df`，1195 行，含 `ipa_data-v4.1.c`、`reg/ipa_reg-v4.1.c`、`qcom,sm8150-ipa`），路径已知但 Android RIL/QMI 工作量高。
  - 音频：有 176 行 `sm8150.c` machine 驱动 + APR/slimbus/WCD9340 节点 + CS35L41 配置先例；依赖 ADSP 固件与 SoC 增补。
  - 传感器：qaz 6.18/7.1 主线分支未解决（无节点、slpi disabled），仍属高风险原创工作。

## B2. UFS ICE —— 已决：standalone ICE
- 采用 **standalone ICE**：`ice: crypto@1d90000`（`compatible = "qcom,sm8150-inline-crypto-engine", "qcom,inline-crypto-engine"`），UFS 节点改用 `qcom,ice = <&ice>` 并去掉 `reg-names = "std","ice"`。
- 允许修改 `ack-6.18/arch/arm64/boot/dts/qcom/sm8150.dtsi` 与 `Documentation/devicetree/bindings/crypto/qcom,inline-crypto-engine.yaml`（兼容项追加 `qcom,sm8150-inline-crypto-engine`）。
- 实现前按规则 5 先读 `ufs-qcom.c`、`drivers/soc/qcom/ice.c`、`qcom,ufs.yaml`、`qcom,inline-crypto-engine.yaml` 核对 reg/属性解析，必要时同步调整 `qcom,ufs.yaml` 的 sm8150 约束；以独立小提交、dtbs_check 通过验证。

## B3. NFC 使能引脚 —— 已决：GPIO 103（待真机验证）
- 采用 **GPIO 103**（qaz 6.18/7.1 分支提交 `2340c1722e3e` 的修正值，依据 downstream 配置）；IRQ 47（edge rising）、FIRM 48 不变。
- 使用通用 `nxp,nxp-nci-i2c`（ACK 6.18 本地已有 `drivers/nfc/nxp-nci/` 驱动与 `nxp,nci.yaml` binding，支持 enable/firmware-gpios），无需新 binding。
- 真机 probe 失败时按规则 7 停止并回报复核。

## B4. 传感器访问模型 —— 方向已定：技术验证项（保留在 blockers 跟踪）
- 用户要求尽可能适配：优先验证 **AP 直连 I2C + IIO**（LSM6DS3TR-C 复用 `st_lsm6dsx`，AK09918 复用 `ak8975`，TCS3701 自写驱动 + binding）；若硬件总线/中断归 SLPI，则评估 SLPI/FastRPC 路线（ACK 6.18 无现成 Linux SSC 框架，需另行立项并报告）。
- 4.14 来源将传感器交给 SLPI/SSC（`qcom,msm-ssc-sensors`），AP 侧无节点；qaz 6.18/7.1 主线 cepheus 也未解决（`remoteproc_slpi` disabled）。
- 阶段 4 前需做的只读验证：从 4.14/Windows/固件配置中核对 LSM6DS3TR-C、AK09918、TCS3701 所在的 I2C 总线号、地址、IRQ/GPIO 与供电；确认 AP 是否拥有总线控制权。

## B5. 阶段 2 平台启用与 DTS —— 已决原则，具体值待阶段 2 草案确认
- 采用 **device 配置片段**（`device/xiaomi/cepheus/` 下 fragment，在 `gki_defconfig` 后 merge）+ **自写板级 DTS** + 必要的 SoC 级 `sm8150.dtsi`/binding 增补。
- 驱动可按用户裁决在树内修改/新增（如 `qcom_smbx` 增补 smb5、IPA v4.1、CAMSS SM8150、panel/power_supply/ASoC 等），也可走 vendor 模块（`.ko` 经 vendor_boot/modules.load，只用 KMI 符号）；两种均为 ACK 6.18 标准加载方式。
- 仍属人工把关、需用户确认后写入 DTS 的内容：reserved-memory 地址/大小、memory 节点、chosen/stdout-path；DTS 放置位置（`ack-6.18/arch/arm64/boot/dts/qcom/` 树内 vs `device/xiaomi/cepheus/` 外部）与 vendor 模块构建/打包方式需在阶段 2 计划中确认。
- 阶段 2 仅纳入启动必需项（cpus/memory/gic/arch_timer/debug UART/rpmhcc/rpmhpd/cmd-db/gcc/pinctrl/最小 PMIC regulator/reserved-memory/UFS+ICE），其余 SoC 节点（APR/slimbus/ipa/camss 等）留待对应模块阶段。

## 已关闭事项
- 主线/UEFI 双轨（P6）：用户明确不测试主线，专注 ACK；已关闭（`memory/decisions/2026-12-20-forward-compatible-strategy.md` P6 作废）。
