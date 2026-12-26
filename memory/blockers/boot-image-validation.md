# 阻塞/待验证：cepheus boot 卡刷包与最小启动

- 日期：2026-12-20
- 状态：**等待推送触发 CI → 真机验证**（本轮未推送）
- 关联：`docs/changelog/2026-12-20-phase3-boot-packaging.md`、`packaging/anykernel3/README.md`、`memory/decisions/2026-12-20-cepheus-legacy-boot-packaging.md`

## 待 CI 验证（推送后）

1. 配置断言 `CONFIG_I2C=y`、`CONFIG_I2C_QCOM_GENI=y`、`CONFIG_QCOM_GPI_DMA=y` 通过；`dtbs_check` 接受 `&gpi_dma2` 启用。
2. `Package AnyKernel3 flashable zip` 步骤成功：`dist/cepheus-AnyKernel3-<KVER>.zip` 生成，成员齐全，`Image`/`dtb` 与构建产物一致；`update-binary`/`magiskboot`/`busybox` 在 git 中保持可执行位。
3. artifact 中不再有 `vendor-ramdisk-modules-*.cpio.gz`，包含新的 AnyKernel3 zip。

## 待真机验证（失败即停，保留日志）

1. recovery（TWRP/Lineage）刷入 `cepheus-AnyKernel3-<KVER>.zip`：能 dump boot、解析 header v2 + DTB + LZ4 ramdisk、重打包成功、大小不超过原 boot.img/分区（若报 `New image larger than target partition` 或 `Splitting image failed`，返回完整 recovery 日志）。
2. 首次启动：UFS/ICE 探测、regulator/pinctrl/clock/SMMU 探测；内核是否到 first-stage init；若启动失败，提供 UART/pstore/ramoops 日志或至少 fastboot `dmesg`?（见下）。
3. 现有 ROM 的 dtbo overlay 与自写 DTB 是否兼容；若出现 dtbo/overlay 相关启动失败，记录并评估空 dtbo 或替换 dtbo 方案。
4. 触控模块是否被 first-stage init 从 boot ramdisk `/lib/modules/modules.load` 加载并 probe；若未加载，待 USB/adb 可用后手动 `insmod cepheus_touch.ko` 并取 `dmesg`。

## 最小启动缺口（尚未实现）

- 显示：`CONFIG_DRM_MSM` 未启用，无 EA8076 panel 驱动/节点，无画面输出。
- USB/ADB：`USB_DWC3_QCOM`、`PHY_QCOM_QMP_USB`、PM8150B Type-C 等未启用，无 USB 板级 DT/节点，无 adb/日志通道；UART2 已设 console 但未配置 UART2 pinctrl，是否可用未确认。
- 充电/电池：无 PM8150B charger/FG 驱动；系统可能无法正常充电管理/电量显示。
- 其他：WiFi/BT、传感器、音频、NFC、Modem/IPA、摄像头、指纹未实现；ROM vendor 分区内 4.14 内核模块不能加载到 6.18。

## 建议下一步（待用户确认优先级）

1. 先推送当前提交验证 CI 产出卡刷包，并做一次真机 boot-only 尝试（只替换 boot，可随时 fastboot 回刷原 boot.img）。
2. 若需可观测的最小启动：优先补 USB/ADB（dwc3-qcom + QMP USB PHY + PM8150B Type-C + DT/配置）或 UART2 pinctrl + ramoops；再补显示（EA8076 panel + DRM MSM）。

## 补充（2026-12-20 12:xx）：USB 串口调试通道

- 新增 USB 2.0 gadget + HS PHY + PM8150B Type-C + SPMI/regmap/vbus 配置和 DT，`g_serial`（CDC ACM）+ `U_SERIAL_CONSOLE`，AK3 `patch_cmdline` 追加 `console=ttyGS0`，用于无显示/adb 时读取内核日志。详见 `docs/modules/usb-debug.md`、`memory/blockers/usb-serial-debug-validation.md`。
- 仍待推送触发 CI 与真机验证；`g_serial` 占用 UDC，后续系统启动后需切换/关闭才能用 configfs adb。

