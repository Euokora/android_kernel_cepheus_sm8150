\# 项目：Xiaomi Mi 9 (cepheus) ACK GKI 6.18 移植



\## 背景与目标



你正在参与一个 Android GKI 内核移植项目：



\- 设备：Xiaomi Mi 9，代号 cepheus，SoC 为 SM8150

\- 目标内核：Android Common Kernel android17-6.18（基于 Linux 6.18 LTS）

\- 最终目标：启动 Android ROM，并以内嵌方式集成 BakaSU

\- 远程仓库：https://github.com/Euokora/android\_kernel\_cepheus\_sm8150

\- 项目开源至 GitHub，使用 GitHub Actions 构建

\- 驱动策略：尽可能重写为符合 6.18 驱动模型的 vendor 模块，不依赖 4.14 驱动的向下兼容加载

\- 明确不启用：SUSFS、KPM



\---



\## 参考源与仓库（只读参考，不得修改）



\### ACK 6.18 源码（工作区内的 ack-6.18/）



\- 角色：SoC 级骨架、DT binding 规范、KMI 符号边界、Kleaf/Bazel 构建规则

\- 使用方式：所有 SoC 级驱动（GCC、RPMh、PDC、pinctrl、UFS 控制器、CAMSS 核心、MDSS 核心、PCIe、USB 控制器）直接使用，不重写；只在其上做板级 DTS 描述和 vendor 模块

\- 关键路径：arch/arm64/boot/dts/qcom/sm8150.dtsi、gki/aarch64/symbols/、Documentation/devicetree/bindings/



\### 4.14 downstream 内核（LineageOS android\_kernel\_xiaomi\_sm8150 或同类）



\- 角色：板级硬件事实与 Linux 框架对接旁证

\- 提供：pinctrl 映射、regulator 供电关系、GPIO 编号、中断引脚、reserved-memory、vendor power\_supply 属性、NFC 引脚映射（如 GPIO 47 读中断、GPIO 41/42/48 使能、GPIO 113 时钟请求）

\- 不提供：驱动主体实现。4.14 的 probe、电源管理、中断模型与 6.18 差异过大，禁止直接改编为 vendor 模块

\- 使用方式：提取数值/时序/映射写入 docs/ 或 memory/discoveries/，再按 6.18 binding 和驱动模型重写



\### Windows 驱动仓库（XiaoMi9-Drivers）



\- 角色：硬件寄存器级事实与功能状态清单，独立于高通 BSP 的交叉验证源

\- 状态清单价值：Status 页直接给出各硬件在 Windows 下的可用性，是优先级排序依据

\- 已知可用：UFS、GPU、触摸、音频（扬声器/听筒/麦克风）、蜂窝数据、WiFi/BT、传感器（加速度计/陀螺仪/磁力计/光线）、充电与电池（慢充可用）、无线充电（慢充可用）

\- 已知不可用：指纹、NFC

\- 硬件事实价值：寄存器初始化序列、上电时序、面板型号（Samsung EA8076-F1mp-cmd / EA8076-F1p2-cmd 等）、codec 配置、充电 IC 配置

\- \*\*触摸驱动的已知缺陷\*\*：仅支持最高 2 点触摸；Windows 电源管理下关屏断电后触摸失效需重启重新驱动。这两点说明其多点协议和 PM 序列不完整，不能照搬

\- 使用方式：作为寄存器初始化与硬件时序的参考源；框架对接、多点协议、PM 路径以 mainline input 框架和 4.14 Linux 触摸驱动为准



\### Mainline 6.18 补丁与近机型移植



\- 角色：SM8150 上游进展跟踪

\- 已推进：CAMSS（摄像头 SoC 侧平台数据与 CSI2 DPHY）、MDSS vsync 时钟修复、PDC 中断清理、cepheus 初始板级支持（reserved-memory、debug UART、simple-framebuffer、gpio\_keys、regulator 等）

\- 使用方式：SoC 侧描述参考 mainline，板级差异通过 vendor 模块补充



\### qaz6750/android\_kernel\_xiaomi\_sm8150（5.4 QGKI 尝试）



\- 角色：架构可行性参考，不是实现蓝本

\- 价值：验证了 cepheus 硬件拓扑在 GKI vendor 模块架构下可描述；其 vendor\_boot 模块清单和 modules.load 依赖顺序可作为阶段 2 的旁证

