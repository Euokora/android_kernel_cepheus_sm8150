# 触控模块（ST FTS521）KMI 符号使用清单

- 日期：2026-12-20
- 阶段：阶段 3 —— KMI 边界与第一个真实模块
- 模块：`vendor_modules/cepheus_touch/cepheus_touch.ko`（以 6.18 input/I2C 驱动模型重写的 FTS521 触控驱动）
- 依据：`project.md` 阶段 3、规则 6、`ack-6.18/gki/aarch64/symbols/`

## 1. 判定方法

1. 符号表来源：`ack-6.18/gki/aarch64/symbols/` 下的全部 28 个列表文件。
2. 设备相关集合：`BUILD.bazel` 中 `kernel_aarch64` 使用
   `kmi_symbol_list = "gki/aarch64/symbols/base"`，`additional_kmi_symbol_lists =
   :aarch64_additional_kmi_symbol_lists`（其中包含 `gki/aarch64/symbols/qcom` 与
   `gki/aarch64/symbols/xiaomi`）。本文按更严格的 **base ∪ qcom ∪ xiaomi（4546 个符号）**
   逐项核对；CI 门禁脚本 `scripts/check_kmi_symbols.sh` 实际比对的是符号目录全部列表的并集
   （GKI 内核导出的完整 KMI），因此该检查更宽松、只会更易通过，不会漏报。
3. C 头文件中的内联函数/宏不直接生成未定义符号，表中按 6.18 头文件展开后的**实际链接符号**列出；
   `§3` 列出内联 API 到符号的映射。

## 2. 符号清单（计划和实现均只使用这些符号）

图例：`允许` = 在 base∪qcom∪xiaomi 中；`列表` = 命中的符号文件。

### 2.1 模块样板

| 实际符号 | 来源 / 用途 | 列表 | 结论 |
|---|---|---|---|
| `module_layout` | `module_init`/`module_exit` 模块 ABI 标记 | base, qcom | 允许 |
| `i2c_register_driver` | `module_i2c_driver()` 注册 `i2c_driver` | qcom | 允许 |
| `i2c_del_driver` | 模块退出注销 `i2c_driver` | qcom | 允许 |

### 2.2 I2C 传输

| 实际符号 | 来源 / 用途 | 列表 | 结论 |
|---|---|---|---|
| `i2c_transfer` | 寄存器/命令写、重复起始写后读、FIFO 块读 | qcom | 允许 |

### 2.3 DT / 属性解析

| 实际符号 | 来源 / 用途 | 列表 | 结论 |
|---|---|---|---|
| `of_property_read_variable_u32_array` | `of_property_read_u32()`（尺寸、触点数等） | qcom | 允许 |
| `of_property_read_string` | 读取 `firmware-name` 等字符串 | qcom | 允许 |
| `of_find_property` | `of_property_read_bool()` / 属性存在性 | qcom | 允许 |
| `of_device_get_match_data` | 匹配 `of_device_id` 私有数据 | qcom | 允许 |
| `device_property_read_u32_array` | `device_property_read_u32()` 通用属性读取 | qcom | 允许 |
| `device_property_read_string` | `device_property_read_string()` | qcom | 允许 |
| `device_property_present` | `device_property_present()` | qcom | 允许 |
| `device_get_match_data` | 通用匹配数据读取（备选） | qcom | 允许 |

### 2.4 GPIO / 供电

| 实际符号 | 来源 / 用途 | 列表 | 结论 |
|---|---|---|---|
| `devm_gpiod_get` | 获取 `reset-gpios`（必需） | qcom | 允许 |
| `devm_gpiod_get_optional` | 可选 GPIO（如预留中断脚/复位缺省场景） | qcom | 允许 |
| `gpiod_set_value_cansleep` | 驱动复位脚（低 10 ms → 高释放） | qcom | 允许 |
| `devm_regulator_get` | 获取 `vdd`、`avdd` 两个 regulator | qcom | 允许 |
| `regulator_enable` | 上电（vdd → avdd） | qcom | 允许 |
| `regulator_disable` | 下电（suspend/remove） | qcom | 允许 |
| `regulator_is_enabled` | 状态检查/错误路径判断 | qcom | 允许 |

