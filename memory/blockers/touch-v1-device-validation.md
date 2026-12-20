# 阻塞：触控模块 v1 真机验证与固件初始化风险

- 日期：2026-12-20
- 状态：**等待 CI 结果 / 真机反馈**（v1 已写入，未真机验证）

## 已完成

- `docs/modules/touch.md` DT 节点草案经用户确认后写入：`ack-6.18/arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`（`touchscreen@49`、`vreg_touch_vddio`、PM8150L LDO1、pinctrl、`qupv3_id_2`/`i2c17`）与自写 binding `st,fts.yaml`。
- 驱动 v1：`vendor_modules/cepheus_touch/cepheus_touch.c`（10 点 MT、threaded IRQ、不断电 suspend + 双击手势 `KEY_WAKEUP` 唤醒）。CI 步骤已加入该模块的构建、KMI 检查与 vendor ramdisk 打包。
- 用户裁决：挂起期间不断电（参照 4.14 低功耗手势扫描 + IRQ wake）；固件加载“看着办”→ v1 不加载固件。

## 待验证（阻塞后续判定）

1. CI 结果（推送后）：`dtbs_check` 是否接受新节点/新 binding；`cepheus_touch.ko` 是否编译通过且全部未定义符号在 KMI 中。
2. 真机（用户刷机/反馈）：
   - `dmesg` 是否出现 `FTS521 system info: ...` 与 `FTS521 touchscreen ready: 1080x2340, 10 contacts, wake gesture enabled`；
   - 触摸是否工作、是否支持 ≥10 点；
   - 关屏 → 亮屏后触摸是否立即可用；双击手势是否上报 `KEY_WAKEUP` 并点亮屏幕；
   - suspend/resume 多次循环是否出现 `resume completion timed out` / `controller re-initialization failed` / `controller error event`。

## 风险 / 可能需要用户决策

- **无固件初始化**：4.14 参考驱动在 probe 读取 System Info 后还会做 CRC 检查（`fts_crc_check`），并在检测到 CX/panel CRC 错误事件时从固件文件恢复初始化数据；v1 省略该流程。若真机在 reset 后持续报 `0xf3 0xa0/0xa1/a5/a6` 等错误事件或无法进入 sensing，则需要加入 `firmware-name = "st_fts_f1.ftb"` 与固件读取/初始化流程——需要用户确认固件放置位置（`/vendor/firmware` 在 first-stage probe 时未挂载；或放入 vendor_boot ramdisk 的 `/lib/firmware`）与许可/再分发边界。
- **I2C 在 suspend 窗口**：采用 4.14 模式的有界等待（`resume_done` 500 ms）；若真机报 resume 超时或唤醒手势丢失，需按规则 7 停并分析（可能需改为在 resume 回调中处理事件或调整完成量时序）。
- **双击唤醒的系统策略**：驱动在 `wakeup-source` 下 suspend 时始终进入手势模式并上报 `KEY_WAKEUP`；是否点亮屏幕取决于 Android 输入策略（Generic.kl `WAKEUP` 映射与系统“双击唤醒”设置）。如不需手势可去掉 DT `wakeup-source`（suspend 将停止 sensing 并保持供电）。

## CI 结果更新（2026-12-20）

- run `50560959092`（commit `bebec2e22`）全绿：`dtbs_check`（新节点 + `st,fts.yaml`）、`cepheus_touch.ko` 编译、KMI 符号检查、vendor ramdisk（`cepheus_dummy.ko`+`cepheus_touch.ko`+`modules.load`）与 artifacts 均通过/完成。
- 剩余验证项仅为真机（见上文“待验证 2”与“风险”）；若真机探测/触摸/唤醒失败，请提供 `dmesg` 日志，按规则 7 失败即停分析。

## 补充（2026-12-20，boot 卡刷包与 I2C 依赖修复）

- 发现并修复运行依赖缺口：gki_defconfig 未启用 I2C GENI，且 i2c17 需 GPI DMA 通道（QUPv3 FIFO 禁用）；`cepheus.config` 新增 `CONFIG_I2C=y`、`CONFIG_I2C_QCOM_GENI=y`、`CONFIG_QCOM_GPI_DMA=y`，board DTS 启用 `&gpi_dma2`。此前 CI 只覆盖编译与 KMI，未覆盖该依赖。
- 新增 AnyKernel3 卡刷包（boot 分区 header v2，无 init_boot/vendor_boot），将 `cepheus_touch.ko` 注入 boot ramdisk `/lib/modules/modules.load`；原 vendor_boot 风格 cpio 产物移除。验证项见 `memory/blockers/boot-image-validation.md`，仍需推送触发 CI 与真机验证。