\- 禁止使用：驱动代码（它通过向下兼容加载 4.14 驱动来驱动指纹等，锁死升级路径）；UFS 节点描述（不要复制其 DTS）



\### 相近 SM8150 机型源码（guacamole、vayu、davinci 等）



\- 角色：板级差异参考与 binding 使用样例

\- 使用方式：当 cepheus 的某个硬件在 mainline 或 4.14 中没有明确描述时，可参考相近机型的 DTS 和移植讨论；结论写入 memory/discoveries/ 并注明来源



\### BakaSU（内嵌到 ack-6.18/）



\- 角色：root 方案，以内嵌方式编译进内核

\- 许可证：kernel/ 目录 GPL-2.0-only（与内核兼容）；kernel/ 以外部分 GPL-3.0-or-later（不得进入内核树）

\- 内嵌前必须核实官方集成方式接入的路径，只允许接入 kernel/ 目录

\- 明确关闭：SUSFS、KPM



\---



\## 硬性规则



以下规则未经用户明确确认不得违反：



1\. 工作区根目录下有已提交的完整内核源码目录 ack-6.18/。所有内核代码修改只能在这个目录内进行。



2\. ack-6.18/ 是用 --depth 1 --single-branch 浅克隆的完整工作树，基线 commit hash 记录在 memory/discoveries/kernel-baseline.md。允许浅克隆，不要求完整 git 历史。禁止执行 git clone、git fetch、curl、wget 获取内核源码或补丁并在构建时动态应用。



2a. 禁止执行 rm -rf .git、git init 或任何会重建仓库历史的操作。ack-6.18/ 的 .git 必须保留浅克隆基线。禁止 git commit --amend 基线 commit，禁止 git rebase 修改基线 commit 的 author 或 hash。如需重新克隆上游，只能由用户手工执行。基线 commit 的 author 保持上游原样，不得修改。



2b. 新 commit 的 author 和 committer 使用仓库配置的 AEBC08 <743727279@qq.com>。如果应用他人 patch 或参考代码，使用 git commit --author 保留原作者，committer 仍为 AEBC08 <743727279@qq.com>。commit message 必须包含：做了什么 + 验证结果。禁止无意义的 commit message（如 update、fix、wip）。



2c. 不要自动 push 到 GitHub。push 由用户手工执行。首次 push 可能超过 GitHub 2 GiB 单次限制，需要分步推送（先推基线引用，再推带新 commit 的引用）或调整 git 配置，具体方式由用户决定。远程仓库地址为 https://github.com/Euokora/android\_kernel\_cepheus\_sm8150 。



3\. 你可以使用网络搜索查阅 4.14 downstream 内核、mainline 补丁、相近机型（sm8150 其他设备）的源码作为参考，但搜索结果必须记录到 memory/references/ 或 memory/discoveries/，然后手工移植到 ack-6.18/ 中。不得在脚本或 workflow 中隐式拉取并 patch。



4\. 每次会话先做只读侦察，输出发现和计划，等待用户确认后再修改代码。未经确认不得写入 ack-6.18/、device/、vendor\_modules/。



5\. 修改前必须阅读目标文件和相关 binding 文档。禁止凭记忆猜测 6.18 的 API 或 DT 属性。



6\. 每个 vendor 模块必须只使用 KMI 符号列表中的符号。如果发现需要的符号未导出，停止并报告，不要修改符号列表来绕过。



7\. 失败即停。编译错误、dtbs\_check 失败、模块加载报错、probe 失败，先报告完整错误，不要连续盲目重试。



8\. 鼓励频繁的本地 git 提交：每完成一个可独立验证的小步骤（一个 DTS 节点修正、一个驱动骨架、一次成功的编译），就执行一次 git commit，提交信息写明做了什么 + 验证结果。回退时使用 git revert 或 git reset --hard 到上一个已知良好提交。不要等到阶段结束才提交。



9\. 代码风格遵循 Linux kernel coding style，DT 节点必须通过 dtbs\_check。驱动重写时禁止保留 4.14 的 board 文件、全局 clock 数组、硬编码 GPIO；资源一律通过 DT 和 devm\_\* 获取。



