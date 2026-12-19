# 阶段 1 未决事项（需要用户确认/裁决）

- 日期：2026-12-20（初版）；2026-12-20 补充 qaz6750 主线分支侦察后的更新
- 状态：阶段 1 完成（只读侦察），以下事项影响阶段 2/4 设计，确认前不修改 `ack-6.18/`、`device/`、`vendor_modules/`。
- 新参考：`memory/discoveries/qaz6750-mainline-cepheus.md`、`memory/references/qaz6750-projects.md`

## B1. 阶段 1 优先级与风险判断（人工把关项）
- 需确认 `docs/hardware-facts.md` §4 建议的顺序/风险评估：触控 → 面板/显示 → WiFi/BT → 充电/电池 → 传感器 → NFC → 音频 → Modem（UFS 在阶段 2 启动必需，不列为重写项）。
- 与 `project.md` 默认建议（触控 → 充电/电池 → 传感器 → 面板/背光 → 音频 → NFC → 连接性 → Modem）不同之处：把 WiFi/BT 提前（主线已就绪、风险最低），把面板提前（显示引擎已就绪），把音频/Modem 后移（主线缺口大）。
- **更新（qaz6750 6.18/7.1 主线分支旁证）**：
  - Modem：IPA v4.1 已有可工作的主线外补丁（`cd78d75620df`，1195 行；含 `ipa_data-v4.1.c`、`reg/ipa_reg-v4.1.c`、`qcom,sm8150-ipa`），风险由“硬阻塞”下调为“工作量大但路径已知”。
  - 音频：存在 176 行的 `sound/soc/qcom/sm8150.c` machine 驱动（`qcom,sm8150-sndcard`）+ SoC 侧 APR/slimbus/WCD9340 节点 + CS35L41 配置，6.18 主线分支上已接通扬声器；仍依赖 ADSP 固件与 SoC dtsi 增补，工作量仍高。
  - 传感器：qaz 6.18/7.1 的 cepheus DTS 仍无任何传感器节点且 `remoteproc_slpi` 为 disabled，说明该路径在主线侧尚未解决（维持高风险）。
  - 新增旁证不影响 B1 建议顺序；如用户同意，Modem 可从“最后”略前提至“音频之后、相机等扩展项之前”待议。

## B2. UFS standalone ICE 与 6.18 binding 冲突（阶段 2 阻塞前需裁决）
- 简报要求独立 `crypto@1d90000` + `qcom,ice = <&ice>`；本地 6.18.39 `qcom,inline-crypto-engine.yaml` 不含 `qcom,sm8150-inline-crypto-engine`，`qcom,ufs.yaml` 的 sm8150 仍为 2 段 `reg`（`std`+`ice`），`sm8150.dtsi` 为 legacy 形态。
- **新证据（qaz6750 linux-downstream 6.18.y）**：`81ef5b187bdc`（Use standalone ICE node for UFS）+ `f049d1e694c6`（dt-bindings: crypto: ice: Document sm8150 inline crypto engine）：
  - 在 6.18 主线上直接把 `sm8150.dtsi` 的 UFS 节点去掉 `reg-names = "std","ice"`，改用 `qcom,ice = <&ice>`；新增 `ice: crypto@1d90000 { compatible = "qcom,sm8150-inline-crypto-engine", "qcom,inline-crypto-engine"; ... }`；
  - 在 `Documentation/devicetree/bindings/crypto/qcom,inline-crypto-engine.yaml` 兼容项列表中追加 `qcom,sm8150-inline-crypto-engine`；
  - 与 `project.md` 阶段 2 的简报要求一致，是行得通且已在其 6.18/7.1 分支使用的方式。
- 选项：
  - (A) 阶段 2 先用本地 6.18 合法 legacy 形态（`reg-names="std","ice"`）通过 dtbs_check，standalone 留待后续；
  - (B，**建议改为推荐**) 采用 standalone ICE 方案：阶段 2 允许在 `ack-6.18` 中修改 `sm8150.dtsi`、在 `qcom,inline-crypto-engine.yaml` 加入 `qcom,sm8150-inline-crypto-engine`，并逐行核对 `ufs-qcom.c` / `ice.c` 对 UFS 节点 `reg`/`qcom,ice` 的解析后再提交（实现前先读驱动与 binding，规则 5）。这是项目简报的原意，并有主线先行验证；代价是修改 binding 文档与 SoC dtsi（作为独立小提交、可上游化，不属于 KMI 符号变更）。
  - (C) 其他方案（请说明）。

