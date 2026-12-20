# 模块：触控（ST FTS521 / FingerTipS）

- 日期：2026-12-20
- 状态：阶段 3 只读侦察 + 设计草案（DT 节点待用户确认后才写入 `ack-6.18/` 与 `vendor_modules/`）
- 模块产物：`vendor_modules/cepheus_touch/cepheus_touch.ko`（外部 vendor 模块，KMI 符号清单见 `docs/kmi-used-symbols.md`）
- 事实来源：
  - `docs/hardware-facts.md` §1、§2.1、§4、§6（4.14 downstream overlay、Windows 驱动仓库、qaz6750 主线移植交叉验证）
  - 参考只读（不复制代码）：
    - `https://github.com/qaz6750/linux-downstream` 分支 `linux-xiaomi-6.18.y`：
      `arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`（`fts@49` 节点、`vreg_touch_vddio`、`vreg_l1c_1p8`、pinctrl）
      `drivers/input/touchscreen/fts_521/{fts.c,fts.h,fts_lib/ftsHardware.h,fts_lib/ftsSoftware.h,fts_lib/ftsIO.c,fts_lib/ftsFrame.c}`
    - `https://github.com/LineageOS/android_kernel_xiaomi_sm8150` 分支 `lineage-22.2`：`arch/arm64/boot/dts/qcom/xiaomi/overlay/cepheus/cepheus-sm8150.dtsi`
    - `memory/discoveries/windows-touch-driver-limitations.md`、`memory/discoveries/qaz6750-mainline-cepheus.md`

## 1. 硬件事实

| 项目 | 值 | 来源 |
|---|---|---|
| 控制器 | STMicroelectronics FingerTipS FTS521（FTM5 代，chip ID `0x3639`） | 参考 `ftsHardware.h` `DCHIP_ID_0/1` |
| 总线 / 地址 | I2C，`i2c17`（QUPv3 SE17，基址 `0xc80000`，`qupv3_id_2` 下），7-bit 地址 `0x49`，400 kHz | 4.14 overlay、`sm8150.dtsi` i2c17、参考 `I2C_SAD 0x49` |
| 中断 | TLMM GPIO 122，低电平触发 + oneshot（4.14 `interrupts = <122 0x2008>`） | 4.14 overlay、qaz cepheus DTS |
| 复位 | TLMM GPIO 12，低有效：拉低 10 ms 后拉高释放 | 参考 `fts_set_gpio()`；qaz pinctrl `ts_reset_suspend` output-low |
| 供电 | `vdd` = 固定 regulator（GPIO 84 使能，高有效，startup-delay 4000 µs，`regulator-boot-on`）；`avdd` = PM8150L LDO1（`vreg_l1c_1p8`，1.8 V，`vdd-l1-l8-supply = <&vreg_s4a_1p8>`） | qaz cepheus DTS、4.14 overlay、`sm8150-mtp.dts` LDO1 |
| 触点数 | 硬件/参考驱动上限 **10**（`TOUCH_ID_MAX 10`，input 侧用 10 个 slot） | 参考 `fts.h`、`fts.c` `input_mt_init_slots(..., TOUCH_ID_MAX, INPUT_MT_DIRECT)` |
| 坐标 | X `0..1080`，Y `0..2340`（4 字节事件中 X/Y 打包为 12 bit） | 4.14 `fts,x-max/y-max`、参考事件解析 |
| 其它能力 | `ABS_MT_TOUCH_MAJOR`/`ABS_MT_TOUCH_MINOR`/`ABS_MT_DISTANCE`；参考驱动另有按键/手势/FOD/proc/sysfs 等厂商扩展 | 参考 `fts.c` probe 与事件 handler |
| 固件 | `st_fts_f1.ftb`（FTB 头 64 字节，signature `0xAA55AA55`，flash 内 code/config/CX 分区；芯片带 flash，0xF7/0xFA 命令访问） | 4.14 overlay `fts,default-fw-name`、参考 `ftsHardware.h` / `ftsFlash.c` |
| Windows 现状 | 可用，但仅 2 点、关屏断电后失效（缺陷，不可照搬协议/PM） | `docs/hardware-facts.md`、`memory/discoveries/windows-touch-driver-limitations.md` |

