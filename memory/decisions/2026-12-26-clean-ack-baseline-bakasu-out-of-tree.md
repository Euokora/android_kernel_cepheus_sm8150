# 决策：ACK 7.3 内核树保持洁净基线，BakaSU 改为树外 LKM

- 日期：2026-12-26
- 状态：已实施，待 CI 验证
- 关联：`project.md`（规则 10）、`third_party/bakasu/`、`.github/workflows/build-gki.yml`、`memory/decisions/2026-12-26-ack73-baseline-and-bakasu-lkm.md`

## 决定

用户明确要求：`ack-7.3/` 是干净 ACK 基线；除必须写进内核的最小改动外，其余一律作为模块、按 ACK 标准组织。此前把 BakaSU 源码 vendored 进 `ack-7.3/drivers/kernelsu/` 并用 `CONFIG_KSU=m` 接入的做法作废。

1. **BakaSU 移出内核树**：上游 `kernel/` 快照（GPL-2.0-only）放到 `third_party/bakasu/`；`ack-7.3/drivers/kernelsu/` 删除，`ack-7.3/drivers/Kconfig`、`drivers/Makefile` 还原为导入基线（commit `8ed5173190ae`）。
2. **内核配置不含 BakaSU**：`device/xiaomi/cepheus/cepheus.config` 删除全部 `CONFIG_KSU*`；`kernelsu.ko` 通过外部模块方式构建：
   `make -C ack-7.3 O=out ARCH=arm64 LLVM=1 M=third_party/bakasu CONFIG_KSU=m CONFIG_KSU_TRACEPOINT_HOOK=y CONFIG_KSU_MULTI_MANAGER_SUPPORT=y modules`
   （`CONFIG_KSU*` 仅是 Kbuild make 变量，由 `Kbuild` 与 `tools/ddk_compatible.mk` 消费；不进入 `.config`/autoconf）。
3. **workflow 门禁**：
   - 配置阶段断言 `ack-7.3/drivers/kernelsu` 不存在、`drivers/Kconfig` 与 `drivers/Makefile` 不含 `kernelsu`、`out/.config` 不含 `CONFIG_KSU`；
   - 新增 out-of-tree 构建步骤产出 `third_party/bakasu/kernelsu.ko`，产物收集与 AnyKernel3 注入路径改到该文件；
   - 末尾检查 `ack-7.3` 仍无 BakaSU 源码/钩子，`gki/aarch64/symbols` 未改。
4. **`scripts/verify_kernel_tree.sh` 增加洁净基线检查**：`drivers/kernelsu` 不存在、`drivers/Kconfig|Makefile` 无 `kernelsu`、`third_party/bakasu/Kbuild` 存在。
5. **留在 `ack-7.3/` 内的最小必要改动**（其余硬件/root 方案全部模块化）：
   - `sm8150.dtsi`（UFS standalone ICE + `UFS_PHY_GDSC` power-domain + `ice crypto@1d90000`）与板级 `sm8150-xiaomi-cepheus.dts`、`qcom/Makefile`；
   - DT bindings 增补（`qcom.yaml`、`qcom,inline-crypto-engine.yaml`、`qcom,ufs.yaml`、`st,fts.yaml`、`samsung,ea8076-f1mp.yaml`）；
   - EA8076 面板驱动 + panel Kconfig/Makefile：必须内建。DRM_MSM 为内建并在内核 initcall 期 probe，ramdisk 模块在 init 启动后才由 first-stage init 加载，面板若做模块会晚于 DRM probe，首屏与 `DRM_CLIENT_LOG` 早期日志丢失；且 7.3 的 `gki/aarch64/symbols` 不含 `drm_panel_*`/`mipi_dsi_*`，无法通过本项目 KMI 门禁；
   - `u_serial.c` console 回放缓冲 128 KiB：仅调试必需，保留早期启动日志；不属于可模块化范围；
   - `scripts/setlocalversion`：项目既有内核命名规则（`<版本>-Euokora-<12位HEAD>`，见 `memory/decisions/2026-12-19-kernel-naming.md`）的钩子；7.3 迁移时漏迁，CI run `51967060299` 构建成功后在 release check 暴露（release 为上游拼接），已补回。
6. **7.3 DRM panel API 适配**：Linux 7.3 移除了 `drm_panel_init()`（同时 `drm_panel_init` 符号已不导出），panel probe 改为 `devm_drm_panel_alloc(dev, struct samsung_ea8076_f1mp, panel, funcs, DRM_MODE_CONNECTOR_DSI)`；`mipi_dsi_attach()` 改为 `devm_mipi_dsi_attach(dev, dsi)`；remove 只保留 `drm_panel_remove()`（参考 7.3 `panel-samsung-ams639rq08.c`）。

## 验证

- `sh -n scripts/verify_kernel_tree.sh`、`sh -n packaging/anykernel3/anykernel.sh` 通过；
- `scripts/verify_kernel_tree.sh` PASS（含洁净基线项）；
- workflow YAML 解析通过；
- CI run `51962330998`（旧树内 BakaSU 提交）在面板驱动编译失败：`drm_panel_init` undeclared → 已按 7.3 API 修复；
- CI run `51967060299`（提交 `72441916c`，洁净基线生效）：Image/modules/DTB 构建成功，configure 阶段洁净基线断言通过；在 `Check kernel.release matches expected` 失败（7.3 迁移漏迁 `scripts/setlocalversion` 钩子）→ 已补回，本地验证 `setlocalversion ack-7.3` 输出 `7.3.6-Euokora-72441916c50c`。
- CI run `51970942675`（提交 `e508e587b`）：release/UTS/banner、dtbs_check、vendor modules（cepheus_dummy + cepheus_touch）全部通过；BakaSU 外部模块全部对象在 7.3 下编译通过，链接失败 `cannot open ./preinit/blob.o`——根因是 `third_party/bakasu/preinit/blob.S`（及 `.clangd.example`、`.vscode` 辅助文件）从未被 git 跟踪（旧 6.18 import 也遗漏），已补入；待下一次 CI 验证链接/modpost/KMI。
