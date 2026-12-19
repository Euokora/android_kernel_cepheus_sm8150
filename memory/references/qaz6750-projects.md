# qaz6750 GitHub 项目参考清单（面向“向上兼容/跟进新版内核”）

- 记录日期：2026-12-20（阶段 1 补充只读侦察）
- 目的：盘点 `https://github.com/qaz6750` 下与 Xiaomi Mi 9 (cepheus / SM8150) 及内核向上演进有关的项目，标明角色、可借鉴内容、禁止直接引入的部分。
- 约束：所有仓库只读参考；不得把其中代码片段复制进本仓库（规则 12），只能把硬件事实/结论摘录到 `docs/`、`memory/` 后自行重写。

## 1. 清单

| 仓库 | 类型/基线 | 分支（2026-12-20 实测） | 角色与价值 | 使用边界 |
|---|---|---|---|---|
| `qaz6750/linux-downstream` | fork of `gregkh/linux`（主线 stable），约 4.4 GB | `linux-xiaomi-6.15.y`、`6.16.y`、`6.18.y`、`7.1.y`（默认）、`7.2.y`、`ohos-xiaomi-6.6.y`、`6.12.y`、`main` | **最重要**：同一套 cepheus/raphael 主线板级补丁栈按内核版本逐支前移（6.15→6.18→7.1）。`linux-xiaomi-6.18.y` = Linux 6.18.44 stable 之上约 75 个 cepheus/raphael/Xiaomi 补丁；`7.1.y` 同样携带（最新提交 2026-09-02）；`7.2.y` 目前只是干净的 7.2.3，尚未前移 cepheus | 硬件事实、DT/compatible 对齐、版本迁移清单的主要来源；其中 `fts_521/` 是 4.14 下游驱动的原样移植（约 3.8 万行），**不得复制**；多个新驱动缺 yaml binding；`cepheus_defconfig` 是单体主线 defconfig，不是 GKI fragment |
| `qaz6750/kernel_linux_6.6` | 自建，Linux 6.6（OpenHarmony/Linux on Cepheus） | `kernel_6.6`（2024-07，已停更） | 早期 6.6 移植尝试与 README 状态表（WiFi 可用、BT 大概率不可用、触摸需开机持续点屏、电池数值部分错误、Type-C 慢充/模式切换不全、亮度撕裂 `dsi_err_worker: status=5`、声音完全不可用） | 仅作历史风险旁证；状态已被 `linux-downstream` 6.15+ 大幅超越 |
| `qaz6750/android_kernel_xiaomi_sm8150` | 自建 Android 内核（5.4 QGKI 尝试） | `android-5.4.y`（2026-09）、`a14-xiaomi-4.14.y` | `project.md` 已列的 5.4 QGKI 架构可行性参考；`a14-xiaomi-4.14.y` 即 Android 14 时期的 4.14 downstream 分支 | 同 `project.md`：不复制驱动/UFS 节点；仅参考 vendor_boot 模块清单与依赖顺序 |
| `qaz6750/linux-xiaomi-cepheus-uefi` | fork of `GengWei1997/linux-xiaomi-raphael-uefi`（2026-06 建） | `main`、`test` | 小米 9 的 Linux UEFI 系统镜像构建项目：内核编译 workflow + Ubuntu Phosh/GNOME/Server 镜像 + GRUB 更新包；用于在真机上直接跑主线内核的独立验证通道 | 不进入 Android GKI 构建；可作为未来“高版本主线/上游驱动先在真机验证”的旁路（另行评估） |
| `qaz6750/Ubuntu-XiaoMi-Cepheus` | 自建（2024-01） | `main` | 早期 Ubuntu 移植打包脚本 | 历史资料，价值低 |
| `qaz6750/FingerTipS521` | 自建 Windows ARM64 FTS521 触摸驱动（已迁移至 `woa-msmnile/FingerTipS521`） | `Refactor/Touch`、`Old/Touch`、`Old/Refactor/Touch` | FTS521 寄存器/初始化/I2C 协议事实参考（与 Windows 驱动仓库同源） | 仅作寄存器时序参考；2 点上限与断屏失效已知缺陷，禁止作为协议/PM 蓝本 |
| `qaz6750/windows_hardware_audio_cs35l41_src` | fork of `map220v/cs35l41_win`（`haydn` 分支） | `haydn` | Windows ARM64 的 CS35L41 codec 驱动 WIP，寄存器初始化/上电时序旁证 | 只读事实参考 |
| `qaz6750/pil-squasher` | fork of `linux-msm/pil-squasher` | `master` | 把 split `mdt + b%02d` 固件拼成 `.mbn` 的工具；主线 cepheus 使用 `qcom/sm8150/xiaomi/cepheus/{adsp,cdsp,modem,a640_zap}.mbn`，若 Android vendor 分区只有拆分固件时需要 | 工具参考；是否在设备侧/构建侧使用需用户另定 |
| `qaz6750/sc7280-mainline` | fork of `sc7280-mainline/linux`（高通 SC7280，非 SM8150） | `sc7280-6.19.y`、`7.0.y`、`linux-samsung-7.1.y`、`7.2.y` | 与本机无关；仅说明同一作者对“按版本分支前移”的持续实践 | 不适用本机 |
| `qaz6750/alsa-ucm-conf` | fork | `master` | 实测 `ucm2/Xiaomi` 不存在，无 cepheus UCM | 价值低 |
| `qaz6750/twrp_device_xiaomi_cepheus`、`qaz6750/Raphael`、`qaz6750/msmnile-Drivers`、`qaz6750/BinariesBackup` | 设备树/驱动二进制集合等 | — | 分区表/fstab、SM8150 驱动二进制与固件文件名等旁证 | 仅只读核对 |

