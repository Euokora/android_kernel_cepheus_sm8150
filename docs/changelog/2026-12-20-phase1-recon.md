# 2026-12-20 阶段 1：只读侦察与硬件事实表

## 交付

- `docs/hardware-facts.md`：9 个模块总表（触控/充电电池/传感器/面板显示/音频/NFC/WiFi-BT/Modem/UFS）+ 分模块硬件事实 + 关键差异 + 优先级建议 + 来源索引。
- `docs/changelog/2026-12-20-phase1-recon.md`：本阶段变更记录。
- `memory/discoveries/windows-touch-driver-limitations.md`：Windows 触摸驱动 2 点上限/关屏失效缺陷、4.14 ST-FTS 事实与重写验收约束。
- `memory/references/phase1-sources.md`：4.14/Windows/mainline 参考链接与摘录。
- `memory/decisions/2026-12-20-phase1-reference-sourcing.md`：只读参考、不复制 vendor 代码的边界。
- `memory/blockers/phase1-open-questions.md`：优先级确认、UFS ICE 冲突、NFC VEN 冲突、传感器 SLPI/AP 访问模型、阶段 2 平台启用方式。

## 主要发现（摘要）

1. **ACK 6.18.39 树无 `sm8150-xiaomi-cepheus.dts`**；mainline 初始 cepheus DTS 存在于 lore 补丁（BSD-3-Clause），需阶段 2 自写/改写。
2. **`gki_defconfig` 极简**（653 y / 74 m）：未启用 SM8150 平台驱动（pinctrl/gcc/rpmh/arm-smmu/i2c/spi/tsens/drm/ufs 等）；阶段 2 需 device config fragment 或改 defconfig。
3. **UFS**：主线 ufs-qcom/PHY 支持 sm8150；本地 binding/驱动为 legacy `std`+`ice` 形态，standalone ICE 的 sm8150 兼容项不在 6.18 binding 中（B2）。
4. **显示**：MDSS/DPU/DSI/DSI-PHY/DISPCC/GPU 驱动齐备；缺 EA8076 panel 驱动/binding。
5. **触控**：4.14 `st,fts` FTS521 @ se17 0x49，IRQ 122 flags 0x2008、reset 12、vdd TLMM 84、avdd pm8150l_l1、固件 `st_fts_f1.ftb`；主线只有 `st,stmfts`。
6. **充电/电池**：PM8150B charger/FG + SMB1390 + IDT P9220；主线仅有 PM8150B Type-C，无 AP 侧 charger/FG/SMB1390/P9220 驱动。
7. **传感器**：芯片为 LSM6DS3TR-C（st_lsm6dsx 支持）、AK09918（ak8975 支持）、TCS3701（无驱动）；4.14 通过 SLPI/SSC（无 AP 侧 DTS 节点）。
8. **NFC**：`qcom,nq-nci` @ se9 0x28，IRQ 47、FIRM 48、CLKREQ 113；VEN 在 overlay 为 103、pinctrl/sdx50 common 为 41（B3）；主线无 nq-nci 驱动。
9. **WiFi/BT**：WCN3990；主线 ath10k SNOC + hci_qca 与 binding 已支持；板级 supplies/UART/reserved-memory 需补。
10. **Modem**：`qcom,sm8150-mpss-pas` 支持；但 IPA v4.1 无支持（无 IPA data/DT 节点），数据路径硬缺口。
11. **音频**：WCD934x + CS35L41 codec 驱动在树；无 SM8150 LPASS/ASoC machine 驱动，音频主线未就绪（极高工作量）。
12. **Windows 触摸**：仅 2 点、关屏断电后失效；`Status.md` Future Development 明确待改进多点体验；不可照搬协议/PM。

## 验证

- 仅新增 docs/memory 文件，未改 `ack-6.18/`；无需构建/dtc；`git diff --stat` 与文件列表见提交信息。
- 未执行 push（规则 2c：push 由用户手工执行）。
