# 阻塞/待确认（规则 13）：BakaSU 官方集成依赖 kernel/ 之外的 6 个 uapi 头文件

- 日期：2026-12-19
- 状态：**等待用户确认**（规则 13：涉及 BakaSU `kernel/` 以外的源码文件必须停止报告）
- 触发：AI 构建（run 50493430824）在 `drivers/kernelsu/preinit/runner/runner.c:18`
  `fatal error: 'uapi/supercall.h' file not found`，且 `preinit/blob.S` 因 `runner.elf` 未生成而失败

## 事实（BakaSU main @ `07ca95c7633ef9eacdad4690c25487610b5720ef`）

1. 上游 `kernel/include/uapi` 是一个**符号链接**（git mode 120000，内容为 `../../uapi`，10 字节），
   指向仓库顶层 `uapi/` 目录。
2. `kernel/` 内共 17 处 `#include <uapi/...>` / `"uapi/..."`：
   - 12 处引用 BakaSU 自己的 6 个 UAPI 头（supercall.h 11 处 + app_profile.h / feature.h / selinux.h / sulog.h）：
     `kernel/compat/apatch_conflict.h`、`kernel/core/init.c`、`kernel/feature/dynamic_manager.h`、
     `kernel/manager/manager.c`、`kernel/policy/allowlist.c`、`kernel/policy/app_profile.h`、
     `kernel/policy/feature.h`、`kernel/policy/uid_policy.c`、`kernel/preinit/runner/runner.c`、
     `kernel/selinux/rules.c`、`kernel/sulog/event.h`、`kernel/supercall/dispatch.c`、`kernel/supercall/supercall.c`
   - 3 处引用内核自身 `uapi/linux/*.h`（与 BakaSU uapi 无关）。
3. 官方构建脚本 `kernel/tools/code_generation/preinit_runner/preinit_runner.mk` 依赖
   `$(KSU_SRC)/include/uapi/*.h`（即通过该符号链接指向顶层 uapi/）。
4. 顶层 `uapi/` 的 6 个文件（**在 BakaSU `kernel/` 目录之外**）：

   | 路径 | 大小 | SPDX（文件头首行） | blob(sha1) |
   |---|---|---|---|
   | `uapi/app_profile.h` | 1486 | `GPL-2.0-only WITH Linux-syscall-note` | `d38172a99c4c...` |
   | `uapi/feature.h` | 466 | `GPL-2.0-only WITH Linux-syscall-note` | `c540c2bd1256...` |
   | `uapi/ksu.h` | 280 | `GPL-2.0-only WITH Linux-syscall-note` | `f878e1570006...` |
   | `uapi/selinux.h` | 1639 | `GPL-2.0-only WITH Linux-syscall-note` | `f71951c9cd52...` |
   | `uapi/sulog.h` | 664 | `GPL-2.0-only WITH Linux-syscall-note` | `d5f148411652...` |
   | `uapi/supercall.h` | 13600 | `GPL-2.0-only WITH Linux-syscall-note` | `8002b9f7ae36...` |

## 许可证分析

- BakaSU README 概括："kernel 目录 GPL-2.0-only；除上面列出的文件/目录外其余都是 GPL-3.0-or-later"，
  按字面 `uapi/` 属于 GPL-3.0-or-later。
- 但每个 `uapi/*.h` 文件头都有**明确的逐文件 SPDX**：`GPL-2.0-only WITH Linux-syscall-note`
  （内核 UAPI 头文件的标准许可），比 README 的概括声明更具体、具有法律效力。
- 结论：这 6 个文件为 GPL-2.0-only + Linux-syscall-note 例外，与 GPL-2.0-only 内核兼容，
  可合法进入内核树（与内核自身 `include/uapi/` 的许可一致）。
- 该结论推翻了此前 `memory/decisions/2026-12-19-bakasu-inline-not-lkm.md` 中
  "仅接入 BakaSU kernel/ 目录"的简单判断：官方集成实际还需这 6 个 uapi 头文件。

## 当前树状态导致编译失败的原因

- 内嵌时从 Windows 工作区复制（`cp -r`）把 `kernel/include/uapi` 符号链接变成了一个 10 字节普通文件
  （内容 `../../uapi`），`drivers/kernelsu/include/uapi` 不是目录，头文件找不到。

## 待用户确认的处理方案

- **方案 1（推荐）**：将这 6 个 `GPL-2.0-only WITH Linux-syscall-note` 的 uapi 头文件原样放入
  `ack-6.18/drivers/kernelsu/include/uapi/`（替换那个 10 字节文件为真实目录），自包含、无符号链接；
  `kernel/Kbuild` 已有 `-I$(src)/include`，`preinit_runner.mk` 的 `-I$(KSU_SRC)/include` 也直接生效。
  许可证兼容，然后在 `memory/decisions/` 记录规则 13 的报告与确认，继续构建。
- **方案 2**：不引入 kernel/ 之外的文件 → BakaSU 无法编译，则回退内嵌（恢复 `gki_defconfig` 中
  `# CONFIG_KSU is not set`/去除 CONFIG_KSU=y，移除 drivers/kernelsu 与 Makefile/Kconfig 接入），等待用户另定方案。

等待用户选择后才修改 ack-6.18/。
