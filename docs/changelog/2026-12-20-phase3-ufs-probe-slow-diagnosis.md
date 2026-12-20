# 2026-12-20 阶段 3：UFS power-domain 修复生效 + 新阻断点定位（first-stage mount 超时）

## 真机诊断 #4（镜像 `5c136b5be`，2026-12-20 16:45–16:50）

按用户要求，本次诊断后刷回原厂 boot/dtbo（不再真机实测），设备已恢复原 4.14.357。串口日志：`E:/Cepheus/artifacts/serial-live-20261220-164533.log`（69KB，780 行，串口脚本修复后不再丢失整段日志）。

### 进展（相对上一轮）

1. **UFS power-domain 修复生效**：本次日志**不再有** `link startup failed`；出现 `Fixed dependency cycle(s) ufshc<->phy`（fw_devlink 正常解析）。`power-domains = <&gcc UFS_PHY_GDSC>` 是正确的根因修复。
2. **显示驱动有迹象**：日志中 `display-subsystem`/`dsi`/`panel@0` 进入 probe（dependency cycle 解析）；用户肉眼确认屏幕有显示迹象 → `DRM_CLIENT_LOG` + EA8076 panel 节点已在工作（完整效果待下次真机验证）。

### 新阻断点

init first-stage mount 仍失败，但原因改变：

```
init: [libfstab] ReadFstabFromDt(): failed to read fstab from dt
init: realpath failed: /dev/block/by-name/system: No such file or directory
init: Failed to create devices required for first stage mount
init: InitFatalReboot: signal 6   → 循环重启
```

时间线（关键）：

- 2.9s：UFS/display 的 dependency cycle 解析
- 2.944s：GPU clock critical-branch WARN（gcc_gpu_memnoc_gfx_clk / gcc_gpu_snoc_dvm_gfx_clk status stuck at 'off'，非主链路）
- 2.945s → 9.4s：约 29KB 日志被 g_serial 8KB 控制台回放缓冲丢弃（`[missed 28957 bytes]`）
- 9.42s：`Run /init`
- 9.6s：`sd 0:0:0:0: [sda]` 才出现（在 InitFatalReboot 之后）

**结论**：UFS 存储探测完成得太晚（约 9 秒），而 Android first-stage mount 的 `/dev/block/by-name/*` 等待是 10 秒硬上限（`Wait for partitions returned after 10007ms` 的前兆）；分区 `sdaN` 与 by-name 符号链接在 init 超时前未就绪。原厂 4.14 的 UFS 初始化明显更快，能在 10 秒内完成。

注：`/dev/block/by-name/system` 在原厂系统指向 `sde54`（多 LUN UFS），metadata 在 `sda19`。ramdisk 根有 `fstab.qcom`，`ReadFstabFromDt()` 失败是正常回退（init 先试 DT fstab），不是根因。

### 离线改进（本次）

- `drivers/usb/gadget/function/u_serial.c`：`GS_CONSOLE_BUF_SIZE` 从 8192 提升到 `128 * 1024`。g_serial console 在 UDC 绑定后（约数秒）才注册，靠 `CON_PRINTBUFFER` 回放此前 printk；8KB 缓冲会在 PC 打开串口前静默丢弃早期日志（正是本次丢失的 UFS probe 窗口）。128KB 可保留完整早期窗口，下次真机可直接看到 UFS probe 全过程。仅增大 kfifo，不改逻辑，低风险。

### 下一步（下次真机验证，用户暂缓）

1. 用带 128KB 缓冲的新内核刷机，预开 COM3 抓完整早期日志，确认 UFS probe 为何耗时约 9 秒（是否 link startup 重试、ICC/GDSC 等待、ICE 初始化阻塞）。
2. 根据完整日志针对性修 UFS probe 慢的根因（可能需要 UFSHCD_QUIRK、ICC/BW 配置或调整 link startup 重试）。
3. UFS 就绪后再验证 first-stage mount → super 分区 → first-stage init → 屏幕 DRM 启动日志。

## 验证状态

- 本地静态检查：`git diff --check` 通过、LF 行尾、宏定义正确。未本地编译（规则 19/20）。
- 未推送：本次按用户要求不刷机实测；改动本地暂存，待下次真机验证时随修复一起推送。