不相关（GPU 用户态/Windows on ARM 其它设备/UEFI 其它 SoC/个人工具）：`mesa-turnip`、`dxvk`、`vkd3d-proton`、`mesa-d3d10umd`、`edk2-*`、`mu_*`、`CPAMP-Mobile`、`AiQuotaMonitor` 等，不纳入本项目参考。

## 2. 关键结论

1. `linux-downstream` 的 `linux-xiaomi-*` 分支族是**目前公开可见的、最贴近“cepheus 持续跟进新版内核”的参考**：补丁全部以主线形态落在 `arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`、`arch/arm64/configs/cepheus_defconfig` 及各子系统目录中；升级内核版本时用少量“API/DT 适配提交”完成前移（见 `memory/discoveries/qaz6750-mainline-cepheus.md` §4）。
2. 它与本项目的差异：它是主线稳定版 + 单体 defconfig（驱动 y/m 直接进内核，没有 GKI/KMI、没有 vendor_boot 模块边界）；本项目是 ACK GKI 6.18 + vendor 模块 + KMI 约束。因此**只借鉴其硬件事实、DT 结构/命名与版本适配清单，不照搬其构建形态与下游移植代码**。
3. 已解/已修正的阶段 1 未决项（详见 `memory/blockers/phase1-open-questions.md` 更新）：UFS 采用 standalone ICE 节点并扩展 in-tree binding 有先例（`81ef5b187bdc` / `f049d1e694c6`）；NFC 使用通用 `nxp,nxp-nci-i2c` binding、使能脚修正为 GPIO 103（`2340c1722e3e`）；传感器节点在 6.18/7.1 主线 cepheus DTS 中仍不存在（仍未解决）。
4. 其新驱动的 binding 缺口（EA8076 F1MP panel、idtp9220、qcom-spmi-haptics、sm8150 ASoC machine、tfa9872、qcom_fg、fts_521 均未附 yaml）不符合本项目“每节点必须有 binding 依据 + dtbs_check”的门禁；若我们采用相同 compatible，必须自行补全 binding 文档。
