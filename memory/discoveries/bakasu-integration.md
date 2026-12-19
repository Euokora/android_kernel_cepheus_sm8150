# 发现：BakaSU 官方集成方式、接入路径与许可证核实

- 日期：2026-12-19
- 来源：
  - https://github.com/Baka-SU/BakaSU （2026-12-19 克隆 main 分支）
  - https://raw.githubusercontent.com/Baka-SU/BakaSU/main/kernel/setup.sh
  - https://raw.githubusercontent.com/Baka-SU/BakaSU/main/kernel/Kconfig
  - https://raw.githubusercontent.com/Baka-SU/BakaSU/main/kernel/Kbuild
  - https://bakasu.org/zh-Hans/guide/build
  - https://bakasu.org/zh-Hans/guide/manual-integrate
  - https://raw.githubusercontent.com/Baka-SU/BakaSU/main/docs/README.md

## 版本

- 仓库：https://github.com/Baka-SU/BakaSU
- 分支：main
- 克隆时 HEAD：`07ca95c7633ef9eacdad4690c25487610b5720ef`（2026-12-19 10:22:54 +0100，`manager: update translations from Weblate (#689)`）
- 克隆命令（仅在临时目录做参考，不进入构建）：`git clone --depth 1 https://github.com/Baka-SU/BakaSU bakasu-src`

## 许可证

- `kernel/` 目录（含 `kernel/LICENSE`，GPL-2.0 文本）：**GPL-2.0-only**，与 Linux 内核兼容。
- 除 `kernel/` 与美术资源外，其余（`manager/`、`userspace/`、`uapi/` 等）：**GPL-3.0-or-later**，不得进入内核树。
- 结论：仅搬运 `kernel/` 目录内容进入 ack-6.18/，许可证兼容，符合 project.md 规则 13。

## 官方集成脚本 setup.sh 实际行为

`kernel/setup.sh`（在 `kernel/` 目录内，GPL-2.0-only）：

1. `git clone https://github.com/Baka-SU/BakaSU KernelSU`（在 GKI 根目录，或 `common/` 下）。
2. `cd drivers && ln -sf "$(realpath --relative-to=drivers ../KernelSU/kernel)" kernelsu`（符号链接到 BakaSU 的 `kernel/` 目录）。
3. `drivers/Makefile` 末尾追加：`obj-$(CONFIG_KSU) += kernelsu/`。
4. `drivers/Kconfig` 的 `endmenu` 前插入：`source "drivers/kernelsu/Kconfig"`。

即：**编译进内核树的只有 BakaSU 的 `kernel/` 目录**；KernelSU 仓库其余部分不参与内核构建。

## 接入的内核树路径（相对 ack-6.18/）

- `drivers/kernelsu/`（BakaSU `kernel/` 的全部内容：Kbuild、Kconfig、LICENSE、core/、hook/、feature/、infra/、manager/、policy/、preinit/、runtime/、selinux/、sulog/、supercall/、compat/、include/、tools/）
- `drivers/Makefile`（新增一行 `obj-$(CONFIG_KSU) += kernelsu/`）
- `drivers/Kconfig`（新增一行 `source "drivers/kernelsu/Kconfig"`）

### 钩子方式

- GKI 2.0（5.10+，含 6.x）默认且官方支持的钩子：**Tracepoint Syscall Redirect**（`CONFIG_KSU_TRACEPOINT_HOOK`，Kconfig choice 默认项）。
  - 走 GKI tracepoint / syscall 重定向机制，**不需要**修改 `fs/`、`kernel/`、`security/` 等内核源码文件。
- Manual Hook（`CONFIG_KSU_MANUAL_HOOK`）才需要手工修改以下内核源文件：
  `fs/stat.c`、`fs/exec.c`、`fs/open.c`、`kernel/reboot.c`、`kernel/sys.c`（6.8+ 必须）、`fs/read_write.c`（6.8+ 必须）、`security/selinux/{selinuxfs.c,ss/services.c,hooks.c}`（仅 !KALLSYMS_ALL 时去 static）。
  **本项目不采用 Manual Hook**，因此不触碰这些文件。
- SUSFS（`CONFIG_KSU_SUSFS`，Default n）需要另行应用 susfs4ksu 内核侧补丁（`fs/susfs.c` 等），本项目明确不启用。
- KPM：经检查 `kernel/Kconfig`、`kernel/Kbuild`、`kernel/Makefile` 中**不存在**任何 KPM 配置项或源码引用，无需显式关闭。

## Kconfig 关键选项（BakaSU kernel/Kconfig）

- `CONFIG_KSU`（tristate，default y，select KALLSYMS）— 本项目用 `=y` 内嵌。
- choice "KernelSU Hooking Method"（depends on KSU，default `KSU_TRACEPOINT_HOOK`）：
  - `CONFIG_KSU_TRACEPOINT_HOOK` — GKI2 5.10+，默认
  - `CONFIG_KSU_MANUAL_HOOK` — 3.4+，需手工 patch
  - `CONFIG_KSU_SUSFS` — 需 susfs4ksu 内核补丁（depends on THREAD_INFO_IN_TASK && 64BIT）
