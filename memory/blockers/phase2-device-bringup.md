# 阻塞：阶段 2 真机验收（等待用户刷机与串口日志）

- 日期：2026-12-20
- 状态：**等待用户执行**（CI 构建侧已全绿，真机侧尚未验证）

## 已完成（CI 侧）

- run `50555935586`（commit `8d12fdf36ee4`）全步骤成功：配置片段合并、Image + 内置模块 + `sm8150-xiaomi-cepheus.dtb` 构建、`kernel.release`/banner = `6.18.39-Euokora-8d12fdf36ee4`、dtbs_check 通过、`cepheus_dummy.ko` 编译并通过 KMI 检查、KMI 列表未改、artifact 上传（63.3 MB）。
- 产物：`kernel-6.18.39-Euokora-8d12fdf36ee4`（Image、System.map、config、modules tar、dtb、`cepheus_dummy.ko`、vendor ramdisk 模块片段 `vendor-ramdisk-modules-*.cpio.gz`、build log）。

## 待用户执行 / 反馈

1. 第一次真机启动前的 **vendor_boot 打包**（人工把关项）：把 cepheus GKI `Image` + dtb 与 vendor ramdisk 模块片段打包为可启动镜像（用户决定具体刷机方式/基础镜像；stock vendor_boot 重打包或自建）。
2. 刷入后串口/日志验收项（阶段 2 验收）：
   - 串口出现 GKI banner（`6.18.39-Euokora-8d12fdf36ee4`）+ DTB model（`Xiaomi Mi 9`）
   - `first_stage_init` 日志
   - `/proc/device-tree/model` 可读
   - `cepheus_dummy` 模块加载成功（`dmesg` 出现 `cepheus_dummy: module loaded`）且无 KMI 符号报错
   - UFS/console 等基础外设按预期探测
3. 若真机启动失败：保留完整日志并反馈；按规则 7 失败即停，先分析第一处错误。

## 影响

- 阶段 3 的符号分析与文档工作不依赖真机；触控驱动源码/DTS 修改需先得到用户对 `docs/modules/touch.md` §3 DT 节点草案的确认。
