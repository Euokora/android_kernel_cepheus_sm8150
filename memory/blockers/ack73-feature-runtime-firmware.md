# 7.3 硬件功能运行时阻塞：固件时序与 Android 用户态栈

- 日期：2026-12-27
- 状态：阻塞（内核驱动/DT/模块打包已做，真机功能待解）
- 关联：`docs/modules/batch1-peripherals.md`、`memory/decisions/2026-12-27-phase4-bringup-batch1.md`

## 1. 固件在 first-stage init / kernel init 阶段不可用

- 设备为 A-only 旧分区布局，boot ramdisk 即 first-stage initramfs；`/vendor`、`/system` 在 first-stage init 之后才挂载。
- AnyKernel3 注入的 `/lib/modules/modules.load` 由 first-stage init 加载，此时 `/vendor/firmware_mnt/image` 尚不可访问；内核默认 `request_firmware()` 只在 `/lib/firmware` 等路径查找。
- 受影响模块：
  - `hci_uart`（hci_qca / WCN3998）：探测/初始化时请求蓝牙固件；固件缺失则 probe 失败，后续不会自动重试。
  - `ath10k_snoc`（WCN3990）：probe 时请求 ath10k 固件（`qcom/WCN3990/...`）；缺失则 probe 失败。
  - 后续若启用 `remoteproc_adsp/cdsp/mpss`、`msm/adreno`（zap shader），同样在 kernel init/probe 阶段需要固件。
- 候选解法（需用户决策）：
  1. 把所需固件文件（及 `board-2.bin`、`firmware-5.bin`、`crnv21.bin` 等）放入 boot ramdisk `/lib/firmware/...`（注意体积与二进制分发许可）；
  2. AnyKernel3 刷机时从 ROM 的 `/vendor`（恢复模式需已挂载）复制对应固件到 ramdisk；
  3. 调整模块注入时机/机制，让这些模块在 `/vendor` 挂载后再加载（需要修改 ramdisk init 或借助 vendor 分区，超出当前“只改 boot”范围）。

## 2. Android 用户态 HAL / 框架兼容性

- WiFi：4.14 ROM 的 Wi-Fi HAL 走 vendor `qcacld` 驱动（`/vendor/lib/modules` + `wlan.ko`）；上游 `ath10k`/`cfg80211`/`mac80211` 是 nl80211 标准栈，HAL 与 `wpa_supplicant` 配置未必匹配，且固件格式不同。内核侧启用不代表 Android Wi-Fi 可用。
- 蓝牙：ROM 的蓝牙 HAL 依赖 vendor BT 驱动导出接口（`/dev/ttyHS0` 由 hci_qca 提供，但用户态期望的固件/初始化流程可能不同）；同样需 ROM 移植阶段适配。
- NFC：4.14 使用 `qcom,nq-nci`，上游为 `nxp,nci` 标准 NCI 字符设备；ROM 的 NXP NFC HAL 使用的设备节点/ioctl 可能不同，需 ROM 移植阶段确认。
- LED（flash/LPG）与按键走标准 sysfs/input 子系统，与 Android 框架兼容性最好，可直接在按键事件、LED 类设备中验证。

## 3. 待确认

- 真机刷入批次 1 产物后，通过 `ttyGS0` 日志确认：`gpio-keys`/`pm8941-pwrkey` 注册成功、`leds-qcom-flash`/`leds-qcom-lpg` probe 成功、`nxp-nci` probe 成功、`hci_uart`/`ath10k_snoc` 是否正常加载及失败原因（预期为固件 -ENOENT）。
- 按键节点是否与 ROM 按键布局冲突（`KEY_HOMEPAGE` 为 AI 键占位）。
