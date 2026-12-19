# 阶段 1 参考源使用与代码边界决策

- 日期：2026-12-20
- 背景：阶段 1 只读侦察需要查阅 4.14 downstream 设备树、Windows 驱动状态与 mainline 移植资料；参考目录 `references/` 当前为空且要求只读不改。

## 决策

1. **参考来源仅通过只读 WebFetch/WebSearch 查阅，不 clone/fetch 内核源码，不在构建中动态拉取或打补丁**（规则 2/3）。
2. **参考事实以文档摘录形式写入 `docs/hardware-facts.md` 与 `memory/references/phase1-sources.md`，注明 URL/仓库路径**；不复制 vendor 驱动代码片段进仓库（规则 12）。
3. **阶段 1 不修改 `ack-6.18/`、`device/`、`vendor_modules/`**；只新增 `docs/` 与 `memory/` 文档（规则 4）。
4. 所有硬件数值（GPIO、IRQ、I2C 地址、供电、固件名）在后续 DT 草案中必须再次与目标 binding/4.14 文档核对，本文件仅作侦察结论。
5. 发现与本地 6.18 binding 冲突的点（UFS ICE、NFC VEN、cepheus DTS 缺失、gki 配置极简）记录在 `memory/blockers/phase1-open-questions.md`，等待用户裁决后再在阶段 2 修改。
