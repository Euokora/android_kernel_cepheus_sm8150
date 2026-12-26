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

## 待决策

- 短期：让硬件批次 1 能出包验证 —— BakaSU 暂不注入 `modules.load`（或暂以 `KBUILD_MODPOST_WARN`
  产出但只作为单独 artifact），KMI 静态门禁的处理方式待定（见 `ack73-kmi-symbol-list-gap.md`）。
- 长期：BakaSU LKM 加载器方案（ramdisk 内 ksuinit/loader）另行设计；不修改 `ack-7.3/`。