## 2. 协议事实（只读提取，重写时按 6.18 模型实现）

1. **I2C 帧**：`fts_write(cmd)` = 单条 `i2c_msg` 写；`fts_writeRead(cmd, out)` = 写 cmd 后重复起始读（2 条 `i2c_msg`，`I2C_M_RD`）；`fts_read(out)` = 直接读。重试上限 `I2C_RETRY=3`，重试间隔 `I2C_WAIT_BEFORE_RETRY=2` ms。块传输 chunk 上限 1024 字节（I2C 读/写/内存）。
2. **内存/寄存器访问**（I2C 接口）：`0xFA` HW 寄存器读写；`0xA6` framebuffer 读；`0xA8` config 读写；`0x86` 读取 FIFO 全部事件。命令后跟 `AddrSize` 地址与数据（参考 `fts_writeU8UX` 族）。
3. **关键 HW 地址**（FTM5）：dchip ID `0x20000000`；FW 版本 `0x20000004`；system reset `0x20000024`（写 `0x80`）；boot option `0x20000025`；IER `0x20000029`（使能 `0x41` / 禁用 `0x00`）；ICR `0x2000002D`；GPIO 配置 `0x20000030..0x2000003F`；CRC 控制 `0x20000078`（`CRC_MASK 0x03`）。
4. **FIFO/事件**：每个事件 8 字节，FIFO 深度 32。
   - `event[0]`：事件类型 —— `0x03` CONTROLLER_READY（system reset 后固件上报）、`0x13` ENTER_POINT、`0x23` MOTION_POINT、`0x33` LEAVE_POINT、`0x43` STATUS_UPDATE、`0x53` USER_REPORT、`0xE3` DEBUG、`0xF3` ERROR。
   - `event[1]`：高半字节 `touchId`（0..9），低半字节 `touchType`（`0x01` finger / `0x02` glove / `0x03` hover / `0x04` stylus / `0x05` palm 等）。
   - `event[2..4]`：`x = ((event[3] & 0x0F) << 8) | event[2]`；`y = (event[4] << 4) | ((event[3] & 0xF0) >> 4)`。
   - `event[5..6]`：area（MOTION 事件为大端 16-bit `(event[5] << 8) | event[6]`，ENTER 视为 1）。
   - `LEAVE_POINT`：释放对应 `touchId` 的槽位。
5. **初始化/上电流程（参考驱动 probe）**：`regulator_enable(vdd)` → `regulator_enable(avdd)` → 复位脚拉低 10 ms 再拉高 → pinctrl active → 读系统信息（chip ID/FW 版本）→ 必要时软件 system reset / CRC 检查 → `fts_init_sensing` 使能 sensing/scan mode → 请求线程化 IRQ。
6. **参考驱动的厂商扩展不在首版范围**：proc/sysfs 节点、手势/口袋/耳机检测、FOD、production limits CSV、固件刷写（参考里 `flashProcedure` 调用已被注释，探测期不刷写芯片 flash）。
7. **规则边界**：`fts_521/` 为 4.14 下游驱动原样移植（约 3.8 万行），**禁止复制**；上表仅为寄存器/事件格式/时序事实摘录，重写实现须符合 6.18 input/I2C/PM 模型与规则 9/12/15–18。

## 3. DT 节点草案（待用户确认）

### 3.1 board DTS（`ack-6.18/arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts` 追加）

