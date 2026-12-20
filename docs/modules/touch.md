# 模块：触控（ST FTS521 / FingerTipS）

- 日期：2026-12-20
- 状态：**阶段 3 已实现（v1，CI 已通过）；I2C/GPI DMA 依赖修复与卡刷包封装待 CI / 真机验证**
- 模块产物：`vendor_modules/cepheus_touch/cepheus_touch.ko`（外部 vendor 模块；KMI 符号清单见 `docs/kmi-used-symbols.md`）
- 源码：`vendor_modules/cepheus_touch/cepheus_touch.c`、`Kbuild`/`Makefile`
- DT：`ack-6.18/arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`（`&i2c17` → `touchscreen@49`）+ 新 binding `ack-6.18/Documentation/devicetree/bindings/input/touchscreen/st,fts.yaml`
- 事实来源：
  - `docs/hardware-facts.md` §1、§2.1、§4、§6（4.14 downstream overlay、Windows 驱动仓库、qaz6750 主线移植交叉验证）
  - 参考只读（不复制代码）：
    - `https://github.com/qaz6750/linux-downstream` 分支 `linux-xiaomi-6.18.y`：
      `arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`（`fts@49` 节点、`vreg_touch_vddio`、`vreg_l1c_1p8`、pinctrl）
      `drivers/input/touchscreen/fts_521/{fts.c,fts.h,fts_lib/ftsHardware.h,fts_lib/ftsSoftware.h,fts_lib/ftsIO.c,fts_lib/ftsCore.c,fts_lib/ftsGesture.c,...}`
    - `https://github.com/LineageOS/android_kernel_xiaomi_sm8150` 分支 `lineage-22.2`（4.14）：
      `drivers/input/touchscreen/xiaomi/fts_521/fts.c`（PM/手势/唤醒逻辑）、`arch/arm64/boot/dts/qcom/xiaomi/overlay/cepheus/cepheus-sm8150.dtsi`
    - `memory/discoveries/fts521-protocol.md`、`memory/discoveries/qaz6750-mainline-cepheus.md`、`memory/discoveries/windows-touch-driver-limitations.md`

## 1. 硬件事实

| 项目 | 值 | 来源 |
|---|---|---|
| 控制器 | STMicroelectronics FingerTipS FTS521（FTM5 代，chip ID `0x3639`） | 参考 `ftsHardware.h` `DCHIP_ID_0/1` |
| 总线 / 地址 | I2C，`i2c17`（QUPv3 SE17，基址 `0xc80000`，`qupv3_id_2` 下），7-bit 地址 `0x49`，400 kHz | 4.14 overlay、`sm8150.dtsi` i2c17、参考 `I2C_SAD 0x49` |
| 中断 | TLMM GPIO 122，低电平触发 + oneshot（4.14 `interrupts = <122 0x2008>`） | 4.14 overlay、qaz cepheus DTS |
| 复位 | TLMM GPIO 12，低有效：拉低 10 ms 后拉高释放 | 参考 `fts_set_gpio()` / `fts_system_reset()`；qaz pinctrl `ts_reset_suspend` output-low |
| 供电 | `vdd` = 固定 regulator（GPIO 84 使能，高有效，startup-delay 4000 µs，`regulator-boot-on`，1.8 V）；`avdd` = PM8150L LDO1（`vreg_l1c_1p8`，1.8 V，`vdd-l1-l8-supply = <&vreg_s4a_1p8>`） | qaz cepheus DTS、4.14 overlay、`sm8150-mtp.dts` LDO1 |
| 触点数 | 硬件/参考驱动上限 **10**（`TOUCH_ID_MAX 10`，10 个 input slot） | 参考 `fts.h`、`fts.c` `input_mt_init_slots(..., TOUCH_ID_MAX, INPUT_MT_DIRECT)` |
| 坐标 | X `0..1080`，Y `0..2340`（事件中 X/Y 打包为 12 bit） | 4.14 `fts,x-max/y-max`、参考事件解析 |
| 其它能力 | `ABS_MT_TOUCH_MAJOR`/`ABS_MT_TOUCH_MINOR`/`ABS_MT_DISTANCE`；参考驱动另有按键/手势/FOD/proc/sysfs 等厂商扩展 | 参考 `fts.c` probe 与事件 handler |
| 固件 | `st_fts_f1.ftb`（FTB 头 64 字节，signature `0xAA55AA55`；芯片带 flash，0xF7/0xFA 命令访问；参考驱动 probe 期 `flashProcedure` 已注释，不刷写） | 4.14 overlay `fts,default-fw-name`、参考 `ftsHardware.h` / `ftsFlash.c` |
| Windows 现状 | 可用，但仅 2 点、关屏断电后失效（缺陷，不可照搬协议/PM） | `docs/hardware-facts.md`、`memory/discoveries/windows-touch-driver-limitations.md` |