## 真机结果（2026-12-20 13:20–13:31）

- 将 6.18.39 Image（header v0 重打包，追加 DTB）刷入 boot 并 `fastboot erase dtbo` 后，设备卡在开机第一屏，USB 无 fastboot/串口/adb 枚举。
- 已用原始备份恢复：`fastboot flash boot boot-backup-cepheus-555cdc25685d.img`、`fastboot flash dtbo dtbo-backup-cepheus.img`，设备已正常回到原 4.14.357-XTurbo。恢复成功。
- 待查：卡第一屏的可能原因（header v0 + appended DTB 解析、ATF/secure boot 校验、或内核 early hang 未到 console）。后续调试前先保留串口/pstore 抓取手段。

## 静态根因与修复（2026-12-20 13:45，推送前）

- **根因 1**：`CONFIG_INTERCONNECT_QCOM_SM8150` 缺失。`sm8150.dtsi` 的 `usb_1`/`ufs_mem_hc`/`gpi_dma2`/`crypto` 带 `interconnects`，在 `CONFIG_INTERCONNECT=y` 但无 provider 时 `of_icc_get()` 返回 `-EPROBE_DEFER`：`dwc3-qcom`、`ufs-qcom` 永久 defer → 无 UDC/g_serial → PC 无 USB 枚举；无 UFS → init 无法挂载 super；无显示驱动 → 画面停在第一屏。已加 `CONFIG_INTERCONNECT_QCOM_SM8150=y` 与 workflow 断言。
- **根因 2**：ramoops 布局（console-size=4M/pmsg=2M）与原厂（record=2M/pmsg=2M/ecc=0x10/max-reason=4，无 console）不同，原厂 pstore 无法读取 6.18 日志。已改为与原厂完全一致，使 6.18 panic dump 可经原系统 `/sys/fs/pstore/dmesg-ramoops-*` 读回（两内核区顺序在无 console/ftrace 时一致）。
- 待办：推送 CI；下载新 artifact 后用 `rdinit=/nonexistent` 诊断镜像重试真机，读取 pstore dump 定位剩余 defer/失败驱动，再恢复正常启动镜像。

## 真机诊断 #2（2026-12-20 14:38–14:52，ad46600b9d80）

- **USB 串口成功**：g_serial CDC ACM 枚举为 COM3，`ttyGS0` 控制台可读；ICC 修复后 dwc3/g_serial/Type-C（pmic@2:typec@1500）均工作。日志见 `E:/Cepheus/artifacts/serial-live-20261220-144853.log`。
- **新发现 1**：`qcom-smem` defer（`failed to retrieve hwlock`，-517），因缺 `CONFIG_HWSPINLOCK_QCOM`。已加 `CONFIG_HWSPINLOCK_QCOM=y` + workflow 断言。
- **新发现 2（启动阻断）**：`ufshcd-qcom 1d84000.ufshc: link startup failed 1`（-EIO）。原厂 DTB pinctrl 含 `ufs_dev_reset_assert/deassert`（`ufs_reset` = TLMM 175）且 MTP/HDK 均用 `reset-gpios = <&tlmm 175 GPIO_ACTIVE_LOW>`；我们 `&ufs_mem_hc` 缺 reset-gpios。已补。
- **诊断方法教训**：`rdinit=/nonexistent` 不会 panic，而是转入 `Waiting for root device PARTUUID=...` 停住；如需 panic dump 用 `rdinit=/fstab.qcom init=/fstab.qcom`（存在但不可执行）。`initcall_debug` 会产生大量日志导致 8KB g_serial 控制台缓冲溢出丢日志，后续抓日志不加。
- 其他：`adreno_smmu`（2ca0000，GPU）超时 -110（非主链路）；gcc probe 期有 critical branch clock stuck-off WARN；原厂 4.14 `/sys/fs/pstore/console-ramoops-0` 为关机 dump 记录（"Shutdown#1 Part1"），本次 6.18 未 panic 无记录。
- 设备已恢复原厂 boot/dtbo 并回到原 4.14.357-XTurbo（adb 在线）。下一步：推送本修复构建后，用正常启动镜像（保留 `console=ttyGS0`）预开 COM3 抓日志，验证 UFS→root→first-stage init。
- **诊断 #2 结束（14:59）**：fastboot 检测到设备（14:57），已回刷原厂 boot/dtbo 备份并重启，ADB 恢复在线（原 4.14 系统）。等待 commit 9ce936ed2 的 CI（run 50593757581）产物做下一轮真机验证。
- **CI run 50593757581（9ce936ed2：UFS reset-gpios + HWSPINLOCK_QCOM）完成且 success**，artifact `kernel-6.18.39-Euokora-9ce936ed2ff7`（78.7 MiB）已开始下载到 `E:/Cepheus/artifacts/kernel-9ce936ed2`；待制作正常启动镜像（仅加 `console=ttyGS0 ignore_loglevel loglevel=8`，不加 `rdinit/initcall_debug`）并预开 COM3 抓 `ttyGS0` 实时日志，验证 UFS link startup/root。