```dts
/* 触摸供电：GPIO 84 使能的 1.8 V 固定 regulator；avdd 用 PM8150L LDO1 */
/ {
	vreg_touch_vddio: regulator-touch-vddio {
		compatible = "regulator-fixed";
		regulator-name = "vreg_touch_vddio";
		regulator-min-microvolt = <1800000>;
		regulator-max-microvolt = <1800000>;
		startup-delay-us = <4000>;
		enable-active-high;
		regulator-boot-on;
		gpio = <&tlmm 84 GPIO_ACTIVE_HIGH>;
	};
};

&apps_rsc {
	regulators-1 {
		/* 追加：PM8150L LDO1 = 触摸 avdd 1.8 V */
		vdd-l1-l8-supply = <&vreg_s4a_1p8>;

		vreg_l1c_1p8: ldo1 {
			regulator-min-microvolt = <1800000>;
			regulator-max-microvolt = <1800000>;
			regulator-initial-mode = <RPMH_REGULATOR_MODE_HPM>;
		};
	};
};

&tlmm {
	ts_active: ts-active-state {
		pins = "gpio122", "gpio12";
		function = "gpio";
		drive-strength = <8>;
		bias-pull-up;
	};

	ts_sleep: ts-sleep-state {
		pins = "gpio122", "gpio12";
		function = "gpio";
		drive-strength = <2>;
		bias-pull-down;
		output-low;
	};
};

&qupv3_id_2 {
	status = "okay";
};

&i2c17 {
	clock-frequency = <400000>;
	status = "okay";

	touchscreen@49 {
		compatible = "st,fts";
		reg = <0x49>;

		interrupt-parent = <&tlmm>;
		interrupts = <122 IRQ_TYPE_LEVEL_LOW>;

		reset-gpios = <&tlmm 12 GPIO_ACTIVE_LOW>;
		vdd-supply = <&vreg_touch_vddio>;
		avdd-supply = <&vreg_l1c_1p8>;

		pinctrl-names = "default", "sleep";
		pinctrl-0 = <&ts_active>;
		pinctrl-1 = <&ts_sleep>;

		touchscreen-size-x = <1080>;
		touchscreen-size-y = <2340>;
		touchscreen-max-contact-count = <10>;
		wakeup-source;
	};
};
```

- 说明：
  - `reset-gpios` 用 `GPIO_ACTIVE_LOW`：驱动 `gpiod_set_value_cansleep(rst, 1)` 拉低 10 ms 置复位、`0` 拉高释放（与参考 `gpio_set_value(reset, 0) → mdelay(10) → 1` 的电气序列等价）。
  - `qupv3_id_2` 与 `i2c17` 当前为 `disabled`，本节点需同时启用；`gpi_dma2` 保持 disabled（GENI I2C 驱动无 DMA 通道时使用 FIFO 模式；如需 DMA 再单独确认启用）。
  - `avdd` 的 `vdd-l1-l8-supply = <&vreg_s4a_1p8>` 与 `vreg_l1c_1p8` 是 PM8150L LDO1 的 RPMh 供电约束（对照 `sm8150-mtp.dts`）。
  - `pinctrl` sleep 状态把 gpio122 拉低、gpio12 输出低（复位保持）。
  - 未写固件更新流程所需 `firmware-name`/配置属性；如确认需要读取 `st_fts_f1.ftb`，再加 `firmware-name = "st_fts_f1.ftb";`。

### 3.2 新 binding（`ack-6.18/Documentation/devicetree/bindings/input/touchscreen/st,fts.yaml`，自写）

- `compatible: const: st,fts`
- `reg`（maxItems 1）、`interrupts`（1 项）、`reset-gpios`、`vdd-supply`、`avdd-supply`
- `touchscreen-size-x`、`touchscreen-size-y`、`touchscreen-max-contact-count`（标准触摸属性，驱动用 `device_property_read_u32` 解析）
- 可选：`wakeup-source`、`firmware-name`、`pinctrl-names`/`pinctrl-0`/`pinctrl-1`
- `required: [compatible, reg, interrupts, reset-gpios, vdd-supply, avdd-supply, touchscreen-size-x, touchscreen-size-y]`
- 需通过 `dtbs_check`（CI 的 `Validate cepheus DTB with dtbs_check` 步骤）；节点写入后同步更新 `docs/dt-bindings.md`。

## 4. 驱动设计（6.18 模型重写，vendor 模块）

### 4.1 结构

- 单文件 `vendor_modules/cepheus_touch/cepheus_touch.c` + `Kbuild`/`Makefile`（`obj-m += cepheus_touch.o`，与 `cepheus_dummy` 相同的 CI 外部模块构建方式）。
- `i2c_driver` + `of_device_id { .compatible = "st,fts" }`，`module_i2c_driver()`，`MODULE_LICENSE("GPL")`。
- 驱动私有结构：`struct cepheus_touch { struct i2c_client *client; struct input_dev *input; struct regulator *vdd, *avdd; struct gpio_desc *reset; struct mutex lock; bool suspended; u32 max_x, max_y, max_contacts; }`（全部通过 `devm_*` 获取，无全局状态/静态 GPIO 数组）。