## 2. 协议事实（只读提取，重写实现按 6.18 模型）

1. **I2C 帧**：单条 `i2c_msg` 写；写后读 = 2 条 `i2c_msg`（写命令+地址，读数据，重复起始）。重试上限 3、间隔 2 ms；chunk 上限 1024 字节。
2. **命令/地址**：`0xA0` scan mode（`{0xA0, mode[, settings]}`；LOW_POWER 为 2 字节、ACTIVE 为 3 字节）；`0xA2` feature（`{0xA2, feat, settings...}`）；`0xA4` system command；`0xA6` framebuffer 读（`{0xA6, addr16-be}` + 读）；`0x86` 读 FIFO。
3. **System Info**：host 命令 `{0xA4, 0x06(LOAD_DATA), 0x01}` 请求后读取 framebuffer 208 字节：`[0]=0xA5` 签名、`[1]=0x01` 数据 ID、`[10]/[14]` chip IDs、`[16]` fw version、`[20]` config version、`[80]/[82]` 面板分辨率（小端）。请求前读 4 字节 header，`count = hdr[2] | hdr[3]<<8`，请求后等待 count 变化（≤200 ms 有界）。
4. **复位**：reset 脚拉低 10 ms → 拉高；随后轮询 FIFO 等待 `EVT_ID_CONTROLLER_READY (0x03)`（≤100 ms，最多 3 次复位重试）。
5. **FIFO/事件**：事件 8 字节，深度 32。首次读 `0x86` 得到 8 字节，`event[7] & 0x1F` 为剩余事件数（≤31），再读 `remaining*8` 字节。
   - `event[0]`：`0x00` NOEVENT、`0x03` CONTROLLER_READY、`0x13` ENTER、`0x23` MOTION、`0x33` LEAVE、`0x43` STATUS_UPDATE、`0x53` USER_REPORT、`0xE3` DEBUG、`0xF3` ERROR。
   - `event[1]`：高半字节 `touchId`（0..9），低半字节 `touchType`（`0x01` finger / `0x02` glove / `0x03` stylus / `0x04` palm / `0x05` hover）。
   - `x = ((e[3] & 0x0F) << 8) | e[2]`；`y = (e[4] << 4) | ((e[3] & 0xF0) >> 4)`；MOTION 时 `area = (e[5] << 8) | e[6]`。
   - 手势：`e[0]=0x53`、`e[1]=0x02`、`e[2]=gesture id`；双击 `GEST_ID_DBLTAP=0x05`；手势掩码 4 字节，`byte[id/8] bit(id%8)`（双击 = `0x20 0x00 0x00 0x00`）。
6. **屏幕开关/挂起流程（4.14 `xiaomi/fts_521/fts.c`）**：
   - 息屏：禁中断 → `setScanMode(ACTIVE, 0x00)`；若启用 gesture 则 `setFeatures(GESTURE, mask)` + `setScanMode(LOW_POWER)` 并保持中断使能 → 释放所有触点；**不断电**（regulator 保持开启）。
   - 亮屏：禁中断 → `fts_system_reset()` → 释放触点 → 有源扫描（`setScanMode(ACTIVE, 0x01)`）→ 使能中断。
   - 系统 suspend：仅 `enable_irq_wake(irq)`（当 `device_may_wakeup && gesture_enabled`），`tp_pm_suspend=true`；resume：`disable_irq_wake`、清标志并完成完成量；中断在 suspend 窗口由 IRQ handler 调 `pm_stay_awake/pm_wakeup_event` 并排队 work，等待 resume 完成量后再读 FIFO。
   - 手势事件：`GEST_ID_DBLTAP` → `input_report_key(KEY_WAKEUP, 1/0)`（Android 侧映射 KEYCODE_WAKEUP 亮屏）。
   - 结论：触控在息屏/挂起期间**保持供电**，以低功耗手势扫描 + IRQ wake 支持双击点亮屏幕。

## 3. 已写入的 DT 节点与 binding（用户已确认）