## 真机诊断 #3（2026-12-20 15:50–15:54，9ce936ed2 正常启动镜像）

- 刷入 9ce936ed2 正常启动镜像（仅 console=ttyGS0 ignore_loglevel loglevel=8，无诊断参数）后，**UFS 仍 `link startup failed 1`**（UIC command error=1），`ufshcd_pltfrm_init() failed -5`，init first-stage mount 找不到 metadata/system/vbmeta → `InitFatalReboot: signal 6` → 循环重启。reset-gpio（TLMM175）不是根因。
- 串口日志：`E:/Cepheus/artifacts/serial-live-20261220-155008.log`。注意 loglevel=8 使 8KB g_serial 控制台缓冲丢失约 50KB 早期日志（含 UFS 初始化细节），后续改用默认 loglevel。
- **根因定位（对比 qaz6750 linux-xiaomi-6.18.y 真机验证 DTS）**：
  1. 本地 `sm8150.dtsi` 的 `ufs_mem_hc` **缺 `power-domains = <&gcc UFS_PHY_GDSC>`**（qaz 有）。UFS 控制器 GDSC 未打开 → PHY link startup 失败。已补。
  2. 我们在 board DTS 手动加的 `reset-gpios`/`vcc`/`vccq`/`vccq2`/`vdda-phy`/`vdda-pll` supply 与 qaz 成功配置不符；`ufshcd_populate_vreg()` 对缺失 supply 按 always-on 处理，移除安全。已简化 board UFS 覆盖为仅 `status="okay"`。
- 设备已通过 fastboot 回刷原厂 boot/dtbo 恢复（原 4.14.357，adb 在线）。待推送新构建验证。

## 真机诊断 #4（2026-12-20 16:45–16:50，5c136b5be：UFS power-domain 修复 + display）

