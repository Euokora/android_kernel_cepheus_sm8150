# 2026-12-20 阶段 3：UFS link startup 根因修复（power-domains + 对齐 qaz DTS）

## 背景

提交 `9ce936ed2`（UFS `reset-gpios = <&tlmm 175 GPIO_ACTIVE_LOW>` + `CONFIG_HWSPINLOCK_QCOM=y`）的真机正常启动镜像仍失败：

- `ufshcd-qcom 1d84000.ufshc: link startup failed 1`（UIC `DME_LINK_STARTUP` 命令 error=1）
- `ufshcd_pltfrm_init() failed with error -5`（-EIO）
- init first-stage mount 找不到 `metadata, system, vbmeta` → `InitFatalReboot: signal 6` → 循环重启

说明 reset-gpio 不是根因。串口日志 `E:/Cepheus/artifacts/serial-live-20261220-155008.log`（`loglevel=8` 使 8KB g_serial 缓冲丢失约 50KB 早期日志，后续恢复默认 loglevel）。

## 根因定位

对比 `qaz6750/linux-downstream` 分支 `linux-xiaomi-6.18.y` 的、已真机验证启动的 cepheus DTS，发现两处关键差异：

1. **`sm8150.dtsi` 的 `ufs_mem_hc` 缺 `power-domains = <&gcc UFS_PHY_GDSC>`**：qaz 的 dtsi 有这一行。UFS 控制器侧 GDSC（属于 GCC）未打开时，UFS PHY 硬件块没有电源，`DME_LINK_STARTUP` 无法完成 → UIC error=1。这是本次 link startup 失败的主因。
   - 注：`ufs_mem_phy` 节点本来就有 `power-domains = <&gcc UFS_PHY_GDSC>`，只有 HC 节点漏了。
2. **board DTS 手动加的 supply/reset-gpios 与 qaz 成功配置不符**：qaz 的 `&ufs_mem_hc`/`&ufs_mem_phy` 只有 `status = "okay"`，没有任何 `vcc/vccq/vccq2-supply`、`vdda-phy/pll-supply` 或 `reset-gpios`。
   - `ufshcd_populate_vreg()` 对缺失 supply 按 always-on（dummy regulator）处理，因此移除我们手动加的 supply 是安全的。
   - ufs-qcom 通过 `GCC_UFS_PHY_BCR`（`resets`）与 `#reset-cells` 完成控制器/PHY 复位，GPIO 复位非必需。

## 修改

- `ack-6.18/arch/arm64/boot/dts/qcom/sm8150.dtsi`：`ufs_mem_hc` 节点补 `power-domains = <&gcc UFS_PHY_GDSC>`（放在 `reset-names` 之后、`iommus` 之前，与 qaz 一致）。
- `ack-6.18/arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`：`&ufs_mem_hc`/`&ufs_mem_phy` 覆盖简化为仅 `status = "okay"`，移除 `reset-gpios` 及全部 vcc/vccq/vccq2/vdda-phy/vdda-pll supply。
- `memory/blockers/boot-image-validation.md`：记录诊断 #3 根因与恢复。

## 验证状态

- 本地静态检查：DTS 大括号平衡（dtsi 723/723、board 71/71）、`git diff --check` 通过；未本地编译（规则 19/20）。
- 真机：设备已回刷原厂 `boot`/`dtbo` 备份恢复（4.14.357，adb 在线）。待推送新构建后，用正常启动镜像（仅 `console=ttyGS0`，默认 loglevel）验证 UFS link startup 与进入 first-stage init。