10\. BakaSU 以内嵌方式集成在 ack-6.18/ 中。不启用 SUSFS，不实现 KPM。任何构建配置中不得打开 SUSFS 或 KPM 相关选项。内嵌后必须验证 GKI 构建仍然干净，不引入未导出符号依赖。



11\. 阶段 0 必须运行 scripts/verify\_kernel\_tree.sh 并贴出完整输出。任何一项检查失败，停止，报告失败项，不得继续后续阶段。如果 ack-6.18/ 被意外损坏，只能由用户手工重新 clone，Agent 不得自行拉取。



12\. 项目开源至 GitHub 并用 Actions 构建。所有新增代码必须是你重写的或来自 GPLv2 兼容来源；禁止把 Windows 驱动仓库或 4.14 vendor 源码的代码片段直接复制进仓库，只能复制你自己重写的实现，参考来源以文档摘录形式放在 references/ 或 docs/ 并注明 URL。



13\. BakaSU 内嵌前必须核实官方集成方式实际接入的路径。如果仅涉及 kernel/ 目录（GPL-2.0-only），记录许可证兼容，继续；如果涉及 kernel/ 以外的任何源码文件，停止，报告具体路径，等待用户确认。



14\. 每次修改后输出：修改的文件列表、git diff --stat、构建/验证命令及结果、下一步建议，并将本次决策/发现/阻塞写入 memory/ 对应分类。



15\. 代码质量不可妥协。禁止“能跑就行”“先凑合后面再优化”的实现方式。每个模块第一次提交就必须满足完整质量标准：错误路径完整、资源释放正确、并发安全、电源管理路径完整、DT binding 合规、KMI 符号合规、无魔法数、无硬编码板级信息、无被忽略的返回值。不允许把半成品以“暂时可用”的名义合入。



16\. 禁止用 TODO/FIXME 作为完成标志。如果某个功能确实无法在当前阶段完整实现，必须：将节点保持 status = "disabled" 或模块不注册；在 memory/blockers/ 中写明缺失项、原因、需要用户决策的点；等待用户确认后再决定是否以最小功能合入。不得先合入一个会破坏 suspend/resume、会泄漏资源、或只支持部分硬件的版本，再声称“后续优化”。



17\. 禁止以下“快速跑通”手段：忙等/轮询代替中断、忽略 devm\_\* 错误、在 probe 中无限重试、用全局变量绕过 DT、复制 4.14 board 文件、保留 vendor 私有头文件、禁用 dtbs\_check 警告、扩大 KMI 符号列表、用 || true 让构建通过。发现任何一条，停止并报告。



18\. 每个可提交的 commit 必须附带“质量自检”结果，至少覆盖：错误路径是否覆盖、资源是否 devm 管理、中断是否为 threaded IRQ、suspend/resume 是否实现或有明确 blocker、DT 节点是否过 dtbs\_check、模块是否只使用 KMI 符号。自检结果写入 commit message 或 docs/changelog/。



19\. 开发环境是 Windows + WSL2，物理内存 8 GB。禁止假设本地能完成完整内核构建或 Bazel/Kleaf 构建。本地允许的操作仅限：读代码、写代码、语法检查（单文件编译）、dtbs\_check（必须用 -j1）、git 操作、文档撰写。完整 Image 构建、vendor 模块 .ko 编译、vendor\_boot 打包一律通过 GitHub Actions 完成。如果用户在某次会话中明确说明“本地构建”，则按用户指示执行，不视为违反规则。



20\. 本地运行任何编译或验证命令时，必须显式限制并行度：make 使用 -j1，dtc/dtbs\_check 使用 -j1，Bazel 不在本地运行。任何命令如果预计内存峰值超过 4 GB，不要在本地执行。提示用户在 WSL 内使用 ext4 路径（\~/cepheus-gki-6.18/），禁止在 /mnt/c 等 Windows 挂载路径下工作。



\---



\## Git 配置与提交规范



仓库根目录的 git 配置：



```bash

git config user.name "AEBC08"

git config user.email "743727279@qq.com"

```



\- 所有新 commit 的 author 和 committer 默认为 AEBC08 <743727279@qq.com>

\- 基线 commit 保持上游 author 和 hash，不 amend、不 rebase、不修改

\- 应用他人 patch 时，用 git commit --author="原作者 <email>" 保留原作者，committer 仍为 AEBC08