### 3.1 board DTS（`ack-6.18/arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`）

- `/` 新增 `vreg_touch_vddio: regulator-touch-vddio`（`regulator-fixed`，1.8 V，`startup-delay-us = <4000>`，`enable-active-high`，`regulator-boot-on`，`gpios = <&tlmm 84 GPIO_ACTIVE_HIGH>`）。
- `&apps_rsc` → `regulators-1`（PM8150L）：新增 `vdd-l1-l8-supply = <&vreg_s4a_1p8>` 与 `vreg_l1c_1p8: ldo1`（1.8 V，`RPMH_REGULATOR_MODE_HPM`）。
- `&tlmm`：新增 `touchscreen_active`（gpio122/gpio12，pull-up，drive 8）、`touchscreen_int_sleep`（gpio122 输入 pull-down）、`touchscreen_reset_sleep`（gpio12 输出低）。
- `&qupv3_id_2`、`&gpi_dma2`（i2c17 的 tx/rx DMA 通道）、`&i2c17`（400 kHz）`status = "okay"`。
- 配置依赖（`device/xiaomi/cepheus/cepheus.config`）：`CONFIG_I2C=y`、`CONFIG_I2C_QCOM_GENI=y`、`CONFIG_QCOM_GPI_DMA=y`（QUPv3 的 FIFO 接口被禁用，GENI I2C probe 必须拿到 GPI DMA 通道，`gpi_dma2` 节点未启用时 i2c17 无法 probe → touch 无法 probe）。
- `&i2c17` → `touchscreen@49`：
  - `compatible = "st,fts"`；`reg = <0x49>`；
  - `interrupt-parent = <&tlmm>`；`interrupts = <122 IRQ_TYPE_LEVEL_LOW>`；
  - `reset-gpios = <&tlmm 12 GPIO_ACTIVE_LOW>`；
  - `vdd-supply = <&vreg_touch_vddio>`；`avdd-supply = <&vreg_l1c_1p8>`；
  - `pinctrl-names = "default", "sleep"`，`pinctrl-0 = <&touchscreen_active>`，`pinctrl-1 = <&touchscreen_int_sleep &touchscreen_reset_sleep>`；
  - `touchscreen-size-x = <1080>`；`touchscreen-size-y = <2340>`；`touchscreen-max-contact-count = <10>`；`wakeup-source`。
- `gpi_dma2` 保持 disabled（GENI I2C 在 FIFO 未禁用时使用 FIFO 模式，不需要 GPI DMA）。

### 3.2 新 binding（`Documentation/devicetree/bindings/input/touchscreen/st,fts.yaml`，自写）

- 引用 `touchscreen.yaml`；定义 `compatible: const st,fts`、`reg`、`interrupts`、`reset-gpios`、`vdd-supply`、`avdd-supply`、`touchscreen-max-contact-count`（uint32，1..10，默认 10）、`wakeup-source: true`；`unevaluatedProperties: false`；required 包含 reset-gpios、双路电源、size-x/y。
- 节点/绑定映射同步记录在 `docs/dt-bindings.md`。

## 4. 驱动实现（`vendor_modules/cepheus_touch/cepheus_touch.c`，v1）

### 4.1 结构

- `i2c_driver`（`.of_match_table = "st,fts"`，`.pm = pm_sleep_ptr(...)`，`module_i2c_driver()`，`MODULE_LICENSE("GPL")`）。
- `struct cepheus_touch`：`client`、`input`、`vdd`/`avdd`、`reset_gpio`、`lock`（mutex，串行化 I2C/模式切换）、`resume_done`（完成量）、`active_mask`、`max_x/max_y/max_contacts`、`fw_version/config_version`、`wakeup_enabled/wake_irq_enabled/system_suspended/reported`。全部资源来自 DT / `devm_*`，无全局状态、无静态 GPIO。

### 4.2 probe

