# 决策：启用 SM8150 ICC 驱动；ramoops 布局与原厂对齐

- 日期：2026-12-20
- 状态：已实施（待 CI / 真机验证）

## 决定

1. 在 `device/xiaomi/cepheus/cepheus.config` 启用 `CONFIG_INTERCONNECT_QCOM_SM8150=y`。
   - 依据：`sm8150.dtsi` 的 `usb_1`/`ufs_mem_hc`/`gpi_dma2` 等节点带 `interconnects`，缺少 provider 时 `of_icc_get()` 返回 `-EPROBE_DEFER`，导致 `dwc3-qcom`、`ufs-qcom` 等永不 probe；这是首次真机无 USB 枚举/无 UFS 的直接原因。
2. DTS `ramoops@a1600000` 采用原厂 4.14 相同属性集（record-size/pmsg-size/ecc-size/max-reason，不设 console-size）。
   - 依据：原厂 pstore/ramoops 按自身 DT 布局解析；布局一致时 6.18 panic dump 可在恢复原 boot 后由原系统 `/sys/fs/pstore/dmesg-ramoops-*` 读回，形成无需 UART 硬件的日志通道。
3. 调试期诊断镜像使用 cmdline `rdinit=/nonexistent` 强制内核探测完成后 panic 落盘到 ramoops；验证完成后不写入正式 AnyKernel3 流程。

## 备选与未采纳

- 同时启用 LLCC/TSENS/CPR/CPUFreq：非 USB/UFS 探测必需，留待后续模块阶段，减少单次变更面。
- 用 UART2 调试串口抓早期日志：引脚/测试点未确认、需额外硬件，暂不作为主通道；保留 `uart2` console DT。
- 原厂 ramoops 无 console zone：6.18 不再写 console 区；若后续需要 6.18 自身读取上次 console，可在独立调试构建中另行约定，不能破坏与原厂布局的兼容。