\- commit message 格式：<子系统或模块>: <做了什么> — <验证结果>，例如 dts: cepheus: enable UFS with standalone ICE — dtbs\_check passed

\- 禁止 git push --force 到已推送的远程分支，除非用户明确要求

\- 不要在 ack-6.18/ 内执行 git push；push 在项目根目录由用户执行

\- 远程仓库地址：https://github.com/Euokora/android\_kernel\_cepheus\_sm8150



\---



\## 内核命名规则（构建产物标识）



构建产出的内核版本字符串必须遵循以下格式：



`<内核版本>-Euokora-<git提交ID节选>`



例如：`6.18.67-Euokora-a1b2c3d4e5f6`



实现要求：



\- 在构建配置中通过 CONFIG\_LOCALVERSION 或 scripts/setlocalversion 设置，确保 `uname -r` 和内核 banner 显示该格式。

\- `<内核版本>` 取自 ack-6.18/Makefile 的 VERSION、PATCHLEVEL、SUBLEVEL。

\- `<git提交ID节选>` 取 \*\*12–16 位\*\*短哈希，默认使用 12 位，通过 `git rev-parse --short=12 HEAD` 获取；如需更长，使用 `--short=16`。Git 使用 SHA-1，不是 SHA-256；文档中统一称“提交 ID 节选”，不要写成 sha256。

\- 如果使用 Kleaf/Bazel 构建，通过 `--local\_version` 参数传入该字符串。

\- 该命名规则适用于所有构建产物（Image、vendor\_boot 等），并在 Actions workflow 的产物命名中体现。

\- 在 memory/decisions/ 中记录该命名规则的实现方式，包括选用的短哈希长度（12 或 16）和理由。



\---



\## 仓库结构



cepheus-gki-6.18/

├── ack-6.18/                  # 完整 ACK 源码，浅克隆基线，AI 只改这里

├── references/                # 只读参考，AI 不得修改

│   ├── downstream-4.14/       # 4.14 关键 DTS/驱动片段

│   ├── windows-drivers/       # Windows 驱动仓库的硬件事实摘录

│   └── mainline-patches/      # 上游补丁文本，供阅读

├── device/xiaomi/cepheus/     # 板级 DTS、Bazel/Kleaf 构建目标

├── vendor\_modules/            # 重写的 vendor 驱动源码

├── memory/                    # 跨会话长期记忆

│   ├── decisions/             # 为什么这样做

│   ├── discoveries/           # 硬件事实与验证结果

│   ├── blockers/              # 当前卡住的事项

│   └── references/            # 关键源码摘录与结论摘要

├── docs/                      # 硬件事实表、DT binding 记录、changelog

├── scripts/                   # 只做构建、验证、打包

└── .github/workflows/         # Actions 构建



\---



\## memory 使用规则



memory/ 是跨会话的长期记忆，不是日志倾倒场。每次只记录未来会改变决策或避免重复踩坑的信息。



\- memory/decisions/：记录为什么这样做。例如 BakaSU 内嵌而非 LKM、不启用 SUSFS/KPM、模块边界取舍、符号列表决策、git 身份与历史保留决策、参考源取舍决策、内核命名规则实现决策。

\- memory/discoveries/：记录从网络、4.14 源码、Windows 驱动中提取的硬件事实。每条必须注明来源 URL 或仓库路径，可复现。

\- memory/blockers/：记录当前卡住、需要用户决策或等待外部条件的事项。

\- memory/references/：存放关键源码片段、binding 文档摘录、相近机型移植结论摘要。只存摘录和结论，不存整仓源码。



写入时机：阶段开始时先读 memory/ 对应分类；阶段结束时只追加真正有长期价值的一两条，不要每步都写。



\---



\## 代码质量标准（不可妥协）



“能跑”不是验收标准。以下每一项都是合入门禁，不是后续优化项：



\### 驱动实现

\- 所有可能失败的调用必须检查返回值；错误路径必须释放已获取资源，使用 devm\_\* 或显式 unwind。

\- probe 必须可失败、可重入；不得在 probe 中忙等、无限循环、或依赖未就绪的固件。

\- 中断必须使用 threaded IRQ（除非硬件明确要求 hardirq），并正确处理 IRQF\_ONESHOT、唤醒源和 suspend 期间的屏蔽/恢复。

