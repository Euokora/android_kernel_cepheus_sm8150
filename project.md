# 项目：Xiaomi Mi 9 (cepheus) ACK 7.3 LTS GKI 移植

## 背景与目标

- 设备：Xiaomi Mi 9，代号 cepheus，SoC 为 SM8150（A-only 旧分区布局：独立的 `boot` 与 `dtbo` 物理分区 + retrofit 动态分区 `super`，无 `init_boot` / `vendor_boot`，无 A/B slot）。
- 目标内核：Android Common Kernel `android18-7.3-lts`（Linux 7.3 LTS）。工作目录 `ack-7.3/`。
  - 原 `ack-6.18/` 基线（android17-6.18，6.18.39）已于 2026-12-26 退役移除；历史改动见 `docs/`、`memory/` 与 git 历史。
- 最终目标：启动 Android ROM，尽可能适配硬件，并内置 root 能力（BakaSU，**LKM 模块方式**，非内置进 Image）。
- 远程仓库：https://github.com/Euokora/android_kernel_cepheus_sm8150
- 项目开源至 GitHub，**所有构建（Image、vendor/内核模块、dtbs_check、AnyKernel3 打包）一律通过 GitHub Actions 完成，禁止本机编译**。
- 驱动策略：尽可能重写为符合 7.3 驱动模型的 vendor 模块，不依赖 4.14 驱动的向下兼容加载。
- 内核树洁净基线原则：`ack-7.3/` 只保留 ACK 上游 + 板级必需的最小改动（DTS/binding、EA8076 面板驱动、u_serial 调试缓冲，见当前状态清单）；其余硬件驱动和 root 方案一律以模块形式存在（`vendor_modules/` 或 `third_party/`），不进入内核树，也不引入内联 KSU 钩子。
- BakaSU 策略：不在内核树内、不内置进 Image。BakaSU 上游 `kernel/` 快照（GPL-2.0-only）作为独立第三方目录放在 `third_party/bakasu/`，由 GitHub Actions 以外部模块方式针对内核构建产物编译出 `third_party/bakasu/kernelsu.ko`（`KBUILD_MODPOST_WARN=1`，保留未导出符号）；可加载性由 BakaSU 侧的 `lkmloader`（`packaging/lkmloader/`，原创 no-libc 静态 aarch64 程序，GPL-3.0-or-later）提供：在可选 `-bakasu` AnyKernel3 zip 中，`anykernel.sh` 把原 first-stage `/init` 保存为 `/init.real`、以 `lkmloader` 作为 `/init`，并把 `kernelsu.ko` 放到 ramdisk 根 `/kernelsu.ko`；`lkmloader` 挂载 `/proc`、按 `/proc/kallsyms` 把 `kernelsu.ko` 的 `SHN_UNDEF` 符号改写为 `SHN_ABS` + 运行时地址后 `init_module`，再 `execve` `/init.real`。普通 zip 不含 BakaSU 与 `/init` 替换。
- 明确不启用：SUSFS、KPM。

---

## 当前状态（2026-12-27）

- 基线迁移完成：`ack-6.18/` 已移除，`ack-7.3/`（`android18-7.3-lts`，7.3.6，commit `eeb97cbfb69f`）已导入，`scripts/verify_kernel_tree.sh` PASS。
- 阶段 4 批次 1（树内驱动启用：板级 DTS + `cepheus.config` + 模块打包，不改驱动源码，详见 `docs/modules/batch1-peripherals.md`）：
  - 按键：`gpio-keys`（PM8150 GPIO6 音量上、TLMM97 AI 键）+ `pon_pwrkey`/`pon_resin`（`CONFIG_INPUT_PM8941_PWRKEY=y`，内建）。
  - LED：`&pm8150l_flash`（白/黄闪光灯）+ `&pm8150l_lpg`（红色状态灯），`CONFIG_LEDS_QCOM_FLASH=m`、`CONFIG_LEDS_QCOM_LPG=m`。
  - NFC：`&i2c9` `nxp,nxp-nci-i2c`（TLMM47 IRQ、48 firmware、103 enable），`CONFIG_NFC_NXP_NCI_I2C=m` 等。
  - WiFi：`&wifi`（`qcom,wcn3990-wifi`，ath10k SNOC），`CONFIG_WLAN_VENDOR_ATH=y`、`CONFIG_ATH10K_SNOC=m`；补充 PM8150/PM8150L LDO 1a/7a/2c/11c。
  - Bluetooth：`&uart13` `qcom,wcn3998-bt`（hci_qca），`CONFIG_BT_HCIUART_QCA=y`、`CONFIG_BT_HCIUART=m`。
  - 模块注入：workflow 用 `depmod`/`modprobe --show-depends` 解析依赖闭包并生成 `dist/ramdisk_modules/cepheus-modules.load`，AnyKernel3 把闭包 `.ko` 放入 ramdisk `/lib/modules/`，由 `anykernel.sh` 按依赖顺序追加到 `modules.load`。
  - 运行时阻塞：WiFi/BT/remoteproc 等固件在 first-stage init（`/vendor` 挂载前）不可用；WiFi/NFC/BT 的 Android HAL 兼容性待 ROM 移植阶段解决，见 `memory/blockers/ack73-feature-runtime-firmware.md`。
  - CI run `51978980141`（提交 `50d473523`）：配置断言、Image/modules/DTB 构建、`dtbs_check`、vendor modules 全部通过；失败在 BakaSU modpost（69 个未导出符号，KernelSU LKM 设计使然，见 `memory/discoveries/bakasu-lkm-loader.md`）。已按用户决定：模块符号门禁改用 `out/Module.symvers` 对照（`scripts/check_module_symbols.sh`），BakaSU 用 `KBUILD_MODPOST_WARN=1` 产出 `kernelsu.ko`。CI run `51992706391`（提交 `9d8aca927`）与 `51995429048`（提交 `5ec57703b`）**全部步骤通过**，产出 `kernel-7.3.6-Euokora-9d8aca927124`（约 129.8 MB，普通卡刷包 `cepheus-AnyKernel3-7.3.6-Euokora-9d8aca927124.zip` 含触控与 WiFi/BT/NFC/LED 内建模块，不含 BakaSU；`kernelsu.ko` 仅作 artifact）。
  - BakaSU LKM 适配（2026-12-27 已通过 CI run `52033882720`，提交 `6a3582d41`）：新增原创 freestanding C 加载器 `packaging/lkmloader/lkmloader.c`（静态 aarch64，AOSP clang `-nostdlib -static -no-pie -fuse-ld=lld`，CI 校验 ET_EXEC/EM_AARCH64/无 INTERP/DYNAMIC），workflow 产出 `dist/lkmloader` 与 `cepheus-AnyKernel3-${KVER}-bakasu.zip`（`lkmloader` 作为 `/init`、原 `/init`→`/init.real`、ramdisk 根 `kernelsu.ko`）；普通 zip 不变。CI artifact `kernel-7.3.6-Euokora-6a3582d414d7`（约 156.7 MB，含两个 zip）；真机测试建议先刷普通包验证批次 1，再单独测试 `-bakasu` 包（模块在 7.3 上的运行时兼容性待验证，刷前确认备份）。