- 用户要求：本次刷回原备份、不再真机实测（用户要用设备），先离线修复。设备已通过 fastboot 回刷原厂 boot/dtbo 恢复（4.14.357，adb 在线）。
- **进展 1（UFS power-domain 修复生效）**：本次日志**不再有** `link startup failed`；出现 `Fixed dependency cycle(s) ufshc<->phy`（fw_devlink 正常解析），说明 UFS 控制器/iphy probe 通过了。`power-domains=<&gcc UFS_PHY_GDSC>` 是正确修复。
- **进展 2（屏幕驱动有迹象）**：日志有 display-subsystem/dsi/panel@0 的 dependency cycle 解析；用户肉眼确认屏幕有显示迹象 → DRM_CLIENT_LOG + EA8076 panel 节点已在工作（待完整验证）。
- **新阻断点**：init first-stage mount 仍失败，但原因变了：
  - `init: [libfstab] ReadFstabFromDt(): failed to read fstab from dt`
  - `init: realpath failed: /dev/block/by-name/system: No such file or directory`
  - `init: Failed to create devices required for first stage mount` → `InitFatalReboot: signal 6` → 循环重启
  - 关键时间线：内核 2.9s 处理 dependency cycle，`Freeing unused kernel memory` 在 9.4s，`Run /init` 在 9.42s，`sd 0:0:0:0: [sda]` 直到 9.6s（InitFatalReboot 之后）才出现。即 **UFS 存储探测慢（约 9 秒），分区 sdaN / by-name 符号链接在 init 10 秒超时前未就绪**。
  - 中间约 29KB 关键 UFS probe 日志被 g_serial 8KB 控制台缓冲丢失（`[missed 28957 bytes]`），无法确认 UFS 是否有重试/超时。
- 日志：`E:/Cepheus/artifacts/serial-live-20261220-164533.log`（69KB，780 行）。
- 下一步离线方向（待下次真机验证）：
  1. 排查 UFS probe 为何慢（9s）：检查是否有 link startup 重试（DME_LINKSTARTUP 超时重试）、ICC/时钟/GDSC 依赖；可用 `initcall_debug` 但会放大日志（改用 pstore 或提高 g_serial 缓冲）。
  2. Android first-stage mount 依赖 `ro.boot.boot_devices=soc/1d84000.ufshc`（cmdline 已有），ueventd 需为 UFS 分区生成 by-name；确认 ramdisk 的 fstab 与 ueventd.rc 是否在（ROM ramdisk 保留，应存在）。
  3. 可考虑延长 init 分区等待（临时 `ro.init.fstab` 或 init 的 `timeout`），但根因是 UFS 慢，优先修 UFS。

## 诊断修正（2026-12-20 17:xx，离线复核串口日志，未改代码）

- **旧根因判断证据不足**：此前认定「UFS link startup 重试导致探测慢约 9s，by-name 在 init 10s 超时前未就绪」。离线逐行复核 `serial-live-20261220-164533.log` 发现：
  - 9.616s 那条 `sd 0:0:0:0: [sda] Synchronizing SCSI cache` 出现在 `InitFatalReboot` 之后、紧邻 `reboot: Restarting system`，是**重启流程**的日志，不是首次 probe 完成时间。
  - 第二次启动（更完整）中 `sd 0:0:0:3: [sdd] Attached SCSI disk` 在 **6.877s**，`Run /init` 在 6.889s，分区已先于 init 就绪。
  - `realpath failed: /dev/block/by-name/system` 在 7.02s，距 init 启动仅 **0.14s**，并非「等 10s 超时」。
- **真正卡点**：0.129s → 6.838s 之间有 `[missed 44313 bytes]`，6.7 秒内 8KB g_serial 控制台缓冲溢出，UFS/ICE/regulator/clock 的关键初始化日志全部丢失。by-name 符号链接的建立依赖这段初始化；根因无法从现有日志静态确定。
- **静态已排除**：DM/动态分区配置齐全（`CONFIG_BLK_DEV_DM=y`、`DM_CRYPT`、`DM_USER`、`DM_VERITY`），GPT 解析正常（`CONFIG_EFI_PARTITION=y`，sdd1–sdd5 已生成），ramdisk 的 `fstab.qcom` 与 `by-name` 逻辑完整（首项 `/dev/block/by-name/metadata`，super 由 `androidboot.super_partition=system` 指定）。cmdline `androidboot.boot_devices=soc/1d84000.ufshc` 正确。
- **下一步依赖**：根因定位必须先拿到完整日志。commit `243905415` 已把 g_serial 缓冲从 8KB 提到 128KiB，正是为此；下次真机启动应能覆盖这段 6.7s。按规则 7（失败即停、不盲改），本阶段不在根因未明时改 UFS/ICE 逻辑。
