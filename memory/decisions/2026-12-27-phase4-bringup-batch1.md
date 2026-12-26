# 阶段 4 批次 1：按键 / LED / NFC / WiFi / BT 启用（7.3 树内驱动）

- 日期：2026-12-27
- 状态：已实现板级 DTS + 配置 + CI 模块打包，待 GitHub Actions 验证（未刷机）

## 决策

1. 仅启用 ACK 7.3 树内已有驱动（`gpio-keys`、`pm8941-pwrkey`、`qcom,spmi-flash-led`、`leds-qcom-lpg`、`nxp-nci`、`ath10k_snoc`、`hci_qca`），不向 `ack-7.3/` 写入驱动源码，保持洁净基线（规则 10）。
2. 树内驱动按 GKI 习惯保持 `=m`（按键驱动 `=y` 内建）；模块由 workflow 用 depmod/modprobe 计算依赖闭包与顺序，经 AnyKernel3 写入 boot ramdisk `/lib/modules/` 并在 `modules.load` 中按顺序注册。
3. BakaSU 静态 KMI 门禁问题暂不处理（用户决定先推进硬件驱动）；7.3 KMI 符号列表缺口仍记录在 `memory/blockers/ack73-kmi-symbol-list-gap.md`。

## 修改清单

- `ack-7.3/arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`：gpio-keys、PON 按键、PM8150L flash/LPG、i2c9 NFC、uart13 WCN3998 BT、wifi WCN3990、新增 PM8150/PM8150L LDO 1a/7a/2c/11c 及对应 pinctrl。
- `device/xiaomi/cepheus/cepheus.config`：按键/LED/NFC/WiFi/BT 配置项。
- `.github/workflows/build-gki.yml`：新增配置断言、模块依赖闭包解析与暂存步骤、AnyKernel3 注入校验。
- `packaging/anykernel3/anykernel.sh`：把 `cepheus-modules.load` 追加到 `/lib/modules/modules.load`。
- `docs/modules/batch1-peripherals.md`、`docs/dt-bindings.md`、`memory/blockers/ack73-feature-runtime-firmware.md`。

## 验证

- 本地：`sh -n` 脚本通过、workflow YAML/`bash -n` 通过、`verify_kernel_tree.sh` PASS（洁净基线）。
- CI：待验证（dtbs_check + 配置断言 + 内建模块构建/闭包 + 卡刷包内容校验）。
- 真机：未刷；刷机前备份仍为 `E:/Cepheus/artifacts/backup-20261226/`（SHA-256 与 12-20 备份一致）。