- `ack-7.3/` 内保留的板级必要改动（洁净基线之外的唯一例外）：
  - `arch/arm64/boot/dts/qcom/sm8150.dtsi`：standalone ICE 节点、UFS `power-domains = <&gcc UFS_PHY_GDSC>`、`qcom,ice`、`ice crypto@1d90000`（`refgen` 与 DSI `refgen-supply` 7.3 上游已有）；
  - 板级 DTS：`arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`（reserved-memory、regulator、UFS/USB/Type-C、触控 FTS521、显示 EA8076 panel、ramoops、RPMh/ICC 等）；
  - 驱动/绑定：`panel-samsung-ea8076-f1mp.c` + panel Kconfig/Makefile + binding（内建，首屏/DRM_CLIENT_LOG 需要早于 ramdisk 模块加载；已适配 7.3 的 `devm_drm_panel_alloc` / `devm_mipi_dsi_attach` API）、`st,fts.yaml`、`qcom,ufs.yaml`/`qcom,inline-crypto-engine.yaml`/`qcom.yaml` 增补；
  - `drivers/usb/gadget/function/u_serial.c`：g_serial console 回放缓冲 128 KiB（仅调试用途，保留早期启动日志）；
  - `scripts/setlocalversion`：项目内核版本命名 `<版本>-Euokora-<12位HEAD>` 钩子（`memory/decisions/2026-12-19-kernel-naming.md`；7.3 迁移时漏迁，CI run `51967060299` 暴露后已补回）。
- 内核树外模块：
  - `vendor_modules/cepheus_touch/`（FTS521 触控，外部模块，KMI 校验）；
  - `vendor_modules/cepheus_dummy/`（构建/装载骨架验证）；
  - `third_party/bakasu/`（上游 `kernel/` 快照，GPL-2.0-only；外部 LKM，`make -C ack-7.3 O=out M=third_party/bakasu CONFIG_KSU=m CONFIG_KSU_TRACEPOINT_HOOK=y CONFIG_KSU_MULTI_MANAGER_SUPPORT=y modules` 产出 `kernelsu.ko`）；
  - `packaging/lkmloader/`（BakaSU LKM 用户态加载器，原创 GPL-3.0-or-later，不进内核树；见 `packaging/lkmloader/README.md`）。
- `ack-7.3/drivers/kernelsu/` 已移除，`drivers/Kconfig` 与 `drivers/Makefile` 已还原为上游；`cepheus.config` 不再含 `CONFIG_KSU*`；workflow 断言 `ack-7.3` 内无 `kernelsu` 路径/钩子，且 `.config` 中无 `CONFIG_KSU*`。
- CI 记录：7.3 首次构建 run `51962330998` 在面板驱动处失败（Linux 7.3 移除 `drm_panel_init`，改用 `devm_drm_panel_alloc()`），已修复；run `51967060299`（清洁基线提交 `72441916c`）**Image/modules/DTB 构建成功**，但在 `Check kernel.release matches expected` 失败——7.3 迁移时漏迁 `scripts/setlocalversion` 命名钩子（release 变成带 `-4k` 的旧拼接），已补回并本地验证输出 `7.3.6-Euokora-72441916c50c`；BakaSU 移出内核树与 out-of-tree 构建步骤已加入 workflow，待下一次 CI 验证。
- 7.3 KMI 列表现状与阻塞（需决策）：`android18-7.3-lts` 的 `gki/aarch64/symbols/` 仅含 `base`/`db845c`/`desktop`/`kunit`/`virtual_device`（约 3.8k 符号，缺少 6.18 时的 qcom/xiaomi 等 vendor 列表）。旧 6.18 `cepheus_touch.ko` 回测显示 `__mutex_init`/`pm_stay_awake`/`pm_relax` 不在该列表（7.3 源码中 `mutex_init()` 已改为调用导出的 `mutex_init_generic`；`pm_stay_awake`/`pm_relax` 仍为 `EXPORT_SYMBOL_GPL`）。现有 KMI 门禁按此不完整列表会误报，详见 `memory/blockers/ack73-kmi-symbol-list-gap.md`。
- 6.18 基线的真机经验（仍适用于 7.3 调试）：
  - 已打通：内核启动 banner、USB g_serial 串口控制台（`console=ttyGS0`，`ttyGS0` 在 PC 上枚举为 CDC ACM）、DRM 启动日志到屏幕（`DRM_CLIENT_LOG`）、UFS power-domain 修复后不再 link startup failed。
  - 未解决阻断：first-stage init 因 `/dev/block/by-name/system` 不存在而 `InitFatalReboot` 循环重启；重新诊断表明 0.129s→6.838s 约 6.7 秒的早期内核日志被 8 KiB 串口缓冲丢弃，根因尚未坐实（128 KiB 缓冲改动已提交）。详见 `memory/blockers/boot-image-validation.md`。
