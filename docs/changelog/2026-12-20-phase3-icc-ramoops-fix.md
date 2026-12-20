# 阶段 3：修复 ICC 缺失导致的探测阻塞 + ramoops 布局对齐原厂

- 日期：2026-12-20
- 关联提交：本提交（推送后由 Actions 触发 CI）
- 真机背景：首次刷入 6.18.39（header v0 重打包 + 追加 DTB）并擦除 dtbo 后卡开机第一屏、USB 无任何枚举；已用 boot/dtbo 原始备份恢复原 4.14.357-XTurbo。

## 1. 根因（静态定位）

1. **`CONFIG_INTERCONNECT_QCOM_SM8150` 未启用（关键）**
   - `gki_defconfig` 只有 `CONFIG_INTERCONNECT=y`、`CONFIG_INTERCONNECT_QCOM=y`，没有 SM8150 NoC 驱动。
   - `sm8150.dtsi` 中 `usb_1`、`ufs_mem_hc`、`gpi_dma2`、`crypto` 等节点带 `interconnects` 属性；`of_icc_get()` 在属性存在但 provider 未注册时返回 `-EPROBE_DEFER`。
   - 结果：`dwc3-qcom`（`usb-ddr`/`apps-usb`）、`ufs-qcom`（`ufs-ddr`/`cpu-ufs`）等探测永久 defer。USB UDC 不注册 → `g_serial` 无法绑定 → PC 看不到 CDC ACM 串口；UFS 不探测 → first-stage init 无法挂载 super。内核可能仍在运行，但表现为黑屏（无显示驱动）+ 无 USB。
2. **ramoops 布局与原厂不一致，导致拿不到 6.18 日志**
   - 原厂 4.14 DTB：`record-size=0x200000`、`pmsg-size=0x200000`、`ecc-size=0x10`、`max-reason=4`，无 `console-size`。
   - 我们此前：`console-size=0x400000`、`pmsg-size=0x200000`，无 `record-size`/ecc。
   - 原厂 pstore 只按自己的布局（dump 区 + pmsg 区）解析，因此 6.18 写入 console 区的日志在原系统 `/sys/fs/pstore` 看不到（只有 `pmsg-ramoops-0`）。
   - 两内核在 `console-size=ftrace-size=0` 时区顺序一致（dmesg 区在前、pmsg 区在后），因此对齐布局后，6.18 panic 写入的 dmesg 记录可被 4.14 原系统读取为 `/sys/fs/pstore/dmesg-ramoops-*`。

## 2. 修改

- `device/xiaomi/cepheus/cepheus.config`：新增 `CONFIG_INTERCONNECT_QCOM_SM8150=y`（自动选中 `INTERCONNECT_QCOM_RPMH`、`INTERCONNECT_QCOM_BCM_VOTER`）。
- `.github/workflows/build-gki.yml`：配置断言新增 `INTERCONNECT_QCOM_SM8150`、`INTERCONNECT_QCOM_RPMH`。
- `ack-6.18/arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`：`ramoops@a1600000` 改为与原厂一致的 `record-size=0x200000`、`pmsg-size=0x200000`、`ecc-size=0x10`、`max-reason=4`，移除 `console-size`。

## 3. 诊断方法（下一次真机验证）

- 常规镜像：flash 后应先看到 USB CDC ACM（`g_serial`），PC 打开 COM/`/dev/ttyACM*` 即见 `dwc3`/`typec`/`ufs` 日志。
- 若仍无 USB：用同一 Image/DTB 重打包一个 cmdline 追加 `rdinit=/nonexistent` 的**诊断镜像**，使内核完成全部驱动探测后在 `No working init found` 处 panic，kmsg_dump 将完整 dmesg 写入 ramoops；恢复原 boot 后启动原 4.14 系统，读取 `/sys/fs/pstore/dmesg-ramoops-0`（root）即可定位剩余失败驱动。
- 之后必须恢复原 boot/dtbo 备份（备份位于 `E:/Cepheus/artifacts/`）。

## 4. 验证状态

- 本地：YAML 解析、DTS 静态检查、`scripts/verify_kernel_tree.sh`（规则 19/20 不做本地完整编译）。
- CI：推送后由 Actions 验证 `dtbs_check`、ICC 编译入内核、KMI 检查与打包。
- 真机：待 CI 产物下载后按第 3 节执行。