### 4.2 probe 顺序（错误路径逐级 unwind + devm）

1. 解析 DT：`touchscreen-size-x/y`、`touchscreen-max-contact-count`（校验范围 1..10）、可选 `firmware-name`。
2. `devm_regulator_get(dev, "vdd")`、`devm_regulator_get(dev, "avdd")`、`devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH)`（复位释放态）。
3. `devm_input_allocate_device(dev)`；`input_set_abs_params`：`ABS_MT_POSITION_X`（0..max_x）、`ABS_MT_POSITION_Y`（0..max_y）、`ABS_MT_TOUCH_MAJOR`（0..255）、`ABS_MT_TOUCH_MINOR`（0..255）、`ABS_MT_DISTANCE`（0..127）；`input_mt_init_slots(input, max_contacts, INPUT_MT_DIRECT)`；`input_set_capability(EV_KEY, BTN_TOUCH)`、`BTN_TOOL_FINGER`；`input->name = "cepheus-fts521"`。
4. 上电：`regulator_enable(vdd)` → `regulator_enable(avdd)` → 复位脉冲（低 10 ms → 高）→ 有界等待（`usleep_range`，total ≤ 200 ms，使用 `ktime_get` 截止时间）。
5. 控制器探测/初始化：读 `ADDR_DCHIP_ID`（期望 `0x3639`）与 FW 版本；软件 system reset（`ADDR_SYSTEM_RESET` 写 `0x80`）后 `disable_irq` + `enable_irq` 等有界等待；按参考的 init sensing 命令序列使能 sensing。若任一命令失败：完整下电（`regulator_disable` 逆序）、释放、返回错误（`dev_err_probe`）。
6. `devm_request_threaded_irq(irq, NULL, handler, IRQF_ONESHOT, dev_name(dev), ts)`；`device_init_wakeup(dev, true)`（配合 DT `wakeup-source` 与 `enable_irq_wake`，仅在启用唤醒时）。
7. `input_register_device()`；注册失败则注销 IRQ、下电、释放 input。
8. `i2c_set_clientdata(client, ts)`。

### 4.3 中断与多点触摸

- 线程化 IRQ handler（`IRQF_ONESHOT`）：读 FIFO（命令 `0x86`，一次最多 `FIFO_DEPTH=32` 个 8 字节事件，分块 ≤ 1024 字节），逐事件解析：
  - `EVT_ID_ENTER_POINT` / `EVT_ID_MOTION_POINT`：取 `touchId`（0..9，校验 `< max_contacts`）、`touchType`、x/y（边界裁剪）、area；`input_mt_slot(input, id)` → `input_mt_report_slot_state(input, MT_TOOL_FINGER, true)` → `input_report_abs(ABS_MT_POSITION_X/Y, ABS_MT_TOUCH_MAJOR, ABS_MT_TOUCH_MINOR/DISTANCE)`；`EVT_ID_ENTER_POINT` 时上报 `ABS_MT_TOUCH_MAJOR=1`。
  - `EVT_ID_LEAVE_POINT`：`input_mt_slot(id)` → `input_mt_report_slot_state(..., false)`。
  - `EVT_ID_CONTROLLER_READY` / `STATUS_UPDATE` / `ERROR`：记录/有界恢复（不忙等、不无限重试）；错误路径不清空已上报槽位。
  - 每帧 `input_sync()`；使用 `input_mt_sync_frame()` 与 `INPUT_MT_DROP_UNUSED` 语义清理未更新槽位。
- 并发：所有寄存器/FIFO 访问在 `ts->lock` 下（IRQ handler 与 suspend/resume 串行）；IRQ 线程内不持锁睡眠等待不可中断的硬件（I2C 访问可睡眠，线程化 IRQ 上下文允许睡眠，但锁必须用 mutex 且不嵌套 `disable_irq` 死锁）。
- 支持 ≥10 点：上限来自 DT `touchscreen-max-contact-count`（cepheus 为 10），槽位数量与硬件 `touchId` 一一对应。

### 4.4 电源管理（完整 suspend/resume）

