# cepheus 自有 vendor（Android 17 / ACK 7.3）

小米 9（cepheus，SM8150）在 ACK 7.3（Linux 7.3）内核上的**全新 vendor**，配合
venice（OS4.0.100.5，Android 17 / SDK 37）的 `system` / `system_ext` / 裁剪后
`product` 使用。

不再使用 cepheus 原厂 Android 11 vendor，也不再为它保留任何内核兼容代码
（`/dev/ion` 垫片、`/dev/sg` + 0x5388 遗留 ioctl、旧 HIDL HAL 兼容等均已移除）。

## 原则

1. **HAL 全部自有源码构建**：`hal/` 下的 AIDL HAL 服务由 CI 用 AOSP NDK +
   `aidl` 编译（不依赖完整 AOSP 源码树），直接对接 7.3 内核的 mainline 驱动
   接口（DRM/KMS、dma-buf heaps、input、power_supply、LED、tinyalsa 等）。
2. **只保留无法替代的固件/闭源件**：
   - cepheus 原厂固件分区（tz / km4 / NON-HLOS / dsp / abl / xbl 等）由 Mi9
     刷机包刷入 flash 分区，vendor 只按 fstab 挂载（`/vendor/firmware_mnt`、
     `/vendor/dsp` 等），不复制进 vendor 镜像；
   - GPU 固件（a630 zap / sqe / gmu，linux-firmware）、WiFi/BT（WCN3990）、
     触摸（FTS521）、音频 acdb 等公开/原厂配置数据，在 `firmware/` 记录来源并由
     打包脚本放进 vendor；
   - 相机等后续再评估（venice 的 SM8850 相机闭源件不可用）。
3. **vendor 的配置自治**：init rc、ueventd.rc、fstab、VINTF manifest、SELinux
   vendor 策略、device 属性全部由本目录源文件生成。

## 目录布局

```
vendor/cepheus/
├── README.md
├── etc/                       -> /vendor/etc
│   ├── build.prop             设备属性（ro.product.vendor.* / ro.hardware 等）
│   ├── fstab.qcom             完整 fstab（第二级 init 挂载 /data 等）
│   ├── ueventd.rc             设备节点权限
│   ├── init/hw/init.cepheus.rc  vendor init（服务、权限、属性）
│   ├── vintf/manifest.xml     device manifest（HAL 声明）
│   └── selinux/               vendor 策略源码（后续）
├── ramdisk/                   -> 合入 boot ramdisk
│   └── first_stage_ramdisk/fstab.qcom   第一级挂载（logical 分区）
├── hal/                       自有 AIDL HAL 源码（C++ / NDK）
├── firmware/                  公开固件/配置数据与来源说明（后续）
└── scripts/                   构建与打包脚本（后续）
```

## HAL 矩阵

### 启动必需（M1：无显示 headless -> system_server）

| HAL | 接口 | 说明 |
|---|---|---|
| health | `android.hardware.health.IHealth/default` | `/sys/class/power_supply/*`（PM8150 + smb5），先可返回固定值 |
| power | `android.hardware.power.IPower/default` | 基础 wake lock / 提示会话；后续接 PMIC |
| lights | `android.hardware.lights.ILights/default` | `pm8150l_lpg` / `pm8150l_flash` LED 类设备 |
| vibrator | `android.hardware.vibrator.IVibrator/default` | `cepheus_haptics` 模块 |
| usb | `android.hardware.usb.IUsb/default` | dwc3 configfs gadget（adb/MTP） |
| thermal | `android.hardware.thermal.IThermal/default` | 可选；先 stub |

> 首轮 bring-up 关闭文件加密（fstab 不带 fileencryption），TEE 相关
> （keymint / gatekeeper）延后到 M3，避免 vold 卡 keymaster。

### 显示与图形（M2）

| 组件 | 实现 |
|---|---|
| composer3 | 自有 AIDL `android.hardware.graphics.composer3.IComposer/default`，基于 libdrm atomic KMS（msm DPU + EA8076 DSI 面板） |
| allocator / mapper | 自有 AIDL `graphics.allocator` / `graphics.mapper`，基于 `/dev/dma_heap/*` + mmap（线性格式），后续加 UBWC |
| GPU (GLES/Vulkan) | 7.3 `msm/adreno` a6xx + Mesa freedreno（a630）+ a630 固件 |
| 软件兜底 | Mesa llvmpipe / SwiftShader 先让 SurfaceFlinger 跑起来 |

### 后续硬件（M3+）

| 功能 | 计划 |
|---|---|
| TEE / keymint / gatekeeper | 重新实现（上游 7.3 的 `qcomtee`/SCM 接口 或自写 TEE 客户端驱动 + AIDL keymint/gatekeeper）；旧的 4.14 qseecom 移植已移除 |
| 音频 | AIDL audio HAL：tinyalsa/wcd934x + acdb |
| 传感器 | IIO（加速度/陀螺/磁力/光感） |
| WiFi / BT | ath10k WCN3990 / hci_qca |
| 蜂窝 / 通话 | q6v5 remoteproc + qmi/RIL |
| 触控 / 指纹 / 充电 / 无线充 | 已有 `vendor_modules/cepheus_*` 内核模块 + 对应 HAL |
| 相机 / NFC | 后续评估 |

## ROM 组合（新移植）

- `system`（933 MiB）、`system_ext`（783 MiB）：直接用 venice OTA 的 EROFS 镜像。
- `product`：venice 原镜像 4832 MiB，需裁剪到 ≤ ~2700 MiB（去掉 `data-app`
  等预装应用，详情见 memory 2027-01-02 日志）。
- `odm`：不用（venice odm 基本是 SM8850 相机模型/算法）。
- `mi_ext`、`vendor_dlkm`、`system_dlkm`：不用（分别因 nofail/6.18 模块不可用）。
- `vendor`：本目录产出（EROFS）。
- 打包进 cepheus retrofit super（`system` 物理 3.5 GiB + `vendor` 物理 1.5 GiB，
  组 `cepheus_dynamic_partitions`），逻辑分区：system / system_ext / product / vendor。
- boot ramdisk = venice `init_boot` 的通用 ramdisk（init + snapuserd）+
  `first_stage_ramdisk/fstab.qcom` + 7.3 内核模块；不再使用 Lineage 旧 ramdisk。

## 里程碑

- **M0**：清理旧 vendor 兼容代码（已完成：`a01a03279` / `22a7088f1`）。
- **M1**：自有 vendor 最小集（fstab/init/属性 + health/power/lights/vibrator/usb
  stub）+ 新 super + venice ramdisk，内核 7.3 → 过 first-stage、vold、
  zygote、system_server，adb 可用（无显示）。
- **M2**：自有 composer3/allocator/mapper + GPU（Mesa freedreno）+ SurfaceFlinger
  → 开机动画/桌面。
- **M3**：TEE/keymint/gatekeeper、音频、传感器、WiFi/BT、蜂窝、触控、指纹、充电。