- 设备：原厂 4.14 ROM（`CP2A.260605.016` / `4.14.357-XTurbo-v3.0`），adb root 可用，可进行真机调试。
  - 刷前备份：`E:/Cepheus/artifacts/backup-20261226/boot-backup-cepheus-20261226.img`、`dtbo-backup-cepheus-20261226.img`（与 12-20 备份 SHA-256 一致）。

---

## 参考源与仓库（只读参考，不得修改）

### ACK 7.3 源码（工作区内的 ack-7.3/）

- 角色：SoC 级骨架、DT binding 规范、KMI 符号边界、构建规则。
- 使用方式：所有 SoC 级驱动（GCC、RPMh、PDC、pinctrl、UFS 控制器、CAMSS 核心、MDSS 核心、PCIe、USB 控制器）直接使用，不重写；只在其上做板级 DTS 描述和 vendor 模块。
- 关键路径：`arch/arm64/boot/dts/qcom/sm8150.dtsi`、KMI 符号列表（路径以 `ack-7.3/` 实际为准，见 `memory/discoveries/kernel-baseline.md`）、`Documentation/devicetree/bindings/`。

### 4.14 downstream 内核（LineageOS android_kernel_xiaomi_sm8150 或同类）

- 角色：板级硬件事实与 Linux 框架对接旁证。
- 提供：pinctrl 映射、regulator 供电关系、GPIO 编号、中断引脚、reserved-memory、vendor power_supply 属性、NFC 引脚映射等。
- 不提供：驱动主体实现。4.14 的 probe、电源管理、中断模型与 7.3 差异过大，禁止直接改编为 vendor 模块。
- 使用方式：提取数值/时序/映射写入 `docs/` 或 `memory/discoveries/`，再按 7.3 binding 和驱动模型重写。

### Windows 驱动仓库（XiaoMi9-Drivers）

- 角色：硬件寄存器级事实与功能状态清单，独立于高通 BSP 的交叉验证源。
- 状态清单价值：Status 页直接给出各硬件在 Windows 下的可用性，是优先级排序依据。
- 已知可用：UFS、GPU、触摸、音频（扬声器/听筒/麦克风）、蜂窝数据、WiFi/BT、传感器（加速度计/陀螺仪/磁力计/光线）、充电与电池（慢充可用）、无线充电（慢充可用）。
- 已知不可用：指纹、NFC。
- 硬件事实价值：寄存器初始化序列、上电时序、面板型号（Samsung EA8076-F1mp-cmd / EA8076-F1p2-cmd 等）、codec 配置、充电 IC 配置。
- **触摸驱动的已知缺陷**：仅支持最高 2 点触摸；Windows 电源管理下关屏断电后触摸失效需重启重新驱动。这两点说明其多点协议和 PM 序列不完整，不能照搬。
- 使用方式：作为寄存器初始化与硬件时序的参考源；框架对接、多点协议、PM 路径以 mainline input 框架和 4.14 Linux 触摸驱动为准。

### Mainline 7.3 / 6.18 补丁与近机型移植

- 角色：SM8150 上游进展跟踪。
- 已推进：CAMSS（摄像头 SoC 侧平台数据与 CSI2 DPHY）、MDSS vsync 时钟修复、PDC 中断清理、cepheus 初始板级支持（reserved-memory、debug UART、simple-framebuffer、gpio_keys、regulator 等）。
- 使用方式：SoC 侧描述参考 mainline，板级差异通过 vendor 模块补充。

### qaz6750/android_kernel_xiaomi_sm8150（5.4 QGKI 尝试）

- 角色：架构可行性参考，不是实现蓝本。
- 价值：验证了 cepheus 硬件拓扑在 GKI vendor 模块架构下可描述；其 vendor_boot 模块清单和 modules.load 依赖顺序可作为阶段 2 的旁证。
- 禁止使用：驱动代码（它通过向下兼容加载 4.14 驱动来驱动指纹等，锁死升级路径）；UFS 节点描述（不要复制其 DTS）。

### 相近 SM8150 机型源码（guacamole、vayu、davinci 等）

- 角色：板级差异参考与 binding 使用样例。
- 使用方式：当 cepheus 的某个硬件在 mainline 或 4.14 中没有明确描述时，可参考相近机型的 DTS 和移植讨论；结论写入 `memory/discoveries/` 并注明来源。