1. `devm_kzalloc` 状态；`device_property_read_u32` 读取 `touchscreen-size-x/y`、可选 `touchscreen-max-contact-count`（校验 1..10）；`device_property_present("wakeup-source")`。
2. `devm_regulator_get("vdd"/"avdd")`、`devm_gpiod_get("reset", GPIOD_OUT_LOW)`（ACTIVE_LOW，初始释放态）。
3. `regulator_enable(vdd)` → `regulator_enable(avdd)`（失败逆序回滚）。
4. `devm_input_allocate_device`；`BTN_TOUCH`/`BTN_TOOL_FINGER`/（wakeup 时）`KEY_WAKEUP`；`ABS_MT_POSITION_X/Y`（0..size-1）、`ABS_MT_TOUCH_MAJOR`（0..2048）、`ABS_MT_TOUCH_MINOR`（0..1）、`ABS_MT_DISTANCE`（0..127）；`input_mt_init_slots(max_contacts, INPUT_MT_DIRECT)`。
5. `ts_start_controller`：复位脉冲 + 轮询 CONTROLLER_READY（3 次重试）→ 读取 System Info（失败仅告警，不阻止扫描）→ `setScanMode(ACTIVE, 0x01)`。
6. `input_register_device` → `devm_request_threaded_irq(IRQ_NONE handler=NULL, thread=ts_irq_thread, IRQF_ONESHOT)` → `device_init_wakeup(dev, wakeup_enabled)`。
7. 错误路径：`err_avdd`/`err_vdd` 逆序 `regulator_disable`；devm 资源（input/irq/regulator/gpio）自动释放。

### 4.3 中断与多点触摸

- 线程化 IRQ（`IRQF_ONESHOT`，低电平由 DT 指定）：`mutex_lock` → 若 `system_suspended` 则走唤醒等待路径（见 4.4）；否则读 FIFO 一批事件（首 8 字节 + `remaining*8`，上限 31+1 个事件）并分发，循环上限固定。
- ENTER/MOTION：解析 `touchId`/`touchType`/x/y/area；`input_mt_slot` + `input_mt_report_slot_state(MT_TOOL_FINGER, true)` + `ABS_MT_POSITION_X/Y`/`ABS_MT_TOUCH_MAJOR`/`ABS_MT_TOUCH_MINOR`/`ABS_MT_DISTANCE`；维护 `active_mask`。
- LEAVE：对应槽位 `report_slot_state(false)`，清 `active_mask` 位。
- 每批事件后：`BTN_TOUCH = (active_mask != 0)`、`input_mt_sync_frame()`、`input_sync()`；不用 `INPUT_MT_DROP_UNUSED`（本控制器为事件式上报，静止触点不会每帧重发，避免误释放）。
- 手势：`0x53/0x02/0x05` → `KEY_WAKEUP` 按下+抬起；错误事件 `0xF3` 记 ratelimited 警告。
- 并发：所有 I2C/FIFO/输入上报在 `ts->lock` 下串行；threaded IRQ 上下文可睡眠；不在持锁路径调用会等待自身的 `disable_irq`（仅 `remove()` 在锁外 `disable_irq`）。

### 4.4 电源管理（不断电；参照 4.14）

- `suspend()`：持锁 → `ts_release_all`（释放上报的触点）→ `ts_discard_fifo`（丢弃待处理事件，避免悬挂中断）→
  - `wakeup-source` 开启：写手势掩码（双击位）+ `setScanMode(LOW_POWER)`，保持供电与 IRQ 使能；若 `device_may_wakeup` 则 `enable_irq_wake(irq)`（记录 `wake_irq_enabled`，失败告警）。
  - 未开启：`setScanMode(ACTIVE, 0x00)`（停止 sensing），供电保持。
  → `reinit_completion(&resume_done)`、`system_suspended = true`。
- `resume()`：持锁 → 若 `wake_irq_enabled` 则 `disable_irq_wake` → 若 `wakeup_enabled` 先 `ts_process_fifo(ts, true)` 排空挂起事件（只处理手势，上报 `KEY_WAKEUP`）→ `ts_start_controller()`（复位 + active scan）→ `system_suspended = false`、`complete_all(&resume_done)`。
- suspend 窗口内的 IRQ 线程：见 `system_suspended` 后调用 `pm_stay_awake`/`pm_wakeup_event`，并在 `resume_done` 上**有界等待**（500 ms），由 resume 回调排空 FIFO 上报手势并重置控制器，避免在 I2C 不可用窗口访问总线。
- `remove()`：`device_init_wakeup(false)` → `disable_irq` → 持锁停止 sensing、释放所有触点 → `regulator_disable(avdd/vdd)`（检查返回值）。

### 4.5 质量自检

