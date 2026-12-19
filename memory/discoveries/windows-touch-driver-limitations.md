# Windows 触摸驱动（XiaoMi9-Drivers）缺陷与参考边界

- 日期：2026-12-20
- 阶段：阶段 1 只读侦察
- 来源：
  - `https://github.com/qaz6750/XiaoMi9-Drivers/blob/main/Status.md`
  - `https://github.com/qaz6750/XiaoMi9-Drivers`（components/QC8150）
  - 项目简报 `project.md`「触摸模块的参考边界」「Windows 驱动仓库（XiaoMi9-Drivers）」

## 已记录的缺陷（事实）

1. **多点触摸上限仅 2 点**
   - 来源 A（仓库自述）：`Status.md` 的 Future Development 明确列出 “Improve the multi-finger input experience of the touch driver.”，且主状态表仅写 Touch ✅，未承诺完整多点能力。
   - 来源 B（项目简报）：Windows 触摸驱动仅支持最高 2 点触摸。
   - 判断：这是 Windows 驱动的软件协议实现不完整，不是硬件上限。4.14 Xiaomi ST-FTS 驱动（`fts_521`）与 FTS521/ST-FTS 硬件规格均支持多点报告；阶段 3 重写必须验证至少 10 点（或 4.14 驱动实际报告的最大触点数），不得以 2 点为设计约束。

2. **关屏断电后触摸失效，需重启重新驱动**
   - 来源：项目简报（Windows 电源管理下关屏断电后触摸失效，需要重启重新驱动）。
   - 判断：说明 Windows 驱动的 PM 序列（上电/复位/重新初始化/恢复中断）不完整，不可作为 suspend/resume 蓝本。

## 硬件与下游参考事实（用于重写，不作为协议蓝本）

- 4.14 节点（LineageOS `android_kernel_xiaomi_sm8150`，`arch/arm64/boot/dts/qcom/xiaomi/overlay/cepheus/cepheus-sm8150.dtsi`）：
  - `&qupv3_se17_i2c` 下 `fts@49`，`compatible = "st,fts"`，地址 0x49。
  - IRQ：`tlmm 122`（flags `0x2008` = `IRQF_ONESHOT | IRQF_TRIGGER_LOW`），reset `tlmm 12`。
  - 供电：`vdd = touch_vddio_vreg`（fixed，`tlmm 84` 使能，startup-delay 4000us）；`avdd = pm8150l_l1`。
  - 固件：`st_fts_f1.ftb`；配置 `tp-vendor = 0x48`、`stm_fts_production_limits.csv`；坐标范围 1080×2340；`fts,reset-gpio-enable`。
  - 另有 `xiaomi_touch { compatible = "xiaomi-touch"; }`（厂商框架节点，mainline 无对应驱动）。
- 6.18 现状：`drivers/input/touchscreen/stmfts.c` 仅匹配 `st,stmfts`，与 `st,fts`/FTS521 固件模型不同；I2C Geni（`&i2c17`，0xc80000）与 TLMM pinctrl 在 6.18 已有。
- Windows 包状态（同仓库 Status.md）：Touch ✅ 可用，但无多点细节；GPU-Panel 支持 EA8076-F1mp-cmd / F1p2-cmd；Future Development 还提到无线充驱动与待机功耗优化。

## 重写约束（写入阶段 3 触摸模块验收）

- 参考用途仅限：寄存器初始化序列、上电时序、I2C 通信格式；不得照搬 Windows 的 2 点报告格式与 PM 实现。
- 必须使用 6.18 input 子系统：`input_register_device`（KMI 已导出）、`input_mt_init_slots`、`input_set_abs_params`、threaded IRQ（`devm_request_threaded_irq`，KMI 已导出）。
- 必须实现完整 suspend/resume：关屏断电→重新上电、复位、重新初始化、恢复中断；亮屏后触摸立即可用，不需要重启；多次循环无资源泄漏。
- 必须验证 ≥10 点触摸（或 4.14 驱动实际最大触点数）；如当前阶段无法满足完整 PM/触点要求，按规则 16/17 不得注册触摸模块，节点保持 `disabled`，写入 `memory/blockers/` 等待决策。

## 对阶段 1 风险判断的影响

- 触摸作为阶段 3 首个模块可行，但工作量应从“直接移植状态机”修正为“基于 4.14 寄存器/固件事实 + mainline input/PM 模型重写协议与电源管理”，预估中等工作量、中风险。