### BakaSU（LKM 模块方式）

- 角色：root 方案，内核树外 LKM。上游内核侧源码（`kernel/` 目录，GPL-2.0-only）放在 `third_party/bakasu/`（不进入 `ack-7.3/`），由 GitHub Actions 以外部模块方式针对 `ack-7.3` 构建产物编译为 `third_party/bakasu/kernelsu.ko`；加载由 `packaging/lkmloader/lkmloader.c` 实现（原创 freestanding C，协议兼容 BakaSU `userspace/ksuinit`），仅打包进可选 `-bakasu` AnyKernel3 zip：ramdisk 根 `/kernelsu.ko` + `lkmloader` 作为 `/init`（原 `/init` 存为 `/init.real`），不写入 `modules.load`。普通 zip 不含 BakaSU。
- 编译方式：`make -C ack-7.3 O=out ARCH=arm64 LLVM=1 M=third_party/bakasu CONFIG_KSU=m CONFIG_KSU_TRACEPOINT_HOOK=y CONFIG_KSU_MULTI_MANAGER_SUPPORT=y modules`；`CONFIG_KSU*` 仅是 Kbuild 的 make 变量，内核 `.config` 与 `ack-7.3` 中不存在 `CONFIG_KSU*`。
- 钩子模式：Tracepoint Syscall Redirect（`CONFIG_KSU_TRACEPOINT_HOOK=y`，GKI 2.0 5.10+ 默认且 LKM 模式唯一支持）。
- 许可证：`kernel/` 目录 GPL-2.0-only（与内核兼容）；`kernel/` 以外部分 GPL-3.0-or-later（不得进入内核树）。uapi 头文件逐文件 SPDX 为 GPL-2.0-only WITH Linux-syscall-note，随 BakaSU 源码放在 `third_party/bakasu/` 内（见 `memory/decisions/2026-12-19-bakasu-uapi-headers.md`）。
- 明确关闭：SUSFS、KPM。

---

## 硬性规则

以下规则未经用户明确确认不得违反：

1. 工作区根目录下有已提交的完整内核源码目录 `ack-7.3/`。所有内核代码修改只能在这个目录内进行。

2. `ack-7.3/` 是浅克隆工作树；基线 commit hash 记录在 `memory/discoveries/kernel-baseline.md`。**GitHub Actions workflow 只能使用仓库内已提交的源码，禁止在 workflow 中 clone/fetch/curl 内核源码或补丁并在构建时动态应用**。

2a. 禁止执行 `rm -rf .git`、`git init` 或任何会重建仓库历史的操作。基线 commit 的 author 保持上游原样，不得修改。

2b. 新 commit 的 author 和 committer 使用仓库配置的 `AEBC08 <743727279@qq.com>`。如果应用他人 patch 或参考代码，使用 `git commit --author` 保留原作者，committer 仍为 `AEBC08 <743727279@qq.com>`。commit message 必须包含：做了什么 + 验证结果。禁止无意义的 commit message（如 update、fix、wip）。

2c. 不要自动 push 到 GitHub；push 由用户手工执行。远程仓库地址为 https://github.com/Euokora/android_kernel_cepheus_sm8150 。

3. 你可以使用网络搜索/查阅下游内核、mainline 补丁、相近机型源码、BakaSU 文档作为参考，但结论必须记录到 `memory/references/` 或 `memory/discoveries/`，然后手工移植到 `ack-7.3/` 中。不得在脚本或 workflow 中隐式拉取并 patch。

4. 每次会话先做只读侦察，输出发现和计划，等待用户确认后再修改代码。未经确认不得写入 `ack-7.3/`、`device/`、`vendor_modules/`。

5. 修改前必须阅读目标文件和相关 binding 文档。禁止凭记忆猜测 7.3 的 API 或 DT 属性。

6. 每个 vendor 模块必须只使用当前 KMI 符号列表中的符号。如果发现需要的符号未导出，停止并报告，不要修改符号列表来绕过。

7. 失败即停。编译错误、dtbs_check 失败、模块加载报错、probe 失败，先报告完整错误，不要连续盲目重试。

8. 鼓励频繁的本地 git 提交：每完成一个可独立验证的小步骤（一个 DTS 节点修正、一个驱动骨架、一次成功的编译），就执行一次 git commit，提交信息写明做了什么 + 验证结果。回退时使用 git revert 或 git reset --hard 到上一个已知良好提交。不要等到阶段结束才提交。

9. 代码风格遵循 Linux kernel coding style，DT 节点必须通过 dtbs_check。驱动重写时禁止保留 4.14 的 board 文件、全局 clock 数组、硬编码 GPIO；资源一律通过 DT 和 devm_* 获取。

