# 决策：纳入 BakaSU 顶层 uapi/ 的 6 个头文件（规则 13 报告后经用户确认）

- 日期：2026-12-19
- 状态：已获用户确认并实施
- 触发：规则 13 停止报告 → 用户选择"确认内嵌 6 个 uapi 头文件"

## 报告内容（摘要）

- BakaSU（main @ `07ca95c7633ef9eacdad4690c25487610b5720ef`）`kernel/include/uapi` 是指向
  仓库顶层 `uapi/` 的符号链接（`../../uapi`）；`kernel/` 内 12 处 `#include "uapi/..."` 需要以下 6 个文件：
  `uapi/app_profile.h`、`uapi/feature.h`、`uapi/ksu.h`、`uapi/selinux.h`、`uapi/sulog.h`、`uapi/supercall.h`。
- 这些文件位于 BakaSU `kernel/` 目录之外，README 概括声明 kernel/ 以外为 GPL-3.0-or-later。
- 但 6 个文件首行均有逐文件 SPDX：`GPL-2.0-only WITH Linux-syscall-note`（标准内核 UAPI 许可），
  与 GPL-2.0-only 内核兼容。

## 用户决定

同意将这 6 个头文件原样纳入内核树。

## 实施

- 移除工作树中 10 字节的 `drivers/kernelsu/include/uapi`（cp 未保留符号链接的残留）。
- 新建目录 `ack-6.18/drivers/kernelsu/include/uapi/` 并原样放入 6 个头文件（大小与上游一致：
  1486 / 466 / 280 / 1639 / 664 / 13600 字节，SPDX 首行一致）。
- 不保留指向树外的符号链接，保持内核树自包含。
- `drivers/kernelsu/Kbuild` 已含 `-I$(src)/include`；`preinit_runner.mk` 的 `-I$(KSU_SRC)/include`
  与 `$(KSU_SRC)/include/uapi/*.h` 依赖均直接生效，无需修改构建脚本。

## 验证

- 本地：目录/大小/SPDX 检查通过；`grep '#include "uapi/*.h"'` 统计 21 处引用均可由该目录解析。
- CI：推送后由 build-gki workflow 验证编译。