### 2.5 中断与电源管理

| 实际符号 | 来源 / 用途 | 列表 | 结论 |
|---|---|---|---|
| `devm_request_threaded_irq` | 线程化 IRQ（`IRQF_ONESHOT`，低电平触发由 DT 指定） | qcom | 允许 |
| `disable_irq` | suspend 屏蔽中断 | qcom | 允许 |
| `enable_irq` | resume 恢复中断 | qcom | 允许 |
| `disable_irq_nosync` | 错误恢复路径 | qcom | 允许 |
| `synchronize_irq` | 保证 IRQ handler 退出后再断电 | qcom | 允许 |
| `irq_set_irq_wake` | `enable_irq_wake()`/`disable_irq_wake()` 内联展开（若启用唤醒） | qcom | 允许 |
| `device_set_wakeup_capable` | `device_init_wakeup()` 内联展开 | qcom | 允许 |
| `device_wakeup_enable` | `device_init_wakeup()` 内联展开 | qcom | 允许 |
| `device_wakeup_disable` | `device_init_wakeup(dev, false)` 内联展开 | qcom | 允许 |
| `device_set_wakeup_enable` | 唤醒使能控制（若使用） | qcom | 允许 |

### 2.6 Input 子系统

| 实际符号 | 来源 / 用途 | 列表 | 结论 |
|---|---|---|---|
| `devm_input_allocate_device` | 分配 input_dev（devm 管理） | qcom | 允许 |
| `input_set_capability` | `EV_KEY`/`BTN_TOUCH` 等能力位 | qcom | 允许 |
| `input_set_abs_params` | `ABS_MT_POSITION_X/Y`、`ABS_MT_TOUCH_MAJOR`、`ABS_MT_TOUCH_MINOR`、`ABS_MT_DISTANCE` | qcom | 允许 |
| `input_alloc_absinfo` | `input_abs_set_res()` 内联展开 | qcom | 允许 |
| `input_mt_init_slots` | 初始化 10 个 MT slot（`INPUT_MT_DIRECT`） | qcom | 允许 |
| `input_mt_report_slot_state` | 槽位按下/抬起（`MT_TOOL_FINGER`） | qcom | 允许 |
| `input_mt_sync_frame` | 每帧结束时同步槽位 | qcom | 允许 |
| `input_mt_report_pointer_emulation` | 单点兼容报告（`INPUT_MT_DROP_UNUSED` 时按需） | qcom | 允许 |
| `input_register_device` | 注册 input 设备 | qcom | 允许 |
| `input_unregister_device` | 卸载注销 | qcom | 允许 |
| `input_free_device` | 错误路径释放 | qcom | 允许 |
| `input_event` | `input_mt_slot()`、`input_report_abs()`、`input_report_key()`、`input_sync()` 内联展开 | qcom | 允许 |

### 2.7 固件加载（可选，若 DT 提供 `firmware-name` 且需要）

| 实际符号 | 来源 / 用途 | 列表 | 结论 |
|---|---|---|---|
| `firmware_request_nowarn` | 读取 `st_fts_f1.ftb`（缺失时静默回退） | qcom | 允许 |
| `request_firmware` | 标准固件读取（备选） | qcom | 允许 |
| `request_firmware_nowait` | 异步固件读取（备选） | qcom | 允许 |
| `release_firmware` | 释放固件缓冲 | qcom | 允许 |

### 2.8 日志 / 内存 / 锁 / 时间

