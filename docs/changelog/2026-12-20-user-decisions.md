# 2026-12-20 用户裁决：专注 ACK、尽可能适配硬件、ACK 标准方式加载驱动

- 触发：用户答复阶段 1 待确认事项
- 性质：决策记录（未修改 `ack-6.18/`、`device/`、`vendor_modules/`）

## 用户决定

1. 尽可能移植适配硬件；是否修改驱动源码不重要，只要驱动能很好地驱动硬件（非质量妥协，规则 15–18 质量门禁继续执行）。
2. 使用符合 ACK 6.18 标准的方式加载驱动。
3. 不做主线/UEFI 双轨（“主线”指启动 Linux 发行版的内核），专注 ACK 6.18。

## 落地

- 新增 `memory/decisions/2026-12-20-ack-only-max-hardware-policy.md`：
  - 定义“ACK 6.18 标准加载方式”= 内核树内驱动（内置或树内模块，随 ACK Image/modules 构建）或 vendor 模块 `.ko`（KMI 符号内，vendor_boot `/lib/modules/modules.load` 由 first-stage init 加载）；禁止 4.14 ABI 模块/LKM 修补/修改 KMI 符号表。
  - P6 取消；P1 仅作事实/结构参照；P4/P5/P7 限 ACK 升级；P2/P3/P8 保留。
- 更新 `memory/blockers/phase1-open-questions.md`：
  - B1：9 模块全部在范围内、分期实现、不得永久排除；顺序按建议。
  - B2：采用 standalone ICE（`crypto@1d90000` + `qcom,ice` + yaml 兼容项追加）。
  - B3：NFC VEN 采用 GPIO 103，IRQ 47、FIRM 48，通用 `nxp,nxp-nci-i2c`；真机失败即停复核。
  - B4：方向为优先验证 AP 直连 I2C/IIO；SLPI/FastRPC 为后备；保留 blocker 待阶段 4 前只读验证。
  - B5：device 配置片段 + 自写板级 DTS + 必要 SoC dtsi/binding 增补；DTS 位置与 reserved-memory/memory/stdout-path 数值待阶段 2 草案确认。
- `memory/decisions/2026-12-20-forward-compatible-strategy.md` 顶部标注 P6 作废及修订说明。

## 下一步

- 输出阶段 2 执行计划（配置片段、板级 DTS 草案、SoC dtsi 最小增补、dummy vendor 模块与 vendor_boot ramdisk、Actions 构建/验证改动），等待用户确认后写入。
