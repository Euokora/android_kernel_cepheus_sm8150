# 阶段 3：USB 串口控制台真机打通 + SMEM/HWSPINLOCK 与 UFS 复位修复

- 日期：2026-12-20
- 关联镜像：`6.18.39-Euokora-ad46600b9d80`（含 ICC 修复；CI run 50587692549 全绿，artifact 78.7 MiB）
- 关联诊断日志：`E:/Cepheus/artifacts/serial-live-20261220-144853.log`

## 1. 真机结果（诊断镜像，header v0 + 追加 DTB + `console=ttyGS0`）

- **USB 串口控制台已打通**：`g_serial` CDC ACM 成功枚举为 COM3（VID 0525/PID A4A7），`ttyGS0` 控制台可读。
- 内核正常引导：`Machine model: Xiaomi Mi 9`、PSCI v1.1、GCC/PMIC/RPMh/PDC/SPMI/Type-C 驱动运行；Type-C `pmic@2:typec@1500` 中断（tx_sig）有响应。
- 内核引导到 `kernel_init` 后打印：
  `check access for rdinit=/nonexistent failed: -2, ignoring` → `Waiting for root device PARTUUID=...`。
  原因：`rdinit` 指向不存在路径时 `kernel_init_freeable` 放弃 initramfs 并等待 root 设备，`init=/nonexistent` 的 panic 路径不会到达（因此未产生 pstore dump）。
- **UFS 主机探测失败**（根因阻断）：
  `ufshcd-qcom 1d84000.ufshc: link startup failed 1` → `error -EIO: Initialization failed with error -5`。
- **SMEM 探测 defer**：
  `platform smem: deferred probe pending: qcom-smem: failed to retrieve hwlock`（`probe of smem returned -517`），缺硬件锁 provider。
- 其他：`arm-smmu 2ca0000.iommu`（`adreno_smmu`，GPU）超时 `-110`；`gpi_dma2`、`regulator-touch-vddio` 初始 defer 后已恢复；`vreg_touch_vddio disabling`（无消费者，正常）。
- 启动早期 2.425s 有一条 `gcc_sm8150_probe` 中 critical branch clock 的 `status stuck at 'off'` WARN（时钟仍继续注册；待完整日志进一步确认）。

## 2. 静态根因与修复

1. **UFS 设备复位 GPIO**：原厂 cepheus DTB 的 `pinctrl@300000` 存在 `ufs_dev_reset_assert`（output-low）/`ufs_dev_reset_deassert`（output-high）状态，pin 名 `ufs_reset`；上游 SM8150 pinctrl 的 `ufs_reset` 对应 TLMM pin 175（`pinctrl-sm8150.c` `PINCTRL_PIN(175,"UFS_RESET")`），与 `sm8150-mtp.dts`/`hdk.dts` 的 `reset-gpios = <&tlmm 175 GPIO_ACTIVE_LOW>` 一致。我们的 `&ufs_mem_hc` 缺少该复位线，6.18 `ufs-qcom` 的 `ufs_qcom_device_reset()` 不会触发复位脉冲，UFS link startup 失败。已在 board DTS 增加 `reset-gpios = <&tlmm 175 GPIO_ACTIVE_LOW>`。
2. **SMEM 硬件锁**：`smem` 节点 `hwlocks = <&tcsr_mutex 3>`，需要 `CONFIG_HWSPINLOCK_QCOM=y`（匹配 `qcom,tcsr-mutex`）。`gki_defconfig` 仅有 `CONFIG_HWSPINLOCK=y`，`CONFIG_HWSPINLOCK_QCOM` 未启用。已在 `cepheus.config` 增加并在 workflow 断言 `CONFIG_HWSPINLOCK_QCOM=y`。

## 3. 其他确认

- 上游 ICC 路径有效：`usb_1` 带 `interconnects`，启用 `INTERCONNECT_QCOM_SM8150` 后 DWC3/g_serial/Type-C 均工作。
- 原厂 UFS PHY 供电经 dtbo `__fixups__` 解码确认：`vdda-phy-supply = pm8150_l5`（=L5A 0.88V）、`vdda-pll-supply = pm8150l_l3`（=L3C 1.2V），与现有 DTS 一致。
- pstore 说明：原厂 4.14 的 `/sys/fs/pstore/console-ramoops-0` 实际承载 panic/关机 dump 记录（含 "Shutdown#1 Part1" 头）；本次 6.18 未 panic 故无 6.18 记录。下一次若需强制 panic，可用 `init=/fstab.qcom rdinit=/fstab.qcom`（文件存在但不可执行 → `Requested init failed` → panic）替代 `/nonexistent` 路径。

## 4. 验证状态

- 本地：YAML/DTS 静态检查、`scripts/verify_kernel_tree.sh`（规则 19/20 不本地编译）。
- CI：推送后构建 + `dtbs_check`（新增 `reset-gpios`）+ 配置断言。
- 真机：下次用正常（非 panic）镜像 + `console=ttyGS0` 实时抓串口，验证 UFS link startup、root 挂载与 first-stage init 进展。
