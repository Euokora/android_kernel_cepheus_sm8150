# 阻塞/待验证：DRM 显示与屏幕内核日志（DRM_CLIENT_LOG）

- 日期：2026-12-20
- 状态：已实现，待 CI 与真机验证
- 关联文档：`docs/modules/display.md`、`docs/changelog/2026-12-20-phase3-display-bootlog.md`

## 待验证项

1. **CI（推送后）**
   - 配置断言：`REGULATOR_QCOM_REFGEN SM_DISPCC_8250 DRM_MSM DRM_MSM_KMS DRM_MSM_DPU DRM_MSM_DSI DRM_MSM_DSI_7NM_PHY DRM_PANEL_SAMSUNG_EA8076_F1MP DRM_CLIENT_SELECTION DRM_CLIENT_LIB DRM_CLIENT_LOG` 全 `=y`，`CONFIG_DRM_CLIENT_DEFAULT="log"`。
   - `dtbs_check`：新 binding `samsung,ea8076-f1mp.yaml`、`refgen` 节点、PM8150 LDO13/LDO14 supply、`vreg_disp_vci`、`mdss_dsi0`/`mdss_dsi0_phy`/`panel@0`。
   - 编译：`panel-samsung-ea8076-f1mp.o`、`drm_log.o`、`drm_client_setup.o`、`dispcc-sm8250.o`、`phy-qcom-qmp-*`（已有）与 DTB。
2. **真机（首次启动镜像）**
   - 屏幕出现 `Linux version 6.18.39-Euokora-...` 或内核日志（先接 COM3 串口同步抓完整日志）。
   - 串口日志应出现 `msm`/`dispcc-sm8250`/`qcom-dpu`/`dsi`/`panel-samsung-ea8076-f1mp` 相关 probe 日志；无 `-EPROBE_DEFER`/`-ENODEV`/regulator 缺失报错。
   - 背光/画面可见（若 panel prepare 成功但黑屏，检查 `backlight_enable` 的 DCS 0x51 写入和 `DRM_CLIENT_LOG` 是否注册 console）。
   - 新增 display regulator/clock 后，UFS（reset-gpios TLMM175）/触控/USB 串口仍正常。

## 已知风险

- `drm_log` 首次写入会回放整个 log buffer 并逐行绘制，可能拖慢启动；若 `DRM_CLIENT_LOG` 在 modeset 过程中递归打印导致卡死，降级方案为临时关闭 `DRM_CLIENT_LOG` 仅保留串口，或改 fbcon 方案。
- `msm` 显示 probe 依赖 `apps_smmu`（MDSS iommu 0x800）、ICC `mmss_noc`/`mc_virt`、RPMhpd `SM8150_MMCX`、`refgen`、dispcc；任一 defer 则无画面但串口仍可用。
- `sm8150.dtsi` 无 GPU 节点，GPU 路径未测试。
