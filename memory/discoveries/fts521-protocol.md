# 发现：FTS521（ST FingerTipS）协议与板级事实（只读提取）

- 日期：2026-12-20
- 阶段：阶段 3 触控模块侦察
- 来源（可复现）：
  - `https://raw.githubusercontent.com/qaz6750/linux-downstream/linux-xiaomi-6.18.y/drivers/input/touchscreen/fts_521/fts_lib/ftsHardware.h`（chip ID、地址、命令、HW 地址、FIFO）
  - `.../fts_521/fts_lib/ftsSoftware.h`（事件类型常量）
  - `.../fts_521/fts_lib/ftsIO.c`（I2C 读写/重试/chunk）
  - `.../fts_521/fts.c`（probe、reset、事件解析、regulator、input 配置）
  - `.../fts_521/fts.h`（`TOUCH_ID_MAX 10`、坐标范围）
  - `.../arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`（`fts@49` 节点、`vreg_touch_vddio`、`vreg_l1c_1p8`、pinctrl）
  - LineageOS 4.14：`arch/arm64/boot/dts/qcom/xiaomi/overlay/cepheus/cepheus-sm8150.dtsi`
- 只读参考，禁止复制代码（见 `memory/decisions/2026-12-20-forward-compatible-strategy.md` P8）。

## 关键事实

- 芯片：FTM5/FTM5 系 FTS521，chip ID 字节 `0x36`/`0x39`（`DCHIP_ID_0/1`），I2C 7-bit 地址 `0x49`。
- I2C：写 `i2c_msg` 单条；写后读用 2 条 `i2c_msg`（第二段 `I2C_M_RD`，重复起始）；重试上限 3、间隔 2 ms；chunk 上限 1024 字节。
- 命令：`0xFA` HW 寄存器读写、`0xA6` framebuffer 读、`0xA8` config 读写、`0x86` FIFO 读全部。
- HW 地址：`0x20000000` dchip ID；`0x20000004` FW 版本；`0x20000024` system reset（写 `0x80`）；`0x20000029` IER（使能 `0x41`/禁用 `0x00`）；`0x2000002D` ICR；`0x20000078` CRC 控制。
- FIFO：事件 8 字节，深度 32。`event[0]` 类型：`0x03` controller ready、`0x13` enter、`0x23` motion、`0x33` leave、`0x43` status、`0x53` user report、`0xE3` debug、`0xF3` error。`event[1]` 高半字节 touchId、低半字节 touchType。`x=((e[3]&0x0F)<<8)|e[2]`，`y=(e[4]<<4)|((e[3]&0xF0)>>4)`；`e[5..6]` 为 area（大端）。
- 触控规格：`TOUCH_ID_MAX 10`（10 点），X `0..1080`，Y `0..2340`，`INPUT_MT_DIRECT`，10 个 input slot。
- 复位/上电：使能 vdd → avdd；reset GPIO 拉低 10 ms 再拉高；pinctrl active；初始化/读信息/使能 sensing；注册 threaded IRQ。
- 固件：`st_fts_f1.ftb`（FTB 头 64 字节，signature `0xAA55AA55`，version 1）；芯片自带 flash（code/config/CX 分区），参考驱动 probe 期的 `flashProcedure` 调用已注释（不刷写），仅做 CRC 检查与 system reset。
- 板级：`i2c17`（`i2c@c80000`，SE17，`qupv3_id_2`）；IRQ TLMM 122 低电平 oneshot；reset TLMM 12；`vreg_touch_vddio`（TLMM 84 固定 regulator，startup-delay 4000 µs）；avdd = PM8150L LDO1（`vreg_l1c_1p8` 1.8 V）。
- 参考驱动的厂商扩展（proc/sysfs/手势/FOD/limits CSV 等）不进入本项目首版范围。

## 结论

- 所需 KMI 符号全部在 base∪qcom∪xiaomi（见 `docs/kmi-used-symbols.md`）。
- 触控节点草案与驱动设计见 `docs/modules/touch.md`，待用户确认 DT 节点后写入 `ack-6.18/` 与 `vendor_modules/cepheus_touch/`。
