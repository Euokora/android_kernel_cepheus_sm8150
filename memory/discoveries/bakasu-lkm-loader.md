# BakaSU LKM 的真实加载机制（7.3 CI modpost 失败的原因）

- 日期：2026-12-27
- 来源：本次 CI run `51978980141` 的失败注解 + BakaSU 源码（`third_party/bakasu`）+ 上游 LKM 构建/加载资料（KernelSU `lkmloader`/`ksuinit` 方案，5ec1cff 博客《在内核模块中解析内核符号》与 KernelSU 安装文档）。

## 现象

- `ack-7.3` 上以 `make -C ack-7.3 O=out M=third_party/bakasu CONFIG_KSU=m CONFIG_KSU_TRACEPOINT_HOOK=y ... modules` 构建时：
  - 编译与链接通过（`preinit/blob.S` 已补齐）；
  - `MODPOST` 失败，报告约 69 个未解析符号：`seccomp_filter_release`、`alloc_uid`、
    `set_cred_ucounts`、`strncpy_from_user_nofault`、`__arm64_sys_close`、`path_umount`、
    `selinux_blob_sizes`、`avc_has_perm`、`current_is_single_threaded`、
    `security_bounded_transition` 等。
- 定向核对 7.3 ACK 源码：这些符号在 7.3 中并未 `EXPORT_SYMBOL*`（如 `kernel/user.c` 只导出
  `free_uid`；`security/selinux/avc.c` 无导出）。

## 根因：BakaSU/KernelSU 的 LKM 不是“普通可加载模块”

- 上游 BakaSU 用 DDK 按 GKI KMI 目标构建 `kernelsu.ko`（`build-all.sh` 中
  `ddk build <kmi> -e CONFIG_KSU=m ...`），模块中**故意保留未定义的非导出符号**；
- KernelSU LKM 模式在设备侧由专用加载器（`ksuinit` / `lkmloader` 机制）在加载前解析
  `/proc/kallsyms`，把 `.ko` 符号表中 `SHN_UNDEF` 的符号改成 `SHN_ABS` 绝对地址后再
  `finit_module`；因此它不依赖内核把符号导出给普通模块；
- 我们的方案（把 `kernelsu.ko` 放入 boot ramdisk `/lib/modules/` 并由 first-stage init 按
  `modules.load` 直接 `insmod`）**无法加载 BakaSU LKM**：普通模块加载器只从 `ksymtab` 解析，
  这些符号必然报 `Unknown symbol`。

## 影响

1. CI 的 BakaSU 构建步骤（modpost 严格模式）必然失败，且失败位置在后续内建模块暂存、AnyKernel3
   打包之前，会阻塞硬件批次产物产出。
2. 即使加上 `KBUILD_MODPOST_WARN=1` 让 `kernelsu.ko` 产出，直接写入 `modules.load` 在真机上也会
   加载失败；要真正使用 BakaSU LKM，必须在 ramdisk/init 侧实现 KernelSU 的 LKM 加载器（类似
   `ksuinit`/`lkmloader`，改 /init 或加 first-stage hook），或退回内联（违反当前“洁净基线”决定）。

## 定向符号核验（7.3 源码全树 grep）

- 对 modpost 报错中抽样的 10 个符号逐个查 `EXPORT_SYMBOL*(<sym>)`：
  `seccomp_filter_release`、`alloc_uid`、`set_cred_ucounts`、`strncpy_from_user_nofault`、
  `path_umount`、`selinux_blob_sizes`、`avc_has_perm`、`current_is_single_threaded`、
  `security_bounded_transition`、`__arm64_sys_close` 在 `ack-7.3/` **均无导出**。
- 结论不变：即使 `KBUILD_MODPOST_WARN=1` 产出 `kernelsu.ko`，普通 `insmod`/`modules.load` 也无法解析这些符号；
  必须由 ramdisk/init 侧的 ksuinit/lkmloader 类加载器先按 `/proc/kallsyms` 重写符号表。当前 BakaSU 继续暂缓注入。

## 适配实现（2026-12-27，用户要求只改 BakaSU 侧）

- 用户决定：不改 ACK 基线导出符号，若加载器不复杂则适配 BakaSU LKM；复杂则暂缓先真机测试。
- 结论：加载器协议已知（上表），上游 `userspace/ksuinit` 为 Rust 静态程序，依赖 crates.io/git
  crates 与 NDK，不适合在当前离线/仅仓库内源码的 CI 中直接编译；改为原创 freestanding C
  实现（无 libc、原始 aarch64 syscall、约 800 行），协议兼容上游 ksuinit 的必要路径。
- 新增 `packaging/lkmloader/lkmloader.c` + `README.md`（GPL-3.0-or-later，outside kernel tree）：
  - 挂载 `/proc`、保存/恢复 `kptr_restrict`，读 `/proc/kallsyms`；
  - 解析 `/kernelsu.ko` ELF64 `.symtab`，把全部可匹配的 `SHN_UNDEF` 改为 `SHN_ABS`+地址；
  - 参数 = `/ksu_config`（可选）+ `block_modules=`（`/ksu_block_modules` 或上游默认值）；
  - `init_module` 后 `umount2(/proc, MNT_DETACH)`，`unlink /init` → `symlink(/init.real 或 /system/bin/init)`，
    `execve("/init", argv, envp)`；任何失败写 `/dev/kmsg` 并继续交回真 init；
  - `kptr_restrict` 无法准备时跳过加载（避免绑定到 0 地址）；
  - 未实现上游 vermagic 不匹配重试（同树构建 vermagic 一致）。
- workflow：新增 `Build BakaSU LKM loader (static aarch64)`（AOSP clang `--target=aarch64-linux-gnu
  -ffreestanding -nostdlib -static -no-pie -fuse-ld=lld`，校验 ELF ET_EXEC/EM_AARCH64/无 INTERP）；
  打包步骤新增可选 `cepheus-AnyKernel3-${KVER}-bakasu.zip`（`lkmloader` + `ramdisk/kernelsu.ko`），
  普通 zip 保持无 BakaSU、无 `/init` 替换。
- `anykernel.sh`：只在 `$AKHOME/lkmloader` 与 `$RAMDISK/kernelsu.ko` 同时存在时备份
  `/init`→`/init.real`、装 `lkmloader` 为 `/init`；重刷保留已有 `/init.real`。
- 验证：本地 `sh -n anykernel.sh`、YAML/pyyaml 与全部 run 块 `bash -n` 通过；loader C 静态检查
  （括号平衡/符号存在）；未在本地编译（遵守规则）；待 CI 与真机验证。
- 7.3 运行时兼容性（tracepoint hook / 结构体差异）仍未知：建议先刷普通包验证批次 1，
  再在确认 boot 备份后单独测试 `-bakasu` 包并抓 `lkmloader:`/KernelSU 日志。

## 待决策

- 短期：让硬件批次 1 能出包验证 —— BakaSU 暂不注入 `modules.load`（或暂以 `KBUILD_MODPOST_WARN`
  产出但只作为单独 artifact），KMI 静态门禁的处理方式待定（见 `ack73-kmi-symbol-list-gap.md`）。
- 长期：BakaSU LKM 加载器方案（ramdisk 内 ksuinit/loader）另行设计；不修改 `ack-7.3/`。
