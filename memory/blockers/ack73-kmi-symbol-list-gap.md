# 阻塞：ACK 7.3 LTS 分支 KMI 符号列表缺少 partner 列表

- 日期：2026-12-26
- 状态：待用户决策
- 关联：`scripts/check_kmi_symbols.sh`、`.github/workflows/build-gki.yml`、`ack-7.3/gki/aarch64/symbols/`

## 事实

- `ack-7.3`（`android18-7.3-lts`）的 `gki/aarch64/symbols/` 只有 5 个文件：
  `base`(3 行)、`db845c`(2122)、`desktop`(0)、`kunit`(37)、`virtual_device`(1466)，去重后约 3.8k 符号。
- `android18-7.3`（非 LTS，7.3.2）通过 Gitiles 看到多一个 `pixel` 列表；两个分支都没有 6.18 时存在的
  `qcom`、`xiaomi`、`exynos`、`mtk`、`pixel`(lts) 等 partner 列表。
- 6.18 分支的 29 个 symbol 列表去重后约 10.7k 符号，包含 `__mutex_init`、`pm_stay_awake`、`pm_relax`、
  `register_kprobe`、`tracepoint_probe_register` 等；7.3-lts 通用列表不含这些（`mutex_init_generic` 在列表内）。

## 影响

- 用现有 `scripts/check_kmi_symbols.sh`（按 `gki/aarch64/symbols/*` 并集校验）：
  - 旧 6.18 `cepheus_touch.ko` 未定义符号 42 个，其中 `__mutex_init`、`pm_stay_awake`、`pm_relax` 不在 7.3 列表。
    7.3 头文件已把 `mutex_init()` 改为调用导出的 `mutex_init_generic`（在 7.3 列表内），但 7.3 中
    `pm_stay_awake`/`pm_relax` 仍为 `EXPORT_SYMBOL_GPL`（`drivers/base/power/wakeup.c`）却不在任何 7.3 列表里。
  - 因此即使面板驱动修好、7.3 构建通过，workflow 的 KMI 检查步骤仍会对 `cepheus_touch.ko` 报
    `pm_stay_awake`/`pm_relax` 非 KMI；`third_party/bakasu/kernelsu.ko`（外部 LKM）需要的
    `register_kprobe` 等符号也不在 7.3 通用列表内。
- 本项目 `.config` 用 gki_defconfig 且未开 `CONFIG_TRIM_UNUSED_KSYMS`，所以这些符号由本内核正常导出、
  模块可正常链接/加载；失败仅来自静态 KMI 白名单不完整。

## 备选方案（需用户拍板，不得自行改 `gki/aarch64/symbols`）

1. **改为对构建产物导出符号校验**：模块未定义符号必须全部出现在 `out/Module.symvers`（本次构建的
   vmlinux 导出表），保持“不修改符号列表”；KMI 列表差异作为报告项。适用于自建 ACK Image 场景。
2. **坚持严格 KMI 列表**：需上游补 partner 列表或由用户提供可用的 7.3 KMI 列表；否则触控需替换
   `pm_stay_awake`/`pm_relax` 等用法，BakaSU LKM 也需按 7.3 通用列表裁剪（可能不可行）。
3. **暂缓该门禁**：先让 CI 跑完整构建拿到产物，KMI 检查标注为 blocker 待解决；不推荐静默跳过。

## 状态更新（2026-12-27）

- 用户决定：7.3 KMI 静态门禁问题暂放一边，先推进硬件驱动移植（批次 1：按键/LED/NFC/WiFi/BT 树内驱动启用）。
- 该 blocker 仍待解决：CI 的 `Check vendor modules only use KMI symbols` 步骤仍按不完整列表校验 `cepheus_dummy/cepheus_touch`；待用户确认改为对 `out/Module.symvers` 校验后再修。BakaSU LKM 不参与该 KMI 步骤，当前只影响触控模块的静态检查。

## 处置（2026-12-27，用户确认）

- vendor 模块符号门禁已改为对照本次构建的 `out/Module.symvers`（`scripts/check_module_symbols.sh`），
  未在 7.3 KMI 列表中的已导出符号仅 note 报告；`gki/aarch64/symbols` 未修改。
- BakaSU LKM 因未解析符号（非导出）无法用普通 `modules.load` 加载，暂不注入 ramdisk，见
  `memory/discoveries/bakasu-lkm-loader.md` 与 `memory/decisions/2026-12-27-ci-unblock-module-symbol-gate-bakasu-deferred.md`。
- 2026-12-27 后续：已新增原创 `lkmloader`（`packaging/lkmloader/`）作为可选 `-bakasu` zip 的 `/init`
  包装器，运行时按 `/proc/kallsyms` 重写 `kernelsu.ko` 的 `SHN_UNDEF` 为 `SHN_ABS` 后 `init_module`，
  再 `execve /init.real`；内核基线未改动、KMI 符号列表未改动。待 CI 与真机验证；若 7.3 运行时兼容性
  失败，则退回“先真机测试批次 1 + 批次 2 移植”，BakaSU 留待后续。
