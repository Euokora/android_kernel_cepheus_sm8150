# 决策：内核修复 + ROM 移植双轨并行

- 日期：2026-12-20
- 状态：用户已定方向；ROM 移植基底与目标 Android 版本待确认
- 关联：`memory/blockers/boot-image-validation.md`、`memory/decisions/2026-12-20-ack-only-max-hardware-policy.md`、`memory/references/qaz6750-projects.md`

## 背景
- 用户明确目标为「完整可用的 ROM」，而非仅「最小启动 + 串口/屏幕调试」。
- 用户 2026-12-20 判断并拍板：内核换成 6.18 GKI 后，现有 ROM 必须一并移植；「内核要修复，ROM 也要适配，内核换了 ROM 也必须要移植一个」。
- 现有 ROM 为第三方移植、基于 4.14 内核（CP2A.260605.016 / 4.14.357-XTurbo），设备已断开连接，本阶段不真机测试。

## 分层兼容性结论（2026-12-20 分析，作为双轨依据）
1. 内核启动 + UART/串口 + 显示：已通，不依赖 ROM。
2. first-stage init 挂载 super：卡在 UFS 探测约 9s 触发 init 10s 超时（内核侧可修，非 ROM 兼容问题）。
3. Android framework / Zygote：用户空间与内核版本弱耦合，大概率可起。
4. Vendor HAL + 4.14 内核模块：硬不兼容；4.14 的 .ko 无法加载进 6.18；换 ROM 也不能省掉这层模块重写。

结论：换 ROM 无法回避 vendor 模块重写；但在「完整可用」目标下，system/vendor 的 HAL 与框架需要按 6.18 重新组织，故采纳双轨。

## 决定
- 内核轨：继续修 UFS 探测慢（GDSC/ICC/依赖时序），保持不自动真机测试；按规则 4 先只读侦察出计划、等用户确认后再改 ack-6.18/。
- ROM 轨：启动 ROM 移植规划；须先确定基底与目标 Android 版本，再决定 device tree/vendor blobs/模块加载方案。

## cepheus 分区约束（决定 ROM 形态）
- A-only，retrofit 动态分区（super 含 system/vendor/product），独立 boot，无 init_boot/vendor_boot，无 A/B slot。
- 标准 GKI 依赖 vendor_boot 承载 vendor 模块；在 cepheus 上只能走「boot ramdisk 注入」或「新建 vendor_boot 分区」两条路之一。

## 待用户确认（ROM 移植前提）
- 基底：LineageOS/AOSP 源码构建 / 现成 GSI + 自建 GKI vendor 层 / 现有第三方 ROM 原地重建 vendor 层。
- 目标 Android 版本（决定 VNDK/HAL 接口与 GSI 版本）。
- 是否能取得目标 ROM 源码与 proprietary blobs。
