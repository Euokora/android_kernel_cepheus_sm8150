# 2026-12-27 BakaSU LKM 加载器（lkmloader）适配

- 背景：ACK 7.3 不导出 BakaSU 需要的符号（抽样 10 个均无 `EXPORT_SYMBOL*`），
  `kernelsu.ko` 无法用普通 `insmod`/`modules.load` 加载；用户要求只改 BakaSU 侧、
  不能为它改内核基线，若不太复杂则适配，否则暂缓先真机测试并推进硬件移植。
- 决策：实现最小可用 BakaSU LKM 加载器，**不修改 `ack-7.3/` 与 `gki/aarch64/symbols`**。
  - 参考上游 BakaSU `userspace/ksuinit`（pin `07ca95c7633ef9eacdad4690c25487610b5720ef`）协议，
    但不直接编译 Rust（crates.io/git 依赖与离线/仅仓库源码约束冲突），改为原创 freestanding C。
  - 新文件：`packaging/lkmloader/lkmloader.c`（SPDX GPL-3.0-or-later，无 libc、raw aarch64
    syscall）+ `README.md`；位于内核树外，按规则 13 报告许可证/路径（非复制上游代码）。
  - 流程：mount /proc → 保存/改写/恢复 kptr_restrict → 读 /proc/kallsyms → 解析
    /kernelsu.ko ELF64 `.symtab`，全部命中 `SHN_UNDEF` 改写为 `SHN_ABS`+地址 →
    以 `/ksu_config` + `block_modules=`（默认列表同上游）`init_module` →
    umount /proc → `/init` 换 symlink 指向 `/init.real`（或 `/system/bin/init`）→
    `execve("/init", argv, envp)`；任何失败只写 `/dev/kmsg`（`lkmloader:` 前缀）并继续交回 init。
  - 安全兜底：kptr_restrict 不可准备时不加载模块直接交回；`/init.real` 不存在时回退
    `/system/bin/init`；symlink 失败时直接 execve 目标；全部失败则 sched_yield 挂起保留日志。
- 打包策略：**双 zip**
  - 普通 `cepheus-AnyKernel3-${KVER}.zip`：与之前一致，仅触控 + 批次 1 模块，无 BakaSU、
    不改 `/init`（可立即用于真机批次 1 测试）；
  - 可选 `cepheus-AnyKernel3-${KVER}-bakasu.zip`：相同内容 + zip 根 `lkmloader` + ramdisk 根
    `kernelsu.ko`；`anykernel.sh` 仅在两者存在时备份 `/init`→`/init.real` 并安装 `lkmloader`。
  - `kernelsu.ko` 仍由 `KBUILD_MODPOST_WARN=1` 构建、仍不写入 `modules.load`。
- workflow 改动：新增 `Build BakaSU LKM loader (static aarch64)`（AOSP clang
  `--target=aarch64-linux-gnu -ffreestanding -fno-builtin -fno-pic -fno-stack-protector -nostdlib
  -static -no-pie -fuse-ld=lld`，Python 校验 ELF ET_EXEC/EM_AARCH64/无 PT_INTERP/PT_DYNAMIC）；
  打包步骤新增 `-bakasu` zip 及内容/cmp 校验、`SHA256SUMS` 同时列两个 zip、summary 更新。
- 文档/记录：`project.md`（背景/硬性规则 10/阶段 C/当前状态）、`packaging/anykernel3/README.md`、
  `docs/modules/batch1-peripherals.md`、`memory/references/bakasu-ksuinit-lkm-loader.md`、
  `memory/discoveries/bakasu-lkm-loader.md`、`memory/blockers/ack73-kmi-symbol-list-gap.md`、
  本决策；`.workbuddy/memory/2026-12-27.md` 追加。
- 本地验证：`sh -n packaging/anykernel3/anykernel.sh` 通过；workflow YAML 解析通过、全部 run 块
  `bash -n` 通过；C 文件括号/关键符号静态检查通过。未本地编译（遵守规则 15/“禁止本地编译”）。
- CI 结果（2026-12-27）：run `52033882720`（提交 `6a3582d41`）`completed/success`，27 步中含
  `Build BakaSU LKM loader (static aarch64)`、模块符号门禁、闭包暂存、`Package AnyKernel3`（两 zip 校验）
  全部成功；artifact `kernel-7.3.6-Euokora-6a3582d414d7`（156,722,255 B）+ `diagnostics-52033882720`。
  待用户真机测试：先普通包验证批次 1，再 `-bakasu` 包验证 BakaSU；如 7.3 运行时失败，则按“先真机测试+
  批次 2 移植”方向继续，BakaSU 留待后续。
- 风险/下一步：
  - loader 本身只在 aarch64 真机运行，CI 仅静态校验 ELF；首次真机若 `/init` 替换/加载失败会表现
    为日志/或卡住（loader 保证仍 exec 真 init；失败可 fastboot 刷回备份 boot）。
  - BakaSU 7.3 运行时兼容性未知（tracepoint hook、结构体/API 差异）；建议先刷普通包验证批次 1，
    确认稳定后再备份当前 boot 并单独测试 `-bakasu` 包，抓 `lkmloader:`/KernelSU dmesg 日志。
  - CI 推送后验证 loader 编译与 `-bakasu` zip 产物；若 C 编译/行为问题导致阻塞，则去除 `-bakasu`
    zip 或按用户“复杂就暂缓”执行：先真机测试批次 1 并继续批次 2 移植。
