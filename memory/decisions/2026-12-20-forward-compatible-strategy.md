# 决策（提案）：向上兼容的移植结构与版本跟进策略

- 日期：2026-12-20
- 状态：**提案，待用户确认**（只约束后续阶段的代码/DT 组织方式；在用户确认前不改 `ack-6.18/`、`device/`、`vendor_modules/`）
- **2026-12-20 用户答复后修订**：P6（主线/UEFI 旁轨）**取消**，专注 ACK；P1 仅保留作为事实/结构参照；允许修改树内驱动（质量门禁不变）；P4/P5/P7 范围限 ACK 版本升级。以 `memory/decisions/2026-12-20-ack-only-max-hardware-policy.md` 为准。
- 触发：用户指出 `github.com/qaz6750` 还有值得参考的项目，并明确要求“如果要往更高版本的内核推进依然能跟上”
- 依据：`memory/references/qaz6750-projects.md`、`memory/discoveries/qaz6750-mainline-cepheus.md`

## 1. 背景

- 本项目目标运行时是 ACK `android17-6.18`（GKI 6.18 + vendor 模块 + KMI 约束），不是主线内核。
- `qaz6750/linux-downstream` 展示了另一条可行路线：主线 stable + `arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts` + `arch/arm64/configs/cepheus_defconfig` + 各子系统内的小驱动，已经以少量 API 适配提交从 6.15 连续前移到 6.18、7.1（7.2 分支已建、板级补丁尚未前移）。
- 两条路线的共同点：硬件事实、DT 节点/compatible、子系统框架（DRM/ASoC/power_supply/input/IIO/IPA/CAMSS）都是主线的。差异在 GKI/KMI 与 vendor_boot 模块边界。
- 因此“向上兼容”不等于现在就换主线，而是：**让我们的 DT 与驱动保持主线形态、依赖面尽量窄，使未来 ACK 6.19/7.x 或主线化时的迁移只是局部 API/绑定适配，而不是重写。**

## 2. 策略（拟采纳的原则）

### P1. DT 以上游形态为准，并与 qaz6750 主线 cepheus DTS 保持可 diff 对齐
- 板级 DTS 只描述板级差异；SoC 公共部分通过最小化修改 `sm8150.dtsi` 或独立 `sm8150-*.dtsi` 文件补齐（例如 WCD9340、APR/slimbus 节点）。
- 节点命名、`compatible`、属性名、数值尽量与 `linux-xiaomi-6.18.y` 的 cepheus DTS 一致（如 `samsung,ea8076-f1mp`、`nxp,nxp-nci-i2c`、`cirrus,cs35l41`、`qcom,sm8150-sndcard`、`qcom,wcn3998-bt`、`qcom,sm8150-inline-crypto-engine`），这样未来把板级 DTS 迁到新版本时差异最小；硬件数值仍以我们自己的来源核对后写入 `docs/`，不复制其文件文本。
- 优先复用已有上游 binding（NFC `nxp,nxp-nci-i2c`、WiFi `qcom,wcn3990-wifi`、CS35L41、UFS `qcom,ufs` 等）；没有 binding 的节点，先自写 yaml binding 并过 dtbs_check，再写驱动。

### P2. 驱动“上游形状”，接口只走标准子系统
- 每个 vendor 模块以内核上游驱动的写法实现：`platform_driver` + `module_*_driver`、devm 资源、threaded IRQ、runtime/system PM、`MODULE_LICENSE("GPL")`、`MODULE_DEVICE_TABLE(of, ...)`。
- 只通过标准子系统交互（input、power_supply、ASoC、DRM、IIO、pinctrl、regulator、clk、nvmem），禁止跨模块私有调用、禁止包含 vendor 私有头文件、禁止修改核心框架（除必须的 SoC 级 DT binding 文档）。
- 严格只用 KMI 符号（规则 6）。KMI 内都是标准子系统 API，这也是未来 ACK 升级时兼容性的最大保障（KMI 本身在 GKI 代际内保持稳定）。

### P3. 分层小补丁栈，便于 rebase
把后续改动固定为四类、彼此独立的小提交：
1. **binding 文档**（`Documentation/devicetree/bindings/.../*.yaml`，上游格式，`dtbs_check` 通过）
2. **SoC dtsi 增补**（只加节点/属性，不改无关内容）
3. **板级 DTS**（`device/xiaomi/cepheus/` 下的 `sm8150-xiaomi-cepheus.dts`）
4. **驱动与配置**（`vendor_modules/` 下模块源码 + device 的 Kconfig/配置片段）
每个模块的提交只涉及自己的那几类文件；升级内核版本时按类分别重放，冲突面最小。

