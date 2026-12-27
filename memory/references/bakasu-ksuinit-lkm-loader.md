# 参考：BakaSU/KernelSU LKM 加载器（ksuinit）机制

- 日期：2026-12-27
- 用途：为实现 `packaging/lkmloader/lkmloader.c` 核对运行时协议；未复制上游代码。

## 来源

- BakaSU 上游仓库 `userspace/ksuinit`（Rust，GPL-3.0-or-later），pin commit
  `07ca95c7633ef9eacdad4690c25487610b5720ef`：
  - `userspace/ksuinit/src/main.rs`、`init.rs`、`lib.rs`
  - `.github/workflows/ksuinit.yml`（aarch64-linux-android static musl 风格构建）
- <https://kernelsu.org/zh_CN/guide/module.html>：preinit/LKM 模式说明
  （“会先从内核 kallsyms 查询未定义符号并写入符号表，再用 init_module 加载，
  所以模块可以使用未导出的符号”）

## 上游行为摘要

1. `main()` 以 `/init`（PID 1）运行：`init()` 完成后 `execve("/init", argv, envp)`。
2. `init()`：
   - 打开 `/dev/kmsg`（否则 `/kmsg` mknod 1:11）并写日志；
   - 用新 mount API 挂载 `proc` 到 `/proc`（Drop 时 `umount2(MNT_DETACH)`）；
   - 读 `/kernelsu.ko`、`/ksu_config`、`/ksu_block_modules`；
     `block_modules` 默认 `vr,vklp,vklp_smaps_rollup,oplus_secure_guard,oplus_secure_guard_new,mkp`；
   - `load_module()`：解析 ELF64 `.symtab` 所有 `SHN_UNDEF`；临时把
     `/proc/sys/kernel/kptr_restrict` 写 1（Drop 时恢复），顺序读 `/proc/kallsyms`
     （只读前 3 字段的内核符号，遇模块符号行停止；名字截断到首个 `$` 或 `.llvm.`；
     首个匹配优先），把命中的 symtab 条目改写为 `SHN_ABS` + 地址；
   - 调 `init_module(buffer, params)`；若因 vermagic 不匹配失败，则读 `/dev/kmsg`
     的 `version magic '...' should be '...'`，就地替换 `.modinfo` 的 `vermagic=`
     并重试一次（cepheus 同树构建 vermagic 一致，本项目暂未实现该兜底）；
   - 卸载 `/proc`；`unlink("/init")` 后 `symlink("/init.real" 或 "/system/bin/init", "/init")`；
   - `main()` 再 `execve("/init", argv, envp)` 交回真 init。
3. 发行/安装：AnyKernel3/管理器侧替换 boot ramdisk `/init`，原 init 保留为
   `/init.real`；`kernelsu.ko` 放 ramdisk 根。

## 本项目采用

- 仅实现上述必要路径（不实现 vermagic 替换、kallsyms 全量 Rust 生态依赖），
  用 freestanding C + 原始 aarch64 syscall 自写，见 `packaging/lkmloader/lkmloader.c`。
- 保留水印/参数：`/ksu_config`（可选）+ `block_modules=`；`kptr_restrict` 写失败时
  不加载模块（避免把符号绑定到 0 地址），直接交回 init。
- 设备端备份 boot.img 已离线解析核实：ramdisk `/init` 为 3.67 MB 静态 ELF、`/proc` 目录存在、
  无 `/dev/kmsg` 节点（ramdisk `/dev` 为空，loader 会 mknod 1:11）。