- `dev_pm_ops`（`SET_SYSTEM_SLEEP_PM_OPS`）：
  - `suspend()`：取 `ts->lock`；`disable_irq(irq)`；向芯片写回 scan-off/sleep 命令；`gpiod_set_value_cansleep(reset, 1)`（保持复位低）；`regulator_disable(avdd)`、`regulator_disable(vdd)`；标记 `suspended = true`；记录 `device_may_wakeup` 时 `enable_irq_wake`。
  - `resume()`：取 `ts->lock`；`regulator_enable(vdd)` → `regulator_enable(avdd)`；复位脉冲；按 §4.2 第 5 步重新初始化控制器并使能 sensing；`enable_irq(irq)`；`suspended = false`；`disable_irq_wake`。
- 保证：关屏断电 → 亮屏后重新上电/复位/初始化/恢复中断，无需重启即可触摸；多次循环无泄漏（无新增分配；devm 资源生命周期覆盖整个 probe/remove）。
- 失败处理：resume 中任一 I2C 操作失败时有界重试后保持设备下电、`dev_err` 并让 input 上报空槽位；不注册半成品（若实现阶段无法满足，则节点保持 `disabled` 并写入 `memory/blockers/`，规则 16）。

### 4.5 错误路径 / 质量自检要点

- 所有 `devm_*` 返回值检查；`regulator_enable` 失败按逆序回滚；`input_register_device` 失败注销 IRQ；`request_threaded_irq` 失败下电。
- 无忙等/无限重试：I2C 重试固定上限（如 3 次）且带截止时间；初始化等待用有界 `usleep_range` + `ktime_get`。
- 无魔法数：GPIO/IRQ/电压/坐标上限来自 DT；芯片地址与命令常量集中在驱动内常量表并注释来源（参考 `ftsHardware.h` 的寄存器/命令语义，非代码复制）。
- 只用 KMI 符号（`docs/kmi-used-symbols.md`）；`scripts/check_kmi_symbols.sh` 校验 `.ko`。
- 不启用 SUSFS/KPM；不修改 KMI 符号列表。

## 5. 验证计划

1. CI 构建：`vendor_modules/cepheus_touch` 外部模块 `.ko` 编译通过（`make ... M=vendor_modules/cepheus_touch modules`）。
2. KMI 检查：`scripts/check_kmi_symbols.sh vendor_modules/cepheus_touch/cepheus_touch.ko ack-6.18/gki/aarch64/symbols` 通过。
3. DTS：写入节点与新 binding 后 `dtbs_check` 通过（CI `Validate cepheus DTB with dtbs_check`）。
4. 真机（用户刷机反馈）：`dmesg` 出现 `cepheus_touch` probe 成功日志、chip ID/版本、input 设备注册；实测 ≥10 点触摸；关屏→亮屏→触摸立即可用；suspend/resume 循环无错误日志。
5. 失败时按规则 7「失败即停」：完整错误日志保留，不盲目重试。

## 6. 待确认 / 风险

1. **DT 节点草案（§3）需用户确认**：`reset-gpios` 极性（`GPIO_ACTIVE_LOW`）、`vreg_touch_vddio` 固定 1.8 V 电压值（4.14 仅给 startup-delay 4000 µs，未给电压；按 1.8 V IO 推断，若需精确值请指出）、`avdd` 用 PM8150L LDO1、`wakeup-source` 是否启用。
2. **初始化命令序列**：实现 FTS521 基础初始化/scan-on 需要从参考 `ftsCore.c`/`fts.c` 进一步提炼精确命令字节与 CRC/CX 处理；若初版不含固件文件加载，需确认设备现有 flash 固件（`st_fts_f1.ftb`）在冷启动/复位后可直接工作（否则需将 OEM 固件放到设备 `/vendor/firmware` 并由驱动在挂载后加载，涉及固件文件放置与 probe 时序）。
3. **触摸唤醒**：是否需要在 suspend 保持低功耗唤醒（gesture wake）而非完全断电；完全断电方案满足“关屏后触摸仍可用（亮屏恢复）”，但无法双击唤醒（输入设备唤醒系统）。默认按 `wakeup-source` 关闭/开启待定。
4. **驱动交付形态**：vendor 模块 `.ko` 放 `vendor_modules/cepheus_touch/`，并在 CI 中构建并检查 KMI；是否同时把节点加入 `device/xiaomi/cepheus/cepheus.config` 的调试开关（如需要）。