- `CONFIG_KSU_MULTI_MANAGER_SUPPORT`（default y）
- 无 KPM 选项。

## 构建集成注意点（kbuild 层面，内嵌前必须处理）

1. `kernel/Kbuild` 开头检查 `$(realpath $(dir Kbuild))/../.git` 是否存在，不存在直接
   `$(error You should use BakaSU as a git submodule instead of copying code directly)`。
   官方依赖 `drivers/kernelsu` 是指向 `KernelSU/kernel` 的符号链接（realpath 后 `../.git` 为 KernelSU 仓库）。
   直接复制目录进 ack-6.18/ 会导致该检查失败。
2. `kernel/Kbuild` 中 `$(shell cd $(KSU_SRC); [ -f ../.git/shallow ] && git fetch --unshallow)`：
   在构建时执行 git fetch，违反本项目"构建时不 fetch"约束，且树内无 .git 时不可用。
3. 版本号来源依赖 git：`KSU_LOCAL_VERSION := git rev-list --count HEAD`、`KSU_VERSION := 30000 + count + 700`、
   `KSU_TAG_NAME := git describe --abbrev=0 --tags`、`KSU_COMMIT_SHA := git rev-parse --short=8 HEAD`。
4. `kernel/` 目录内 `EXPORT_SYMBOL` 出现次数为 0 → 不会改动 KMI 符号导出。
5. 若 `CONFIG_KALLSYMS_ALL` 未开，会 include `tools/static_export_check.mk`（需在 6.18 defconfig 中确认）。

## 快照版本号（用于替代 Kbuild 的 git 查询）

在临时目录对 BakaSU 做完整历史克隆（`git fetch --unshallow --tags`）后计算得到：

- `git rev-list --count HEAD` = **4637**
- `KSU_VERSION` = 30000 + 4637 + 700 = **35337**
- `git describe --abbrev=0 --tags` 在该 commit 无 tag → 上游 Kbuild fallback `v4.1.0`
- `git rev-parse --short=8 HEAD` = **07ca95c7**
- 分支：`main`

## 内嵌结果

- 已复制到 `ack-6.18/drivers/kernelsu/`，共 176 个文件（与上游 `git ls-files kernel` 数量一致；
  `preinit/blob.S`、`.clangd.example`、`.vscode/*` 虽被上游 `.gitignore` 匹配，但上游是强制跟踪的，已 `git add -f` 纳入）。
- 接入提交：`f9f3f8b035b6ce9ac3066a2ef7ed59b0c84bef59`（author/committer AEBC08）。
- 改动文件：`drivers/kernelsu/`（新增 176 文件）、`drivers/Makefile`（+1 行）、`drivers/Kconfig`（+1 行）、
  `arch/arm64/configs/gki_defconfig`（`CONFIG_KSU=y`、`# CONFIG_KSU_SUSFS is not set`）。
- Kbuild 适配理由见 `memory/decisions/2026-12-19-bakasu-kbuild-adaptation.md`。

## 结论

- 官方接入路径仅涉及 BakaSU `kernel/`（GPL-2.0-only）→ 允许继续。
- 采用 Tracepoint Syscall Redirect hook（GKI 2.0 默认），不改动内核源码树中 `kernel/`、`fs/` 等既有文件；仅新增 `drivers/kernelsu/` 与 `drivers/Makefile`、`drivers/Kconfig` 各一行。
- 需对 BakaSU `kernel/Kbuild` 做最小适配：去掉对 `.git` 的检查与 `git fetch --unshallow`，把版本号固定为克隆时上游的值（详见后续 decisions 记录）。

## 更正与补充（2026-12-19 构建暴露）

- **官方集成不止 kernel/**：上游 `kernel/include/uapi` 是指向仓库顶层 `uapi/` 的符号链接（`../../uapi`），
  `kernel/` 内 17 处 `#include "uapi/..."` 依赖顶层 `uapi/` 的 6 个头文件
  （`app_profile.h`、`feature.h`、`ksu.h`、`selinux.h`、`sulog.h`、`supercall.h`）。
- 这 6 个文件虽在 `kernel/` 外、README 概括称 GPL-3.0-or-later，但**每个文件头均有逐文件 SPDX
  `GPL-2.0-only WITH Linux-syscall-note`**（标准内核 UAPI 许可），与 GPL-2.0-only 内核兼容。
- Windows 上 `cp -r` 未保留该符号链接，`drivers/kernelsu/include/uapi` 目前是 10 字节普通文件，导致 CI
  编译 `preinit/runner/runner.c` 失败。详细报告与待确认方案见 `memory/blockers/bakasu-uapi-headers-license.md`。
