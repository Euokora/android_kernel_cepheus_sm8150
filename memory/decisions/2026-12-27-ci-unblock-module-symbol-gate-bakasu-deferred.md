# CI 解锁：模块符号门禁改对照 Module.symvers；BakaSU LKM 暂不注入 ramdisk

- 日期：2026-12-27
- 状态：用户确认执行（选项 A）
- 关联：`memory/blockers/ack73-kmi-symbol-list-gap.md`、`memory/discoveries/bakasu-lkm-loader.md`、`.github/workflows/build-gki.yml`、`scripts/check_module_symbols.sh`

## 决策

1. **模块符号门禁**：由于 ACK 7.3 LTS 的 `gki/aarch64/symbols/` 只有通用列表（缺 partner 列表），
   将 vendor 模块（`cepheus_dummy`、`cepheus_touch`）的未定义符号校验改为对照本次内核构建的
   `out/Module.symvers`（真实导出表），确认模块能由本内核加载；未出现在 `gki/aarch64/symbols`
   的符号作为 note 输出（不失败）。不修改任何符号列表。旧脚本 `scripts/check_kmi_symbols.sh` 保留。
2. **BakaSU**：BakaSU/KernelSU LKM 不是普通可加载模块（保留未导出符号，设备侧需
   `ksuinit`/`lkmloader` 用 `/proc/kallsyms` 改写符号后再加载）。CI 用
   `KBUILD_MODPOST_WARN=1` 构建出 `kernelsu.ko` 作为 artifact（`dist/vendor_modules/`），
   **不注入 boot ramdisk、不写入 `modules.load`**；`anykernel.sh` 的 kernelsu 注册块已移除。
   BakaSU LKM 加载器方案另立阻塞项/后续工作。
3. 批次 1（按键/LED/NFC/WiFi/BT）的模块暂存与 AnyKernel3 打包继续执行并产出可刷包（无 root）。

## 验证计划

- 推送后 CI 验证：符号检查（Module.symvers）、模块依赖闭包/加载顺序、AnyKernel3 zip 内容、artifact 上传。
- 真机未刷。