## B3. NFC 使能引脚冲突（阶段 4 NFC 前需裁决）
- 4.14 来源：`cepheus-sm8150.dtsi` `qcom,nq-ven = <&tlmm 103>`；`xiaomi/base/sm8150-pinctrl.dtsi` `nfc_enable_active` pins = `gpio41, gpio48`；`xiaomi-sdx50-sm8150-common.dtsi` `nq-ven = <&tlmm 41>`；pinctrl 注释提 41/42。初版曾倾向 41。
- **新证据（qaz6750 6.18.y）**：`2340c1722e3e` “fix NFC enable GPIO” 将 `enable-gpios` 从 `<&tlmm 41>` 改为 `<&tlmm 103>`，提交说明称“按 downstream Xiaomi 硬件配置”；其最终节点为 `nxp,nxp-nci-i2c`（`&i2c9` 0x28，`interrupts = <47 IRQ_TYPE_EDGE_RISING>`，`enable-gpios = <&tlmm 103>`，`firmware-gpios = <&tlmm 48>`）。该分支是可在真机运行 6.18/7.1 的移植，具有实测权重。
- **建议更新为**：VEN 采用 **GPIO 103**（FIRM 48、IRQ 47 不变；`nxp,nxp-nci-i2c` 通用 binding，本地 ACK 6.18 已有驱动与 yaml，无需新 binding）。仍请用户确认是否接受 103；真机阶段若 NFC probe 失败再按失败即停原则复核 pinctrl。
- 另注：`&tlmm gpio-reserved-ranges = <0 4>, <126 4>` 对应 NFC SPI（0–3）与指纹 SPI（126–129）；本项目的 TLMM 保留区间需与 4.14/底层一致后再写入。

## B4. 传感器访问模型（阶段 4 传感器前需裁决/验证）
- 4.14 把传感器交给 SLPI/SSC（`qcom,msm-ssc-sensors`，固件 slpi），AP 侧无 DTS 节点。
- 6.18 有 `st_lsm6dsx`（LSM6DS3TR-C）、`ak8975`（AK09918）、`qcom,sm8150-slpi-pas`，但无 Linux SSC 传感器框架，也无 TCS3701 驱动。
- **新证据（qaz6750 6.18/7.1 主线分支）**：`sm8150-xiaomi-cepheus.dts` 中没有任何传感器/IIO 节点，`remoteproc_slpi` 设为 `status = "disabled"`——主线 cepheus 移植也未实现 AP 侧传感器，说明此路不是“已有现成参考”的模块。
- 仍需确认：传感器 I2C 总线/TLMM IRQ 是否可由 AP 直接访问（无 SLPI 固件时总线是否归 AP），还是必须走 SLPI/FastRPC 路线。前者可中工作量，后者高风险高工作量。建议先做一个只读验证（在阶段 4 前用 4.14 的 I2C/GPIO 数据核对芯片总线归属），或维持 disabled 等待决策。

## B5. 阶段 2 的平台启用方式
- 6.18 `gki_defconfig` 极简（未启用 `PINCTRL_SM8150`、`QCOM_CLK_RPMH`、`COMMON_CLK_QCOM`、`QCOM_RPMH`、`ARM_SMMU`、`I2C_QCOM_GENI`、`SPI_QCOM_GENI`、`QCOM_TSENS`、`DRM_MSM`、`UFS_QCOM` 等），且 ACK 树无 cepheus DTS。
- **新证据（qaz6750 6.18.y）**：主线侧使用完整 `arch/arm64/configs/cepheus_defconfig`（8149 行，单体）并自带 `sm8150-xiaomi-cepheus.dts`（1166 行，BSD-3-Clause）；本项目是 GKI + vendor 模块，不能照搬单体 defconfig。
- 仍建议：新增 device 配置片段（`device/xiaomi/cepheus/` 下 fragment / Kleaf 目标，启用平台必需驱动），并**自写**板级 DTS（结构与数值对照 qaz 6.18 主线 DTS 与 4.14 事实，逐项过 binding/dtbs_check，不复制其文件原文）。是否同意按此执行？
- 另：是否需要为阶段 2 准备 SoC 级 dtsi 增补的最小集合（`sm8150.dtsi` 的 refgen/uart13/UFS-ICE 等）——qaz 的 6.18 dtsi 为 5925 行 vs 本地 5406 行，差异集中在这些 SoC 级节点；阶段 2 只应纳入启动路径必需项（UFS/ICE、rpmh/regulator、pinctrl、uart、mdss 等），其余留待对应模块阶段。
