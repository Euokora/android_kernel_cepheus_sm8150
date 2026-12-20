# 阶段 3：触控模块 v1 实现（FTS521 vendor 模块 + DT/binding + CI）

- 日期：2026-12-20
- 依据：用户确认 DT 节点草案（“按草案写入”）；关于挂起策略用户指出“触控屏应该不会断电，不然无法点击屏幕亮屏，可以看看 4.14 旧内核怎么做”→ 已按 4.14 `drivers/input/touchscreen/xiaomi/fts_521/fts.c` 的不断电 + 低功耗手势扫描 + 双击 `KEY_WAKEUP` 设计实现；固件加载由我决定，v1 不加载固件。

## 修改文件

1. `ack-6.18/Documentation/devicetree/bindings/input/touchscreen/st,fts.yaml`（新增）
   - 自写 binding：`compatible = "st,fts"`、`reg`、`interrupts`、`reset-gpios`、`vdd-supply`、`avdd-supply`、`touchscreen-max-contact-count`（uint32 1..10，默认 10）、`wakeup-source`；引用 `touchscreen.yaml`；`unevaluatedProperties: false`。
2. `ack-6.18/arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`
   - 新增 `vreg_touch_vddio`（fixed regulator，TLMM 84，1.8 V，startup-delay 4000 µs）；`regulators-1` 增加 `vdd-l1-l8-supply` 与 `vreg_l1c_1p8: ldo1`（1.8 V，HPM）；`&tlmm` 增加 `touchscreen_active`/`touchscreen_int_sleep`/`touchscreen_reset_sleep`；启用 `&qupv3_id_2`、`&i2c17`（400 kHz）并加入 `touchscreen@49`（`st,fts`，IRQ TLMM122 level-low，reset-gpios TLMM12 ACTIVE_LOW，vdd/avdd，pinctrl default/sleep，1080×2340，10 触点，wakeup-source）。
3. `vendor_modules/cepheus_touch/{cepheus_touch.c,Kbuild,Makefile}`（新增）
   - 6.18 模型重写：i2c_driver、devm regulator/gpio/input/irq；10 slot `INPUT_MT_DIRECT`；threaded IRQ（IRQF_ONESHOT）+ mutex；FIFO 事件解析（enter/motion/leave/gesture/error）；完整 suspend/resume（不断电；suspend 进入手势低功耗扫描 + enable_irq_wake；resume 先排空 FIFO 上报 `KEY_WAKEUP` 再复位并恢复 active scan；suspend 窗口 IRQ 线程有界等待 resume 完成量）；错误路径回滚；KMI-only。
4. `.github/workflows/build-gki.yml`
   - 构建 `vendor_modules/cepheus_dummy` 与 `vendor_modules/cepheus_touch` 两个外部模块（失败时输出 `::error` 注解 + 日志）；KMI 检查两个 `.ko`；vendor ramdisk 包含 `cepheus_dummy.ko` + `cepheus_touch.ko` 与 `modules.load`（两行）；artifacts 纳入 `cepheus_touch.ko`。
5. 文档/记忆：
   - `docs/modules/touch.md`（按 4.14 事实重写 PM 策略、记录已写入的 DT/binding 与 v1 实现/验证状态/风险）；
   - `docs/kmi-used-symbols.md` §6（实现落地核对：新增 `complete_all`、`___ratelimit`；未用固件符号）；
   - `docs/dt-bindings.md`（新增 binding 与节点记录）；
   - `memory/blockers/touch-v1-device-validation.md`；
   - `docs/changelog/2026-12-20-phase3-touch-v1.md`（本文件）。

## 验证

- 本地：`git diff --stat` 与 `scripts/verify_kernel_tree.sh`（内核树完整性）；本地不做完整编译（规则 19/20）。
- CI（推送后运行）：Image + modules + DTB 构建、`dtbs_check`（新节点 + `st,fts.yaml`）、`cepheus_touch.ko` 编译、KMI 符号检查、vendor ramdisk 打包。
- 真机（待用户）：probe 日志、10 点触摸、关屏/亮屏/双击唤醒与 suspend/resume 循环。

## 质量自检

- 错误路径：probe 每步 fail → 逆序关闭 avdd/vdd；I2C 3 次重试；复位 3 次；FIFO/数据/完成量等待均有界（`ktime` deadline 或 500 ms 超时）；无 `|| true`、无忙等、无无限重试。
- 资源：全部 `devm_*`（regulator、gpio、input、IRQ、内存）；remove 中 `disable_irq` 后停扫描/释放触点/断电；无全局/静态 GPIO 数组/board 文件。
- 并发：`ts->lock` mutex 覆盖 I2C/模式切换/输入上报；IRQ 线程与 PM 回调、remove 串行；IRQ 线程等待完成量时不持锁。
- DT：新节点与新 binding 同步提交，`dtbs_check` 由 CI 验证；属性名称/单位来源见 `docs/modules/touch.md` §3。
- KMI：仅使用 KMI 符号（`docs/kmi-used-symbols.md`）；CI `check_kmi_symbols.sh` 验证 `.ko`；未修改 `gki/aarch64/symbols`。
- 触碰规则：未启用 SUSFS/KPM；未复制 4.14/qaz 驱动代码（仅提取协议常量与流程事实）；未 `git push --force`。
- 不满足项（写入 blocker）：v1 不含固件加载与 CRC/CX/panel init，若真机 sensing 不生效需决策固件方案。

## CI 结果（一次通过）

- run `50560959092`（head `bebec2e221a3`），结论 **success**，耗时约 26 分钟（00:44:16Z → 01:10:17Z，job `156011178618`）。
- 步骤结果：Build Image/modules/DTB ✅；kernel.release/UTS/banner = `6.18.39-Euokora-bebec2e221a3` ✅；
  `dtbs_check`（含 `touchscreen@49` 与新 binding `st,fts.yaml`）✅；
  `Build vendor modules`（`cepheus_dummy` + `cepheus_touch`）✅；
  `Check vendor modules only use KMI symbols`（两个 `.ko`）✅；KMI 符号表未改动 ✅；artifacts 上传 ✅。
- 产物：`kernel-6.18.39-Euokora-bebec2e221a3`（63,601,322 bytes；含 Image、System.map、config、modules tar、
  cepheus dtb、`cepheus_dummy.ko`、`cepheus_touch.ko`、含两模块的 `vendor-ramdisk-modules-*.cpio.gz`、build log）。
- 备注：本地未编译（规则 19/20）；驱动源码为一次写入即通过编译与 KMI 校验。下一步为真机验证（见 `memory/blockers/touch-v1-device-validation.md`）。