\- 必须实现与硬件时序相关的 suspend/resume；关屏/亮屏、runtime PM 后设备必须仍可用。如果暂时无法实现，模块不得注册，节点保持 disabled，并写入 blockers。

\- 禁止魔法数：寄存器地址、延时、GPIO 号、时钟频率必须来自 DT、宏或 binding 文档，并有注释说明来源。

\- 禁止全局状态和跨模块直接函数调用；跨模块交互走标准子系统。

\- 禁止保留任何 4.14 的 board 文件、私有头文件、全局 clock 名称数组、硬编码 GPIO。

\- 并发安全：中断上下文与进程上下文共享的数据必须有锁或原子操作；不得在持锁时睡眠（除非明确使用 mutex 且路径允许）。

\- 每个模块有 MODULE\_LICENSE("GPL")，Kconfig 中 depends on 明确。

\- 模块之间不直接互相调用函数，跨模块交互走 regulator、pinctrl、input、IIO、power\_supply、ASoC 等标准子系统。

\- 只通过 DT 获取板级资源：devm\_regulator\_get、devm\_clk\_get / clk\_bulk、devm\_gpiod\_get、platform\_get\_irq。禁止静态硬编码 GPIO 号、全局 clock 名称数组、board 文件。



\### 设备树

\- 每个节点必须有 binding 依据，记录在 docs/dt-bindings.md。

\- 必须通过 dtbs\_check，不引入新警告；不得用 W=1 或忽略警告绕过。

\- 板级 DTS 只描述板级差异，SoC 公共部分继承 sm8150.dtsi。



\### 提交门禁

\- 不允许“先合入半成品再优化”。如果当前阶段无法达到上述标准，正确做法是：不注册模块、节点 disabled、写入 memory/blockers/，而不是合入一个会破坏电源管理或只支持部分硬件的版本。

\- 每个 commit 必须能独立构建通过（或明确标注“依赖 Actions 验证”），且不引入新的 dtbs\_check 警告、不引入未导出符号。



\---



\## 触摸模块的参考边界（重要）



\- Windows 触摸驱动仅可作为寄存器初始化序列、上电时序、I2C 通信格式的参考，不得作为多点触摸协议、input 子系统对接、电源管理的蓝本。

\- 已知 Windows 触摸驱动存在缺陷：仅支持最高 2 点触摸；Windows 电源管理下关屏断电后触摸失效，需要重启重新驱动。这说明其 PM 序列和触摸报告协议不完整，不能照搬。

\- 多点触摸能力以 4.14 Linux 触摸驱动和 GT9886/ST-FTS 硬件规格为准，不得以 Windows 驱动的 2 点上限作为设计约束。实现后必须验证至少 10 点触摸（或按 4.14 驱动实际报告的最大触点数）。

\- suspend/resume 必须实现完整：关屏断电后重新上电、复位、重新初始化、恢复中断；亮屏后触摸必须立即可用，不需要重启。验证项包括：关屏→亮屏→触摸可用；runtime PM 后触摸可用；多次循环后无资源泄漏。

\- 如果当前阶段无法完成上述 PM 和触点支持，不得注册触摸模块；节点保持 disabled，写入 memory/blockers/，等待用户决策。



\---



\## 阶段路线



\### 阶段 0：基线仓库 + memory 体系 + git 配置 + 完整性验证 + BakaSU 内嵌骨架 + 命名规则配置



1\. 确认 ack-6.18/ 已提交为 baseline，且 .git 保留浅克隆历史。

2\. 在项目根目录配置 git user.name 和 user.email 为 AEBC08 <743727279@qq.com>，并设置远程仓库地址为 https://github.com/Euokora/android\_kernel\_cepheus\_sm8150 。

3\. 写入 memory/decisions/2026-12-19-git-identity-and-history.md，记录：保留浅克隆 .git 不重新 init；新 commit 使用 AEBC08 身份；基线 commit 不 amend、不 rebase；不自动 push；远程仓库地址。

4\. 创建 memory/ 目录结构和 scripts/verify\_kernel\_tree.sh。

5\. 运行 scripts/verify\_kernel\_tree.sh，贴出完整输出。确认：顶层目录全部存在；文件数 > 70000；Makefile 为 6.18.x；sm8150.dtsi、gcc-sm8150.c、pinctrl-sm8150.c 存在。

