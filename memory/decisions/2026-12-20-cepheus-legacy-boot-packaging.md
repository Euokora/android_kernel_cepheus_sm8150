# 决策：cepheus 采用旧分区模式 boot-only 的 AnyKernel3 卡刷包

- 日期：2026-12-20
- 状态：已实现，待 CI 与真机验证（用户本轮指出 cepheus 为无 init_boot、仅 boot + super 的旧分区模式并询问卡刷包）
- 关联：`memory/blockers/boot-image-validation.md`、`memory/decisions/2026-12-20-ack-only-max-hardware-policy.md`

## 事实

- cepheus 为 A-only；retrofit 动态分区 ROM 有 `super`（system/vendor/product 等），但 `boot` 是独立物理分区，无 `init_boot`、无 `vendor_boot`、无 A/B slot。
- 参考 LineageOS sm8150-common 非 VAB/VAB=false 配置：boot header v2、DTB 在 boot image 内、独立 dtbo 分区、boot 分区 128 MiB、kernel `Image`（非 legacy 动态分区模式）、ramdisk LZ4。
- 此前只有 Image/DTB/modules 与 vendor_boot 风格 cpio，没有可刷写 boot 镜像。

## 决策

1. 卡刷包采用 AnyKernel3 模式：在设备 recovery 读取现有 `boot` 分区 → 解包 → 替换 `Image` 与 `dtb` → 覆盖现有 ramdisk 并注入 `cepheus_touch.ko` 到 `/lib/modules` 与 `modules.load` → 重打包写回 boot。保留 ROM ramdisk/cmdline；不写 `super` 内分区、dtbo、vbmeta。
2. 运行时（update-binary/updater-script/ak3-core.sh/magiskboot/busybox）随仓库提交并在 `packaging/anykernel3/` 固定来源与许可证；workflow 不在构建时联网下载工具（仅保留既有 AOSP clang 下载）。
3. 产物命名 `cepheus-AnyKernel3-<内核版本>-Euokora-<12位提交节选>.zip`，随 `dist/*` 一起进入 artifact。
4. 移除 vendor_boot 风格的 `vendor-ramdisk-modules-*.cpio.gz` 产物（cepheus 无 vendor_boot 分区）。
5. 触控依赖补齐：`CONFIG_I2C=y`、`CONFIG_I2C_QCOM_GENI=y`、`CONFIG_QCOM_GPI_DMA=y` 与 `&gpi_dma2` enabled；否则 i2c17 无法 probe。

## 未决/限制

- 仅替换 kernel+DTB 不写 dtbo；原 ROM dtbo overlay 与自写完整 DTB 的叠加兼容性待真机确认（失败即停并保留日志）。
- first-stage init 是否读取 boot ramdisk `/lib/modules/modules.load` 待真机确认。
- 最小启动仍缺显示（EA8076 panel + DRM MSM）与 USB/ADB（dwc3-qcom + QMP USB + PM8150B Type-C）等，见 changelog 与 blocker。
