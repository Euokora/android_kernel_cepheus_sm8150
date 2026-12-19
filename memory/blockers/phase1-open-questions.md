# 阶段 1 未决事项（需要用户确认/裁决）

- 日期：2026-12-20
- 状态：阶段 1 完成（只读侦察），以下事项影响阶段 2/4 设计，确认前不修改 `ack-6.18/`、`device/`、`vendor_modules/`。

## B1. 阶段 1 优先级与风险判断（人工把关项）
- 需确认 `docs/hardware-facts.md` §4 建议的顺序/风险评估：触控 → 面板/显示 → WiFi/BT → 充电/电池 → 传感器 → NFC → 音频 → Modem（UFS 在阶段 2 启动必需，不列为重写项）。
- 与 `project.md` 默认建议（触控 → 充电/电池 → 传感器 → 面板/背光 → 音频 → NFC → 连接性 → Modem）不同之处：把 WiFi/BT 提前（主线已就绪、风险最低），把面板提前（显示引擎已就绪），把音频/Modem 后移（主线缺口大）。

## B2. UFS standalone ICE 与 6.18 binding 冲突（阶段 2 阻塞前需裁决）
- 简报要求独立 `crypto@1d90000` + `qcom,ice = <&ice>`；但本地 6.18 `qcom,inline-crypto-engine.yaml` 不含 `qcom,sm8150-inline-crypto-engine`，`qcom,ufs.yaml` 的 sm8150 仍要求 2 段 `reg`（`std`+`ice`），`sm8150.dtsi` 也为 legacy 形态。
- 选项：
  - (A，推荐) 阶段 2 先用现有 6.18 合法 legacy 形态（`reg-names="std","ice"`）实现最小启动并通过 dtbs_check；standalone ICE 作为后续独立上游化/绑定补丁项。
  - (B) 允许同时修改 `ack-6.18` 的 binding/驱动（新增 `qcom,sm8150-inline-crypto-engine` 兼容项 + yaml 列表）以支持 standalone 形态；需接受改动 binding 与潜在 KMI/上游偏离。
  - (C) 其他方案（请说明）。

## B3. NFC 使能引脚冲突（阶段 4 NFC 前需裁决）
- `cepheus-sm8150.dtsi`: `qcom,nq-ven = <&tlmm 103>`；`xiaomi/base/sm8150-pinctrl.dtsi`: `nfc_enable_active` pins = `gpio41, gpio48`；`xiaomi-sdx50-sm8150-common.dtsi`: `nq-ven = <&tlmm 41>`；pinctrl 注释提 41/42。
- 倾向：VEN=41、FIRM=48、IRQ=47、CLKREQ=113（与 pinctrl 与简报一致），需用户/后续 vendor 驱动或硬件确认 103 是否为变体/笔误。

## B4. 传感器访问模型（阶段 4 传感器前需裁决/验证）
- 4.14 把传感器交给 SLPI/SSC（`qcom,msm-ssc-sensors`，固件 slpi），AP 侧无 DTS 节点。
- 6.18 有 `st_lsm6dsx`（LSM6DS3TR-C）、`ak8975`（AK09918）、`qcom,sm8150-slpi-pas`，但无 Linux SSC 传感器框架，也无 TCS3701 驱动。
- 需要确认：传感器 I2C 总线/TLMM IRQ 是否可由 AP 直接访问（无 SLPI 固件时总线是否归 AP），还是必须走 SLPI/FastRPC 路线。前者可中工作量，后者高风险高工作量。

## B5. 阶段 2 的平台启用方式
- 6.18 `gki_defconfig` 极简（未启用 `PINCTRL_SM8150`、`QCOM_CLK_RPMH`、`COMMON_CLK_QCOM`、`QCOM_RPMH`、`ARM_SMMU`、`I2C_QCOM_GENI`、`SPI_QCOM_GENI`、`QCOM_TSENS`、`DRM_MSM`、`UFS_QCOM` 等），且 ACK 树无 cepheus DTS。
- 阶段 2 需要确定：新增 device 配置片段（例如 `device/xiaomi/cepheus/` 下的 config fragment / Kleaf 目标）还是扩展 `gki_defconfig`；以及是否直接参考 mainline 初始 cepheus DTS（BSD-3-Clause 补丁，lore 链接见 `memory/references/phase1-sources.md`）自写 DTS。此点需用户确认后再进入阶段 2。