| 实际符号 | 来源 / 用途 | 列表 | 结论 |
|---|---|---|---|
| `dev_err_probe` | probe 错误路径标准日志 | qcom | 允许 |
| `_dev_err` | `dev_err()` 内联展开 | qcom | 允许 |
| `_dev_info` | `dev_info()` 内联展开 | qcom | 允许 |
| `_dev_warn` | `dev_warn()` 内联展开 | qcom | 允许 |
| `__dynamic_dev_dbg` | `dev_dbg()`（CONFIG_DYNAMIC_DEBUG_CORE 下） | qcom | 允许 |
| `_printk` | `pr_info()` / `pr_err()` 等 | qcom | 允许 |
| `devm_kmalloc` | `devm_kzalloc()` 内联展开 | qcom | 允许 |
| `devm_kstrdup` | 字符串拷贝（如固件名） | qcom | 允许 |
| `devm_kmemdup` | 缓冲区拷贝 | qcom | 允许 |
| `kfree` | 非 devm 内存释放 | qcom | 允许 |
| `mutex_lock` | 驱动状态锁（suspend/resume 与 IRQ 串行化） | qcom | 允许 |
| `mutex_unlock` | 配对解锁 | qcom | 允许 |
| `usleep_range_state` | `usleep_range()` 内联展开（复位/上电时序延时） | qcom | 允许 |
| `msleep` | 毫秒级延时（固件/初始化等待） | qcom | 允许 |
| `ktime_get` | 有界超时（I2C/FIFO 重试截止时间） | qcom | 允许 |
| `__msecs_to_jiffies` | `msecs_to_jiffies()` 内联展开 | qcom | 允许 |
| `complete` | 完成量通知（如需要） | qcom | 允许 |
| `wait_for_completion_timeout` | 有界等待（如需要） | qcom | 允许 |
| `system_wq` / `queue_work_on` / `cancel_work_sync` | 延迟初始化/固件工作队列（如需要） | qcom | 允许 |
| `memcpy` / `memset` / `__stack_chk_fail` | 编译器生成/常规内存操作 | qcom | 允许 |

## 3. 内联/宏 API → 实际符号映射（实现时注意）

| C API（头文件内联/宏） | 展开后的实际符号 | 状态 |
|---|---|---|
| `dev_err()` / `dev_info()` / `dev_warn()` | `_dev_err` / `_dev_info` / `_dev_warn` | 允许 |
| `dev_dbg()` | `__dynamic_dev_dbg`（或空操作） | 允许 |
| `devm_kzalloc()` | `devm_kmalloc` | 允许 |
| `of_property_read_u32()` | `of_property_read_variable_u32_array` | 允许 |
| `of_property_read_bool()` | `of_find_property` | 允许 |
| `device_property_read_u32()` | `device_property_read_u32_array` | 允许 |
| `enable_irq_wake()` / `disable_irq_wake()` | `irq_set_irq_wake` | 允许 |
| `device_init_wakeup()` / `device_may_wakeup()` | `device_set_wakeup_capable` + `device_wakeup_enable/disable`（读位域无符号） | 允许 |
| `input_mt_slot()` | `input_event` | 允许 |
| `input_report_abs()` / `input_report_key()` / `input_sync()` | `input_event` | 允许 |
| `input_abs_set_res()` | `input_alloc_absinfo` | 允许 |
| `msecs_to_jiffies()` | `__msecs_to_jiffies` | 允许 |
| `usleep_range()` | `usleep_range_state` | 允许 |
| `module_i2c_driver()` | `i2c_register_driver` / `i2c_del_driver` | 允许 |

## 4. 明确不可使用（不在 qcom/base/xiaomi 集合内）

