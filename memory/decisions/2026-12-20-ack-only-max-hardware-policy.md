# 决策：专注 ACK、最大化硬件适配、按 ACK 6.18 标准加载驱动

- 日期：2026-12-20（用户答复后记录）
- 状态：已由用户确认
- 关联：`memory/decisions/2026-12-20-forward-compatible-strategy.md`（P1–P8）、`memory/blockers/phase1-open-questions.md`

## 用户决定（原话整理）

1. **尽可能移植适配硬件**：9 个模块（触控、充电/电池、传感器、面板/显示、音频、NFC、WiFi/BT、Modem、UFS）全部在实现范围内；可以分期推进，但不能以“风险高/工作量大”为由永久排除任何模块。确实无法在本阶段完整实现时，仍按规则 16 保持节点 disabled、写 blocker、等待决策，不得以半成品充数。
2. **使用符合 ACK 6.18 标准的方式加载驱动**；驱动源码是否修改（改树内驱动/新增驱动/写 vendor 模块）不作为限制，只要能把硬件驱动好。用户明确这**不是对代码质量妥协**——规则 15–18 的质量门禁（错误路径、devm、threaded IRQ、完整 PM、dtbs_check、KMI 符号、无魔法数、无 TODO/FIXME 标志完成）全部继续执行。
3. **不做主线/发行版双轨**：P6 旁轨取消；专注 ACK 6.18。`qaz6750/linux-downstream` 仅作硬件事实、DT/compatible 对齐与版本前移经验参考，不作为运行或验证轨道。

## “ACK 6.18 标准加载方式”在本项目中的定义

允许且仅允许以下两类：

- **内核树内驱动**（内置 `=y` 或树内模块 `=m`，随 ACK 6.18 Image/modules 构建）：适用于 SoC/平台驱动及为适配 SM8150 增补/修改的树内驱动（如 `ufs-qcom`、`qcom_smbx` 增补 smb5、IPA v4.1、CAMSS SM8150、panel、power_supply、ASoC machine 等），以及对应的 `sm8150.dtsi` 增补与 binding yaml 修改。
- **vendor 模块 `.ko`**（`vendor_modules/` 下独立源码，通过 Kleaf/外部模块构建，只使用 KMI 符号列表内符号，放 vendor_boot ramdisk `/lib/modules/` 并由 first-stage init 读取 `modules.load` 加载）：适用于不进入内核 Image 的板级/外设驱动（如触控等阶段 3 起的 vendor 模块）。
- 禁止：4.14 ABI 模块/向下兼容加载、LKM 修补方式、修改 KMI 符号列表、禁用 dtbs_check、`|| true`。

## 对策略提案 P1–P8 的修订

- **P1（对齐主线 DT）**：保留作为事实与结构参照（compatible/属性名/数值尽量与 qaz 6.18 主线 DTS 可 diff），但不再以“未来迁主线”为目标；以 ACK 6.18 in-tree binding 为准，缺失 binding 自行补齐 yaml 并过 dtbs_check。
- **P2（上游形状驱动）**：保留（标准子系统、devm、threaded IRQ、PM、MODULE_LICENSE）。
- **P3（分层小补丁栈）**：保留（binding → SoC dtsi → board DTS → 驱动/配置）。
- **P4（版本迁移清单）**：保留但服务于 ACK 版本升级（6.18→后续 android18/ACL 分支）；改为按 ACK 实际升级需要维护。
- **P5（手工跟踪）**：保留（不自动 fetch/patch；只记录硬件事实与兼容性要点）。
- **P6（主线/UEFI 旁轨）**：**取消**。
- **P7（uprev 步骤）**：保留，范围仅限 ACK 分支升级。
- **P8（不照搬项）**：保留并强化（不复制 `fts_521/` 下游移植代码、不照搬缺 binding 驱动、不使用单体 defconfig；但允许为适配而修改树内驱动，前提是质量门禁全过）。

## 对阶段 1 未决项的裁决

- **B1 优先级**：所有模块均在范围内；仍按建议顺序分期（触控 → 面板/显示 → WiFi/BT → 充电/电池 → 传感器 → NFC → 音频 → Modem，UFS 属阶段 2 启动必需），后续可按实测调整。音频、Modem 不得排除。
- **B2 UFS ICE**：采用 **standalone ICE**（`crypto@1d90000` + UFS `qcom,ice = <&ice>`），允许修改 `sm8150.dtsi` 与 in-tree `qcom,inline-crypto-engine.yaml` 追加 `qcom,sm8150-inline-crypto-engine`；实现前按规则 5 先读 `ufs-qcom.c`、`ice.c`、相关 binding，核对解析后再提交。
- **B3 NFC**：以 **GPIO 103**（qaz 6.18/7.1 分支实测值）为初值，IRQ 47、FIRM 48 不变，使用通用 `nxp,nxp-nci-i2c`（ACK 6.18 已有驱动与 binding）；真机 probe 失败按规则 7 停止并回报复核。
- **B4 传感器**：维持未决但方向确定——优先验证 AP 直连 I2C/IIO（LSM6DS3TR-C、AK09918 复用 6.18 驱动，TCS3701 自写驱动+binding）；若硬件总线归 SLPI 则评估 SLPI/FastRPC 路线。不得直接放弃。
- **B5 平台启用与 DTS**：采用 device 配置片段（`gki_defconfig` 基础上合并 fragment）+ **自写**板级 DTS + 必要 SoC 级 `sm8150.dtsi`/binding 增补；具体文件放置位置与 DTS 中的 reserved-memory/memory/stdout-path 数值在阶段 2 前给出草案并等待用户确认（人工把关项）。