- 错误路径：probe 每步检查返回值并逆序回滚；I2C 固定 3 次重试；复位 3 次尝试；FIFO/事件/echo 等待全部有 `ktime` 截止时间，无忙等/无限重试/`|| true`。
- 资源：`devm_*`（input、regulator、gpio、IRQ、kzalloc）；无跨模块私有调用；无全局变量/静态 GPIO 数组/board 文件。
- 并发：`ts->lock` mutex 覆盖 I2C 与模式切换；IRQ 线程、PM 回调、remove 串行。
- 无魔法数：GPIO/IRQ/坐标/触点数/电源来自 DT；协议常量集中在文件头并注明来源 `docs/modules/touch.md` §2。
- KMI：只用 `docs/kmi-used-symbols.md` 列出的符号；CI 对 `cepheus_touch.ko` 运行 `scripts/check_kmi_symbols.sh`。
- 固件策略（用户授权“看着办”）：v1 不加载 `st_fts_f1.ftb`，依赖芯片 flash 现有固件；DT 未写 `firmware-name`。若真机出现 CRC/CX/panel CRC 错误事件或无法 sensing，再按 `memory/blockers/` 流程评估固件加载（需要确认固件放置位置与 probe 时序）。

## 5. 验证状态

- [x] CI：Image + modules + DTB 构建、`dtbs_check`（新节点 + `st,fts.yaml`）、`cepheus_touch.ko` 编译、KMI 符号检查（run `50560959092` 通过）。
- [ ] CI（新提交）：`CONFIG_I2C`/`CONFIG_I2C_QCOM_GENI`/`CONFIG_QCOM_GPI_DMA` 断言、`&gpi_dma2` 启用后的 `dtbs_check`、AnyKernel3 卡刷包封装与校验。
- [ ] 真机：`dmesg` probe 成功日志（`FTS521 touchscreen ready: 1080x2340, 10 contacts, wake gesture enabled`）、`FTS521 system info` 版本日志；≥10 点触摸；关屏→双击/亮屏→触摸立即可用；suspend/resume 循环无超时/错误。使用 `cepheus-AnyKernel3-<KVER>.zip` 在 recovery 对现有 `boot` 分区原地替换 Image/DTB，并把 `cepheus_touch.ko` 注入 boot ramdisk `/lib/modules`。
- 失败处理：按规则 7「失败即停」，保留完整日志，不盲目重试。

## 6. 风险与待确认

1. **固件/初始化**：v1 不加载固件、不做 CRC/CX/panel init（参考驱动 probe 期也不刷写，但会做 CRC 检查与可能的 CX 恢复）。真机若出现 `controller error event`（如 `0xf3 0xa0/0xa1` CRC 错误）或 sensing 不生效，需要评估 `firmware-name` + 固件放置（`/vendor/firmware` vs vendor ramdisk）与 `LOAD_DATA`/CX 初始化流程。
2. **probe 时序**：cepheus 无 `vendor_boot` 分区，模块由 AnyKernel3 卡刷包注入 boot ramdisk `/lib/modules/modules.load`，由 first-stage init 加载（与 GKI vendor_boot 约定相同路径）；本驱动不需要 `/vendor` 固件，probe 仅依赖 DT（regulator/GPIO/I2C/GPI DMA，均在内核启动早期可用）。`vreg_touch_vddio` 为 `regulator-boot-on`，`vreg_l1c_1p8` 由 RPMh 驱动提供。若该 ROM 的 ramdisk/init 不读取 boot ramdisk `/lib/modules/modules.load`，则改在系统起来后手动 `insmod` 验证（需先解决 USB/adb 或 UART 日志）。
3. **唤醒**：v1 在 suspend 期间以低功耗双击手势 + IRQ wake 支持点屏唤醒（对应 `wakeup-source`）；需 Android 侧 `KEY_WAKEUP` 映射（Generic.kl `WAKEUP`）与系统设置的“双击唤醒”策略配合；若用户设置关闭双击，手势仍上报 KEY_WAKEUP，是否亮屏由系统策略决定。
4. **I2C 在 suspend 窗口的访问**：采用 4.14 模式的有界等待（`resume_done` 500 ms），若真机出现 resume 超时告警或唤醒失败，按 blocker 记录调整（例如在 resume 回调中延迟重初始化）。
5. **硬件细节待真机确认**：`vreg_touch_vddio` 电压按 1.8 V 设定（4.14 未给电压）；`ABS_MT_TOUCH_MINOR` 固定 1（与 4.14 触摸状态一致）；触摸按键与手势（非双击）、FOD、proc/sysfs 调试节点不在 v1 范围。
