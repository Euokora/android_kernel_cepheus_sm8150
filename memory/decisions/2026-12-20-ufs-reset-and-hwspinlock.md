# 决策：补 UFS 复位 GPIO 与 HWSPINLOCK_QCOM；诊断改用正常启动 + 串口日志

- 日期：2026-12-20
- 状态：已实施（待 CI / 真机验证）

## 决定

1. `&ufs_mem_hc` 增加 `reset-gpios = <&tlmm 175 GPIO_ACTIVE_LOW>`。
   - 依据：原厂 cepheus DTB 存在 `ufs_dev_reset_assert/deassert` 引脚状态（pin 名 `ufs_reset` = 上游 SM8150 pinctrl 的 TLMM 175）；MTP/HDK 参考板同用 tlmm 175。6.18 ufs-qcom 仅在提供 reset-gpios 时通过 `ufs_qcom_device_reset()` 发复位脉冲，缺失导致 link startup 失败（-EIO）。
2. `cepheus.config` 增加 `CONFIG_HWSPINLOCK_QCOM=y`。
   - 依据：诊断日志 `qcom-smem: failed to retrieve hwlock`；`smem` 节点 `hwlocks = <&tcsr_mutex 3>` 依赖 `qcom,tcsr-mutex` 驱动。
3. 后续真机验证采用正常启动镜像 + `console=ttyGS0 ignore_loglevel loglevel=8` + 预开 COM3 实时抓取；不再使用 `rdinit=/nonexistent` 强制 panic（该路径在 root 等待处停住，不触发 panic）。若仍需 panic dump，使用 `rdinit=/fstab.qcom init=/fstab.qcom`（存在但不可执行触发 `Requested init failed` panic），并确保 ramoops 布局与原厂一致。

## 未采纳/暂缓

- 启用 LLCC/TSENS/CPR/CPUFreq、修复 `adreno_smmu`（GPU）超时、处理 gcc critical clock WARN：不影响 UFS/root/串口主链路，留待后续模块阶段或完整日志确认。
- 删除 UFS 供电属性：原厂 dtbo fixup 确认 L5A/L3C 对应 PHY 供电，且与 MTP 一致，保留。