10. **BakaSU 以 out-of-tree LKM 方式集成，`ack-7.3/` 保持 ACK 洁净基线**：
    - BakaSU 上游 `kernel/` 快照（GPL-2.0-only）位于 `third_party/bakasu/`，禁止复制、软链或 vendored 进 `ack-7.3/`；禁止修改 `ack-7.3/drivers/Kconfig`、`ack-7.3/drivers/Makefile` 接入 kernelsu。
    - `ack-7.3/` 中不得存在 `drivers/kernelsu/`；内核 `.config` 与 `device/xiaomi/cepheus/cepheus.config` 中不得出现任何 `CONFIG_KSU*`。
    - GitHub Actions 以外部模块方式编译 `third_party/bakasu/kernelsu.ko`（make 变量 `CONFIG_KSU=m CONFIG_KSU_TRACEPOINT_HOOK=y CONFIG_KSU_MULTI_MANAGER_SUPPORT=y KBUILD_MODPOST_WARN=1`）；它保留未导出符号，禁止加入 `modules.load`/普通 insmod，只能通过 `lkmloader`（用户态 `/proc/kallsyms` 重写符号表后 `init_module`，再交回 `/init.real`）加载；`lkmloader` 源码在 `packaging/lkmloader/`（原创 GPL-3.0-or-later，不进入内核树），且仅出现在可选 `-bakasu` AnyKernel3 zip 中。
    - 不启用 SUSFS，不实现 KPM。
    - `ack-7.3/` 内只允许板级必需改动：DTS/DTSI、binding、EA8076 面板驱动（首屏/DRM_CLIENT_LOG 需内建）、`u_serial.c` 128 KiB 调试缓冲；其余驱动和功能一律以模块（`vendor_modules/` 或 `third_party/`）形式实现。

11. 阶段 0/每次基线变更必须运行 `scripts/verify_kernel_tree.sh` 并贴出完整输出。任何一项检查失败，停止、报告失败项，不得继续后续阶段。

12. 项目开源至 GitHub 并用 Actions 构建。所有新增代码必须是你重写的或来自 GPLv2 兼容来源；禁止把 Windows 驱动仓库或 4.14 vendor 源码的代码片段直接复制进仓库，只能复制你自己重写的实现，参考来源以文档摘录形式放在 `references/` 或 `docs/` 并注明 URL。

13. BakaSU 源码/头文件接入前必须核实许可证兼容性；如有 `kernel/` 以外的新增源码文件，停止并报告路径，等待用户确认。

14. 每次修改后输出：修改的文件列表、`git diff --stat`、构建/验证命令及结果、下一步建议，并将本次决策/发现/阻塞写入 `memory/` 对应分类。

15. 代码质量不可妥协。禁止“能跑就行”“先凑合后面再优化”的实现方式。每个模块第一次提交就必须满足完整质量标准：错误路径完整、资源释放正确、并发安全、电源管理路径完整、DT binding 合规、KMI 符号合规、无魔法数、无硬编码板级信息、无被忽略的返回值。不允许把半成品以“暂时可用”的名义合入。

16. 禁止用 TODO/FIXME 作为完成标志。如果某个功能确实无法在当前阶段完整实现，必须：将节点保持 `status = "disabled"` 或模块不注册；在 `memory/blockers/` 中写明缺失项、原因、需要用户决策的点；等待用户确认后再决定是否以最小功能合入。不得先合入一个会破坏 suspend/resume、会泄漏资源、或只支持部分硬件的版本，再声称“后续优化”。

17. 禁止以下“快速跑通”手段：忙等/轮询代替中断、忽略 devm_* 错误、在 probe 中无限重试、用全局变量绕过 DT、复制 4.14 board 文件、保留 vendor 私有头文件、禁用 dtbs_check 警告、扩大 KMI 符号列表、用 `|| true` 让构建通过。发现任何一条，停止并报告。

18. 每个可提交的 commit 必须附带“质量自检”结果，至少覆盖：错误路径是否覆盖、资源是否 devm 管理、中断是否为 threaded IRQ、suspend/resume 是否实现或有明确 blocker、DT 节点是否过 dtbs_check、模块是否只使用 KMI 符号。自检结果写入 commit message 或 `docs/changelog/`。

19. 开发环境是 Windows + WSL2，物理内存 8 GB，机器性能有限。**禁止在本地编译内核/模块**；本地只允许：读代码、写代码、单文件语法检查、git 操作、文档撰写。完整 Image 构建、vendor 模块 .ko 编译、BakaSU `kernelsu.ko` 构建、vendor ramdisk/AnyKernel3 打包一律通过 GitHub Actions 完成。

20. 本地若不涉及编译，仅做 git/文档/脚本语法检查；如需单文件检查必须显式限制并行度（make -j1）。任何命令如果预计内存峰值超过 4 GB，不要在本地执行。

---

## Git 配置与提交规范

仓库根目录的 git 配置：

```bash
git config user.name "AEBC08"
git config user.email "743727279@qq.com"
```

- 所有新 commit 的 author 和 committer 默认为 `AEBC08 <743727279@qq.com>`
- 基线 commit 保持上游 author 和 hash，不 amend、不 rebase、不修改
- 应用他人 patch 时，用 `git commit --author="原作者 <email>"` 保留原作者，committer 仍为 AEBC08
- commit message 格式：`<子系统或模块>: <做了什么> — <验证结果>`，例如 `dts: cepheus: enable UFS with standalone ICE — dtbs_check passed`
- 禁止 `git push --force` 到已推送的远程分支，除非用户明确要求
- 不要在 `ack-7.3/` 内执行 git push；push 在项目根目录由用户执行
- 远程仓库地址：https://github.com/Euokora/android_kernel_cepheus_sm8150

---

## 内核命名规则（构建产物标识）

构建产出的内核版本字符串必须遵循以下格式：

`<内核版本>-Euokora-<git提交ID节选>`

例如：`7.3.6-Euokora-a1b2c3d4e5f6`

实现要求：