### P4. 维护“版本迁移清单”
- 新增 `docs/upstream-churn.md`（待确认后创建）：记录 `qaz6750` 各分支已暴露的 API/绑定变化类型（gpiolib、DRM panel API、ASoC/cs35l41 行为、A640 GPU、UFS ICE binding、refgen、配置项改名等，来源见 `memory/discoveries/qaz6750-mainline-cepheus.md` §4），以及本地上游 ACK 升级时需要检查的项。
- 每次 ACK 升级/新版本分支评估时按清单逐项过一遍，而不是从零排查。

### P5. 手工跟踪节奏（不自动拉取/打补丁）
- 遵守规则 2/3：脚本与 workflow 不 fetch 内核源码、不动态 apply 补丁。
- 跟踪改为“人工查阅 → 摘录到 memory/ → 手工移植”的节奏：每完成一个阶段，或每季度一次，检查 `qaz6750/linux-downstream` 的 `linux-xiaomi-*.y` 新提交与上游 mainline cepheus/sm8150 邮件列表变化，把差异写入 `memory/discoveries/`；只保留与硬件事实/兼容性相关的内容。

### P6. 双轨验证（可选，另行确认）
- 主轨：本项目 ACK GKI 6.18 + vendor 模块（Android ROM 目标）。
- 旁轨（可选）：以 `qaz6750/linux-xiaomi-cepheus-uefi` 那类 UEFI/主线启动方式，在真机上验证“高版本主线内核 + 我们的 DT/驱动”的兼容性，作为未来 uprev 的提前量。旁轨不进入本项目 GitHub Actions，也不改变主轨交付物；是否采用由用户决定。

### P7. 版本升级（uprev）的触发与步骤
触发：ACK 出现 `android18-6.19` / 7.x 分支且需要跟进，或 6.18 GKI 停止安全更新，或现有 vendor 模块无法满足新特性。
步骤（届时逐项确认）：
1. 用户手工准备新 ACK 基线仓库（不由 Agent 拉取），更新本仓库布局/基线记录；
2. 按 P3 四类补丁逐类重放（binding → SoC dtsi → board DTS → 驱动/配置）；
3. 按 P4 清单处理 API/绑定变化（预计集中在 gpiolib、DRM panel、ASoC、power_supply、IPA/CAMSS 数据表）；
4. 在 Actions 编译 Image + 模块，并跑 dtbs_check、KMI 检查；
5. 真机验证；vendor 模块随新内核重编（out-of-tree 模块天然不受旧 KMI 限制，但需重新确认导出符号仍在新 KMI 列表内）；
6. 更新 memory 决策/发现。

### P8. 明确不采用的 qaz6750 做法
- 不复制 `fts_521/` 下游移植驱动（约 3.8 万行，违反规则 9/12/15/17，且带已知启动期触摸缺陷）；仅作 FTS521 协议/固件/PM 时序旁证。
- 不照搬无 binding 的节点/驱动组合；我们要么用已有 binding，要么自写 yaml 并过 dtbs_check。
- 不照搬 `cepheus_defconfig` 的单体形态；本项目继续用 GKI 配置 + device 配置片段/vendor 模块。
- 不因为“参考代码能跑”而放过质量门禁（错误路径、PM、并发、KMI、dtbs_check 仍按规则 15/16/17/18 执行）。

## 3. 近期可执行的低风险动作（不改内核代码）
1. 把 `memory/discoveries/qaz6750-mainline-cepheus.md` 的事实用于修正阶段 1 硬件事实表附表与未决项（NFC VEN、UFS ICE、Modem IPA、音频风险）。
2. 阶段 2 设计 DTS 草案时，以 `linux-xiaomi-6.18.y` 的 cepheus DTS 作为结构对照（不是复制源），重点对齐：reserved-memory 数值、rpmh regulator 标签、i2c 总线编号（i2c4/i2c9/i2c17）、面板/触摸/CS35L41/无线充节点、UFS+ICE、UART13+BT、WiFi。
3. 待用户确认后创建 `docs/upstream-churn.md`；确认是否启用 P6 旁轨。

## 4. 待用户确认
- 是否采纳 P1–P8 作为后续阶段的组织原则（尤其是 P1 的“与 qaz cepheus DTS 对齐”、P4 的 churn 清单、P6 的可选旁轨）。
- 阶段 2 的 DTS/驱动起草是否按上述原则执行（具体仍按规则 4 先出草案等确认）。