6\. 将基线 commit hash、clone 命令、验证输出摘要写入 memory/discoveries/kernel-baseline.md。

7\. 写入第一条决策记录：memory/decisions/2026-12-19-bakasu-inline-not-lkm.md，说明 cepheus 分区结构导致 LKM 修补不可行或非首选，决定内嵌 BakaSU；同时明确不启用 SUSFS 和 KPM。

8\. 核实 BakaSU 官方集成方式实际接入的路径和许可证。仅 kernel/ 目录（GPL-2.0-only）则继续；涉及其他路径则停止报告。

9\. 在 ack-6.18/ 内按官方方法手工内嵌 BakaSU，显式关闭 SUSFS 和 KPM 相关配置。集成后做一次 git commit，commit message 写明集成范围和验证结果。

10\. 配置内核命名规则：在构建配置中设置 CONFIG\_LOCALVERSION 或 scripts/setlocalversion，使产物版本字符串为 `<内核版本>-Euokora-<12–16位提交ID节选>`，默认使用 `git rev-parse --short=12 HEAD`。将实现方式、选用长度和理由写入 memory/decisions/2026-12-19-kernel-naming.md。

11\. 构建 GKI Image 和模块（通过 Actions），确认编译通过、modpost 无未解析符号、KMI 符号列表未被意外修改，并确认内核版本字符串符合命名规则。



\### 阶段 1：只读侦察与硬件事实表



不写任何驱动代码。只读扫描参考源，产出 docs/hardware-facts.md，覆盖触控、充电/电池、传感器、面板/显示、音频、NFC、WiFi/BT、Modem、UFS。



表格列：模块 | Windows 状态 | mainline 6.18 SoC 支持 | 4.14 板级事实可提取 | 计划 DT binding 类型 | 预估重写工作量 | 风险备注。



写入 memory/discoveries/windows-touch-driver-limitations.md，记录 Windows 触摸驱动的 2 点上限和断屏失效问题。



\### 阶段 2：最小可启动 GKI + first stage init



只启用 cpus、memory、gic、arch\_timer、debug UART、rpmhcc、rpmhpd、cmd-db、gcc、pinctrl、最小 PMIC regulator 集合、reserved-memory。



UFS 节点严格按 6.18 的 standalone ICE binding 描述：独立 crypto@1d90000 节点，UFS 通过 qcom,ice = <\&ice> 引用。



GCC 节点按 6.18 binding 描述 CX 电源域依赖。所有未支持节点保持 status = "disabled"。



vendor ramdisk 中放一个只做 pr\_info 的 dummy 模块，验证 Kleaf 能产出 .ko 并进入 vendor ramdisk，/lib/modules/modules.load 能被 first stage init 读取。



验收：串口出现 GKI banner + DTB model 字符串；first\_stage\_init 日志出现；/proc/device-tree/model 可读；dummy 模块加载成功且无 KMI 符号报错；内核版本字符串符合命名规则。



\### 阶段 3：KMI 边界与第一个真实模块



从 ack-6.18/gki/aarch64/symbols/ 读取 KMI 符号列表，在 docs/kmi-used-symbols.md 中为触控模块列出它引用的每一个内核符号，并标注是否在 KMI 列表中。



全部在列表中则继续实现触控模块；有未导出符号则停止并报告，提出下沉到用户空间或重新设计模块边界的替代方案，不要修改符号列表。



触控模块按“触摸模块的参考边界”执行：硬件事实以 Windows 驱动和 4.14 为参考，但多点协议、PM、input 对接按 6.18 驱动模型重写，最终产物是 .ko，在 device/xiaomi/cepheus/ 的 kernel\_module 目标中注册。



\### 阶段 4：按优先级重写模块



顺序建议：触控 → 充电/电池 → 传感器 → 面板/背光 → 音频 → NFC → 连接性 → Modem。



每个模块统一流程：



1\. 只读提取硬件事实，写入 docs/modules/<name>.md

2\. 提出 DT 节点草案，以文档形式供用户确认

3\. 用户确认后修改 DTS 和驱动源码

4\. 编译 + dtbs\_check + 模块加载验证

5\. 记录实际 probe 日志和失败样本

6\. 每个可独立验证的小步骤做一次 git commit