| 符号 / API | 状态 | 处理 |
|---|---|---|
| `touchscreen_parse_properties`、`touchscreen_report_pos` | 仅在 `imx` 列表 | 不使用；DT 属性用 `device_property_read_u32()`/`of_property_read_*()` 自行解析，坐标直接上报 |
| `input_mt_assign_slots` | 仅在其它 vendor 列表 | 不使用；FTS521 固件直接给出 touchId（0..9），与 input slot 一一对应 |
| `input_mt_get_slot_by_key` | 不在任何列表 | 不使用 |
| `input_mt_destroy_slots` | 仅在其它列表 | 不需要显式销毁（`devm_input_allocate_device` + `input_mt_init_slots` 生命周期随 input_dev） |
| `register_chrdev` / `unregister_chrdev` | 不在任何列表 | 不使用；本模块不提供字符/过程/sysfs 节点 |
| `devm_add_action` / `devm_add_action_or_reset` | 不在任何列表 | 不使用；错误路径用显式 unwind + devm 资源 |

## 5. 结论

- 触控模块所需全部内核符号均在 `base ∪ qcom ∪ xiaomi` KMI 列表中，无需未导出符号，无需修改符号列表。
- 按阶段 3 规则：**可以继续实现触控模块**（驱动源码 + DT 节点草案见 `docs/modules/touch.md`，节点需用户确认后写入 DTS）。
- 实现完成后由 CI 步骤 `Check vendor module only uses KMI symbols`（`scripts/check_kmi_symbols.sh`）对编译产物 `.ko` 的未定义符号做最终校验；如出现新的未列出符号将按规则 6 停止并报告。

## 6. 实现落地核对（2026-12-20，v1 驱动写入后）

- 实现文件：`vendor_modules/cepheus_touch/cepheus_touch.c`。设计阶段 §2 中的 echo 校验辅助（`ts_wait_echo`/`ts_fw_cmd`）在 v1 中未使用（System Info 走 `LOAD_DATA` 直接写 + framebuffer header 轮询），固件加载符号（`request_firmware*`/`release_firmware`）在 v1 中未引用（用户授权“看着办”，v1 不加载固件）。
- v1 相对 §2 新增引用的符号（均已在 `base ∪ qcom ∪ xiaomi` 中确认）：
  - `complete_all` —— resume 回调唤醒等待中的 IRQ 线程（`qcom` 列表）。
  - `___ratelimit` —— `dev_warn_ratelimited()`/`dev_err_ratelimited()` 内联展开（`qcom` 列表；`__ratelimit` 宏映射到 `___ratelimit`）。
- 其余实际引用符号与 §2 列表一致：模块样板（`module_layout`、`i2c_register_driver`、`i2c_del_driver`）、`i2c_transfer`、OF/device 属性（`device_property_present`、`device_property_read_u32_array`）、GPIO/regulator、`devm_request_threaded_irq`、`enable_irq_wake`/`disable_irq_wake`→`irq_set_irq_wake`、`device_init_wakeup`→`device_set_wakeup_capable`/`device_wakeup_enable`/`device_wakeup_disable`、`pm_stay_awake`/`pm_relax`/`pm_wakeup_event`→`pm_wakeup_dev_event`、input MT（`devm_input_allocate_device`、`input_set_capability`、`input_set_abs_params`、`input_mt_init_slots`、`input_mt_report_slot_state`、`input_mt_sync_frame`、`input_register_device`、`input_unregister_device`、`input_event`、`input_alloc_absinfo`）、`devm_kmalloc`/`devm_kzalloc`、`mutex_lock`/`mutex_unlock`、`usleep_range_state`、`ktime_get`、`__msecs_to_jiffies`、`wait_for_completion_timeout`、`complete_all`、`___ratelimit`、`_dev_err`/`_dev_warn`/`_dev_info`/`__dynamic_dev_dbg`/`dev_err_probe`、`memcpy`/`memset`、`__stack_chk_fail`。
- 实际未定义符号清单以 CI 步骤 `Check vendor modules only use KMI symbols` 输出的 `llvm-nm -u cepheus_touch.ko` 校验为准；若出现未在 `base ∪ qcom ∪ xiaomi` 的符号，按规则 6 停止并报告。
