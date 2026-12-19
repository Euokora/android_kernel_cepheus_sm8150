# 决策：BakaSU 以内嵌方式集成，不采用 LKM；不启用 SUSFS 与 KPM

- 日期：2026-12-19
- 状态：已采纳
- 相关规则：project.md 规则 10 / 13、"BakaSU（内嵌到 ack-6.18/）"、阶段 0 步骤 7

## 决策内容

1. **BakaSU 以内嵌（built-in，`CONFIG_KSU=y`）方式编译进 ack-6.18/ 内核，不采用 LKM 修补方案。**
   - cepheus（Xiaomi Mi 9）是 Android 9 时代设备，没有 Android 12+ GKI 2.0 的 vendor_boot 分区结构；LKM 方案依赖对 boot/ramdisk 的修补以及模块的加载顺序与签名链路，在本项目的"内核 + 首次启动 init"自建启动链下不可行，也非首选。
   - 内嵌方式使 root 能力在首次启动即存在，不依赖用户空间修补 boot/ramdisk；KSU 作为内核内建代码可以直接调用内核内部符号，不受 vendor 模块 KMI 符号表限制，也不会修改 KMI 符号列表。
   - BakaSU 官方文档（https://bakasu.org/zh-Hans/guide/build）支持将 BakaSU 直接集成进内核源码树，并支持 GKI 2.0（5.10+，含 6.x）的 Tracepoint Syscall Redirect hook。

2. **明确不启用 SUSFS。**
   - 不设置 `CONFIG_KSU_SUSFS=y`（保持默认 n），不应用任何 susfs4ksu 补丁，不引入 fs/susfs.c 等文件。
   - 任何构建配置中不得出现 `CONFIG_KSU_SUSFS*` 选项。

3. **明确不实现/不启用 KPM。**
   - 不引入 KPM 相关源码与配置项。
   - 经检查，BakaSU 当前 main 分支（commit 07ca95c7633ef9eacdad4690c25487610b5720ef）的 `kernel/Kconfig`、`kernel/Kbuild`、`kernel/Makefile` 中不存在 KPM 配置项，无需额外关闭。

4. **接入 BakaSU 的 `kernel/` 目录（GPL-2.0-only）及其编译必需的顶层 `uapi/` 6 个头文件。**
   - `kernel/` 以外部分（manager、userspace 等）为 GPL-3.0-or-later，不得进入内核树。
   - 顶层 `uapi/*.h`（app_profile/feature/ksu/selinux/sulog/supercall）虽在 kernel/ 外、README 概括称 GPL-3.0，
     但逐文件 SPDX 为 `GPL-2.0-only WITH Linux-syscall-note`，与内核兼容；经规则 13 报告并由用户确认后纳入
     `drivers/kernelsu/include/uapi/`，见 `2026-12-19-bakasu-uapi-headers.md`。
   - 详细核实记录见 `memory/discoveries/bakasu-integration.md`。