- 在构建配置中通过 `CONFIG_LOCALVERSION` 或 `scripts/setlocalversion` 设置，确保 `uname -r` 和内核 banner 显示该格式。
- `<内核版本>` 取自 `ack-7.3/Makefile` 的 VERSION、PATCHLEVEL、SUBLEVEL。
- `<git提交ID节选>` 取 **12–16 位**短哈希，默认使用 12 位，通过 `git rev-parse --short=12 HEAD` 获取；如需更长，使用 `--short=16`。文档中统一称“提交 ID 节选”。
- 该命名规则适用于所有构建产物（Image、vendor 模块等），并在 Actions workflow 的产物命名中体现。
- 在 `memory/decisions/` 中记录该命名规则的实现方式，包括选用的短哈希长度（12 或 16）和理由。

---

## 仓库结构

```
cepheus-gki/
├── ack-7.3/                   # ACK 基线，仅保留板级必需最小改动
├── references/                # 只读参考，AI 不得修改
│   ├── downstream-4.14/       # 4.14 关键 DTS/驱动片段
│   ├── windows-drivers/       # Windows 驱动仓库的硬件事实摘录
│   └── mainline-patches/      # 上游补丁文本，供阅读
├── device/xiaomi/cepheus/     # 板级配置片段（cepheus.config）等
├── vendor_modules/            # 重写的 vendor 驱动模块（触控、dummy 等，外部模块）
├── third_party/bakasu/        # BakaSU 上游 kernel/ 快照（GPL-2.0-only，树外 LKM）
├── packaging/anykernel3/      # AnyKernel3 卡刷包工具与脚本
├── memory/                    # 跨会话长期记忆
│   ├── decisions/             # 为什么这样做
│   ├── discoveries/           # 硬件事实与验证结果
│   ├── blockers/              # 当前卡住的事项
│   └── references/            # 关键源码摘录与结论摘要
├── docs/                      # 硬件事实表、DT binding 记录、changelog
├── scripts/                   # 只做构建、验证、打包
└── .github/workflows/         # Actions 构建
```

---

## memory 使用规则

`memory/` 是跨会话的长期记忆，不是日志倾倒场。每次只记录未来会改变决策或避免重复踩坑的信息。

- `memory/decisions/`：记录为什么这样做。
- `memory/discoveries/`：记录从网络、下游源码、Windows 驱动中提取的硬件事实。每条必须注明来源 URL 或仓库路径，可复现。
- `memory/blockers/`：记录当前卡住、需要用户决策或等待外部条件的事项。
- `memory/references/`：存放关键源码片段、binding 文档摘录、相近机型移植结论摘要。只存摘录和结论，不存整仓源码。

写入时机：阶段开始时先读 `memory/` 对应分类；阶段结束时只追加真正有长期价值的一两条，不要每步都写。

---

## 代码质量标准（不可妥协）

### 驱动实现

- 所有可能失败的调用必须检查返回值；错误路径必须释放已获取资源，使用 devm_* 或显式 unwind。
- probe 必须可失败、可重入；不得在 probe 中忙等、无限循环、或依赖未就绪的固件。
- 中断必须使用 threaded IRQ（除非硬件明确要求 hardirq），并正确处理 IRQF_ONESHOT、唤醒源和 suspend 期间的屏蔽/恢复。
- 必须实现与硬件时序相关的 suspend/resume；关屏/亮屏、runtime PM 后设备必须仍可用。如果暂时无法实现，模块不得注册，节点保持 disabled，并写入 blockers。
- 禁止魔法数：寄存器地址、延时、GPIO 号、时钟频率必须来自 DT、宏或 binding 文档，并有注释说明来源。
- 禁止全局状态和跨模块直接函数调用；跨模块交互走标准子系统。
- 禁止保留任何 4.14 的 board 文件、私有头文件、全局 clock 名称数组、硬编码 GPIO。
- 并发安全：中断上下文与进程上下文共享的数据必须有锁或原子操作；不得在持锁时睡眠（除非明确使用 mutex 且路径允许）。
- 每个模块有 `MODULE_LICENSE("GPL")`，Kconfig 中 depends on 明确。
- 模块之间不直接互相调用函数，跨模块交互走 regulator、pinctrl、input、IIO、power_supply、ASoC 等标准子系统。
- 只通过 DT 获取板级资源：devm_regulator_get、devm_clk_get / clk_bulk、devm_gpiod_get、platform_get_irq。禁止静态硬编码 GPIO 号、全局 clock 名称数组、board 文件。

### 设备树

- 每个节点必须有 binding 依据，记录在 `docs/dt-bindings.md`。
- 必须通过 dtbs_check，不引入新警告；不得用 W=1 或忽略警告绕过。
- 板级 DTS 只描述板级差异，SoC 公共部分继承 `sm8150.dtsi`。

### 提交门禁

- 不允许“先合入半成品再优化”。如果当前阶段无法达到上述标准，正确做法是：不注册模块、节点 disabled、写入 `memory/blockers/`，而不是合入一个会破坏电源管理或只支持部分硬件的版本。
- 每个 commit 必须能独立构建通过（或明确标注“依赖 Actions 验证”），且不引入新的 dtbs_check 警告、不引入未导出符号。

---

## 触摸模块的参考边界（重要）