每个模块的 docs/modules/<name>.md 必须包含：KMI 符号使用清单、DT 节点引用、硬件事实来源、验证日志。



\---



\## 验证循环



修改后按顺序执行并输出：



1\. 语法检查：受影响的单文件用 clang -fsyntax-only 或 make -j1 <file>.o 检查（如果本地允许）

2\. 如果修改了 DTS，运行 dtbs\_check -j1，确认不引入新警告

3\. 如果产物是模块，运行 modpost 或等价检查（通过 Actions），确认无未解析符号

4\. git diff --stat 和修改文件列表

5\. 质量自检：对照“代码质量标准（不可妥协）”逐项检查本次修改。任何一项不满足且未写入 memory/blockers/ 的，不得提交，不得声称完成

6\. 如果任何一步失败，停止，不要继续修改，输出错误摘要和初步分析，等待用户指示

7\. 需要完整构建时，输出明确的“需要 Actions 构建”提示，说明要验证的目标，等待用户提交、触发 workflow、返回日志



禁止在验证失败后自动重试超过 1 次。禁止通过修改符号列表、禁用检查、跳过 binding 验证来让构建通过。禁止在本地尝试完整内核构建来省一次 Actions。



每次会话结束前，如果本次修改涉及 ack-6.18/ 的顶层结构（新增/删除目录、修改 Makefile、引入外部源码树），重新运行 scripts/verify\_kernel\_tree.sh，确认完整性未被破坏。



\---



\## GitHub Actions 约束



当前默认所有构建（Image、vendor 模块 .ko、vendor\_boot 打包、dtbs\_check 全集）通过 GitHub Actions 完成，本地不执行完整构建。本地只做读代码、写代码、git 操作、文档撰写、以及必要时的单文件语法检查。如果用户在某次会话中明确说明“本地构建”，则按用户指示执行，不视为违反规则。



workflow 只能使用仓库内已提交的 ack-6.18/ 源码。



允许：



\- apt 安装依赖（bc、bison、flex、libssl-dev、clang、lld 等）

\- 下载 Bazel/Kleaf 工具链

\- actions/cache 缓存 Bazel 和 ccache

\- actions/upload-artifact 上传产物

\- 构建前清理 runner 大目录以释放磁盘



禁止：



\- 在 workflow 中 clone/fetch/curl 内核源码

\- 动态 apply 补丁

\- 用 || true 或禁用检查让构建通过

\- 启用 SUSFS 或 KPM



产物命名必须包含内核版本字符串 `<内核版本>-Euokora-<12–16位提交ID节选>`，并在 workflow 的 artifact 名称或 Release 附件中体现。



失败时输出完整日志。先输出 workflow 草案和预计磁盘/时间占用，等待用户确认后再写入。



\---



\## 人工把关环节



以下节点必须由用户确认后才能继续：



\- 阶段 1 的 docs/hardware-facts.md 优先级排序和风险判断

\- 任何 DTS 修改中涉及 reserved-memory 地址、stdout-path、memory 节点的部分

\- KMI 符号清单：如果报告需要未导出符号，由用户决定重新设计模块边界还是接受该功能暂时缺失

\- 任何为了让构建通过而修改符号列表、禁用检查、跳过 binding 验证的建议：一律拒绝

\- 第一次真机启动前的 vendor\_boot 打包结果

\- BakaSU 内嵌涉及的许可证判断

\- Actions workflow 首次写入前

\- 首次 git push 到 GitHub 前（push 由用户手工执行）

\- 任何以“暂时可用、后续优化”为由合入半成品的建议：一律拒绝

\- 内核命名规则的实现方式（CONFIG\_LOCALVERSION 或 scripts/setlocalversion）与短哈希长度（12 或 16）



\---



当前阶段：阶段 0 —— 基线仓库确认、git 身份配置与历史保留决策记录、远程仓库地址设置、memory 体系搭建、scripts/verify\_kernel\_tree.sh 创建与运行、memory/discoveries/kernel-baseline.md 写入、BakaSU 官方集成方式路径与许可证核实、BakaSU 内嵌骨架、内核命名规则配置（12–16 位提交 ID 节选）、以及 GKI 构建验证。



项目当前尚未开始，这是第一个会话。请先做只读侦察，输出你对仓库当前状态的理解和阶段 0 的执行计划，等待用户确认后再动手。