- Windows 触摸驱动仅可作为寄存器初始化序列、上电时序、I2C 通信格式的参考，不得作为多点触摸协议、input 子系统对接、电源管理的蓝本。
- 已知 Windows 触摸驱动存在缺陷：仅支持最高 2 点触摸；Windows 电源管理下关屏断电后触摸失效，需要重启重新驱动。这说明其 PM 序列和触摸报告协议不完整，不能照搬。
- 多点触摸能力以 4.14 Linux 触摸驱动和 GT9886/ST-FTS 硬件规格为准，不得以 Windows 驱动的 2 点上限作为设计约束。实现后必须验证至少 10 点触摸（或按 4.14 驱动实际报告的最大触点数）。
- suspend/resume 必须实现完整：关屏断电后重新上电、复位、重新初始化、恢复中断；亮屏后触摸必须立即可用，不需要重启。验证项包括：关屏→亮屏→触摸可用；runtime PM 后触摸可用；多次循环后无资源泄漏。
- 如果当前阶段无法完成上述 PM 和触点支持，不得注册触摸模块；节点保持 disabled，写入 `memory/blockers/`，等待用户决策。

---

## 当前阶段与推进路线（7.3 基线迁移）

### 阶段 A：基线迁移（进行中）

1. 移除 `ack-6.18/`，拉取 `ack-7.3/`（`android18-7.3-lts`，7.3.6），记录基线 commit 到 `memory/discoveries/kernel-baseline.md`。
2. 更新 `scripts/verify_kernel_tree.sh`（`ack-7.3`、版本 7.3），运行并贴出结果。
3. 核实 7.3 的 KMI 符号列表路径与内容、GKI 配置与符号列表结构。
4. 更新 `.github/workflows/build-gki.yml`（KERNEL_DIR、配置断言、KMI 路径、产物命名等）。

### 阶段 B：板级适配移植

1. 迁移 `sm8150.dtsi` 修改：standalone ICE 节点 + `qcom,ice`、UFS `power-domains = <&gcc UFS_PHY_GDSC>`、`refgen`、DSI `refgen-supply`。
2. 迁移板级 DTS `sm8150-xiaomi-cepheus.dts`（reserved-memory、regulator、UFS/USB/Type-C、触控、面板、ramoops 等）及 `qcom/Makefile` 登记。
3. 迁移 binding 增补：`qcom.yaml`（xiaomi,cepheus）、`qcom,inline-crypto-engine.yaml`、`qcom,ufs.yaml`、`st,fts.yaml`、`samsung,ea8076-f1mp.yaml`。
4. 迁移 `panel-samsung-ea8076-f1mp.c` 与 Kconfig/Makefile；迁移 `u_serial.c` 128 KiB console 缓冲。
5. 复核 `device/xiaomi/cepheus/cepheus.config` 在 7.3 下的配置符号名。
6. 每次改动过 dtbs_check（通过 Actions）；按规则 7 失败即停并报告。

### 阶段 C：BakaSU out-of-tree LKM 化（改动完成，待 CI 验证）

1. BakaSU 上游 `kernel/` 快照放在 `third_party/bakasu/`（GPL-2.0-only，保留 `LICENSE`），不进入 `ack-7.3/`。
2. `ack-7.3/drivers/kernelsu/` 已移除，`drivers/Kconfig` / `drivers/Makefile` 已还原为上游；`cepheus.config` 不再含 `CONFIG_KSU*`；`verify_kernel_tree.sh` 校验洁净基线。
3. workflow 以外部模块方式构建：`make -C ack-7.3 O=out ARCH=arm64 LLVM=1 M=third_party/bakasu CONFIG_KSU=m CONFIG_KSU_TRACEPOINT_HOOK=y CONFIG_KSU_MULTI_MANAGER_SUPPORT=y modules` → `third_party/bakasu/kernelsu.ko`。
4. BakaSU `kernelsu.ko` 不再写入 `ramdisk/lib/modules/` 或 `modules.load`；改为可选 `-bakasu` AnyKernel3 zip：`$AKHOME/lkmloader`（静态 aarch64，workflow 用 AOSP clang 以 `-ffreestanding -nostdlib -static` 构建）+ ramdisk 根 `kernelsu.ko`，`anykernel.sh` 检测到两者时才将 `/init` 备份为 `/init.real` 并把 `lkmloader` 装为 `/init`（幂等；重刷时保留已有 `/init.real`）。`lkmloader` 从 `/proc/kallsyms` 解析/改写全部 `SHN_UNDEF` 符号为 `SHN_ABS`，用 `/ksu_config` + `block_modules=` 参数 `init_module`，随后 `execve` 真 init；任何失败仅打 `/dev/kmsg` 并仍交回真 init。普通 zip 不含 BakaSU、不做 `/init` 替换。
5. KMI 静态门禁按用户决定改为对照 `out/Module.symvers`（`scripts/check_module_symbols.sh`）；BakaSU 的未导出符号由 `lkmloader` 在运行时解决，7.3 符号清单缺口仍见 `memory/blockers/ack73-kmi-symbol-list-gap.md`。
6. 新增 `packaging/lkmloader/{lkmloader.c,README.md}`（原创实现，GPL-3.0-or-later，不复制上游 Rust 代码），许可证与路径已按规则 13 报告；`third_party/bakasu/` 仍只含上游 `kernel/` 快照。

### 阶段 D：构建与真机验证

1. 通过 GitHub Actions 构建 Image/modules/DTB/AnyKernel3（不允许本机编译）。
2. 真机调试前备份 boot/dtbo（已备：`backup-20261226/`）。
3. 刷入 AnyKernel3 / fastboot boot 镜像，抓 `ttyGS0` 串口日志定位 first-stage init 与 UFS 时序问题。
4. 逐硬件补齐：触控 → 显示 → 充电/电池 → 传感器 → 音频 → 连接性 → Modem 等。

### 阶段 E：硬件驱动移植（进行中）

1. 批次 1（已实现，待 CI 验证）：按键、LED（flash/LPG）、NFC（nxp-nci）、WiFi（ath10k WCN3990）、Bluetooth（hci_qca WCN3998）——全部使用 7.3 树内驱动，仅 DTS + 配置 + 模块打包，见 `docs/modules/batch1-peripherals.md`。
2. 批次 2（待规划，需新写 vendor 模块或树内驱动移植）：充电/电池（PM8150B charger/FG、SMB1390、IDTP9220 无线充）、haptics（PM8150B）、传感器（LSM6DS3TR-C / AK09918 / TCS3701，先确认 SLPI 还是 AP 侧访问）、音频（WCD9340/CS35L41 + LPASS/ASoC machine）、相机（CAMSS SM8150）、Modem/IPA v4.1、GPU（Adreno 640，zap 固件需在探测前可用）。
3. 固件准备（阻塞 WiFi/BT/remoteproc/GPU 真机功能）：需决策把固件放入 boot ramdisk 或刷机时从 ROM vendor 分区复制，见 `memory/blockers/ack73-feature-runtime-firmware.md`。

---

## 验证循环

修改后按顺序执行并输出：

1. 如果修改了 DTS，运行 dtbs_check（通过 Actions），确认不引入新警告。
2. 如果产物是模块，运行 modpost / KMI 符号检查（通过 Actions），确认无未解析符号。
3. `git diff --stat` 和修改文件列表。
4. 质量自检：对照“代码质量标准（不可妥协）”逐项检查本次修改。任何一项不满足且未写入 `memory/blockers/` 的，不得提交，不得声称完成。
5. 如果任何一步失败，停止，不要继续修改，输出错误摘要和初步分析，等待用户指示。
6. 需要构建时，提交并推送后在 GitHub Actions 上验证，说明要验证的目标。

禁止在验证失败后自动重试超过 1 次。禁止通过修改符号列表、禁用检查、跳过 binding 验证来让构建通过。禁止在本地尝试完整内核构建。

每次会话结束前，如果本次修改涉及 `ack-7.3/` 的顶层结构（新增/删除目录、修改 Makefile、引入外部源码树），重新运行 `scripts/verify_kernel_tree.sh`，确认完整性未被破坏。

---

## GitHub Actions 约束

当前所有构建（Image、vendor 模块 .ko、BakaSU `kernelsu.ko`、AnyKernel3 打包、dtbs_check 全集）必须通过 GitHub Actions 完成，**禁止本地编译**。本地只做读代码、写代码、git 操作、文档撰写、以及必要时的单文件语法检查。

workflow 只能使用仓库内已提交的 `ack-7.3/` 源码以及仓库内已提交的 BakaSU 源码。

允许：

- apt 安装依赖（bc、bison、flex、libssl-dev、clang、lld 等）
- 下载 AOSP 预编译 clang 工具链（固定版本）
- `actions/cache` 缓存 clang 工具链和 ccache
- `actions/upload-artifact` 上传产物
- 构建前清理 runner 大目录以释放磁盘

禁止：

- 在 workflow 中 clone/fetch/curl 内核源码或 BakaSU 源码并动态应用补丁
- 动态 apply 补丁
- 用 `|| true` 或禁用检查让构建通过
- 启用 SUSFS 或 KPM

产物命名必须包含内核版本字符串 `<内核版本>-Euokora-<12–16位提交ID节选>`，并在 workflow 的 artifact 名称或 Release 附件中体现。

失败时输出完整日志。先输出 workflow 草案和预计磁盘/时间占用，等待用户确认后再写入。

---

## 人工把关环节

以下节点必须由用户确认后才能继续：

- 阶段 1 的硬件优先级排序和风险判断
- 任何 DTS 修改中涉及 reserved-memory 地址、stdout-path、memory 节点的部分
- KMI 符号清单：如果报告需要未导出符号，由用户决定重新设计模块边界还是接受该功能暂时缺失
- 任何为了让构建通过而修改符号列表、禁用检查、跳过 binding 验证的建议：一律拒绝
- 第一次真机启动前的 boot 镜像/AnyKernel3 打包结果
- BakaSU 许可证判断
- Actions workflow 首次写入前
- 首次 git push 到 GitHub 前（push 由用户手工执行）
- 任何以“暂时可用、后续优化”为由合入半成品的建议：一律拒绝
- 内核命名规则的实现方式（CONFIG_LOCALVERSION 或 scripts/setlocalversion）与短哈希长度（12 或 16）

---

当前阶段：**阶段 4 批次 1 已通过 CI；BakaSU LKM 运行时加载器（`lkmloader` + 可选 `-bakasu` 包）已通过 CI run `52033882720`，待真机验证** —— `ack-7.3/` 只保留 DTS/binding/EA8076 面板驱动/u_serial 调试缓冲；BakaSU 在 `third_party/bakasu/` 作为外部 LKM 构建；7.3 KMI 静态门禁缺口按用户决定暂放一边（先推进硬件驱动）；设备当前为原厂 4.14 ROM（`CP2A.260605.016`），刷前备份在 `E:/Cepheus/artifacts/backup-20261226/`。
