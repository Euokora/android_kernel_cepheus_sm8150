# 屏幕打印内核启动日志（DRM 内置 log client）

- 状态：**阶段 3 补充，已实现本地提交（CI / 真机验证待做）**
- 目标：在没有 `adb`、没有 fbcon/VT 的情况下，直接在 Mi 9 屏幕（Samsung EA8076 F1MP，1080x2340）上显示内核启动与实时 `printk` 日志。

## 1. 方案选择

使用 Linux 6.18 新增的 in-kernel DRM client `DRM_CLIENT_LOG`（`drivers/gpu/drm/clients/drm_log.c`）：

- `CONFIG_DRM_CLIENT_LOG=y` + `CONFIG_DRM_CLIENT_DEFAULT="log"`（choice `DRM_CLIENT_DEFAULT_LOG=y`）。
- 不需要 `CONFIG_VT`、`CONFIG_FRAMEBUFFER_CONSOLE`，也不依赖 `DRM_FBDEV_EMULATION`（`gki_defconfig` 保持 `# CONFIG_VT is not set`）。
- `drm_client_setup()` 由 `msm_kms.c:msm_drm_kms_post_init()` 调用；`DRM_CLIENT_LOG` 注册一个名为 `drm_log` 的 nbcon console（`CON_PRINTBUFFER | CON_NBCON`），在首次写入时建立 DRM scanout buffer 并把内核 log buffer 全量回放、后续实时绘制，直到用户态接管。
- 字体使用已有 `CONFIG_FONT_SUPPORT=y` / `CONFIG_FONT_8x16=y`（`DRM_CLIENT_LOG` 还会 `select FONT_SUPPORT`、`DRM_DRAW`）。

备选方案（未采用）：`DRM_FBDEV_EMULATION` + `VT` + `FRAMEBUFFER_CONSOLE` 需要额外开启一大套 VT/fbcon，日志需求用 `DRM_CLIENT_LOG` 即可满足。

## 2. 新增配置（`device/xiaomi/cepheus/cepheus.config`）

```text
CONFIG_REGULATOR_QCOM_REFGEN=y
CONFIG_DRM_MSM=y
CONFIG_DRM_MSM_DPU=y
CONFIG_DRM_MSM_DSI=y
CONFIG_DRM_MSM_DSI_7NM_PHY=y
# CONFIG_DRM_MSM_MDP4 is not set
# CONFIG_DRM_MSM_MDP5 is not set
# CONFIG_DRM_MSM_DP is not set
CONFIG_DRM_PANEL_SAMSUNG_EA8076_F1MP=y
CONFIG_DRM_CLIENT_LOG=y
CONFIG_DRM_CLIENT_DEFAULT_LOG=y
CONFIG_SM_DISPCC_8250=y
```

workflow 合并后断言：`REGULATOR_QCOM_REFGEN SM_DISPCC_8250 DRM_MSM DRM_MSM_KMS DRM_MSM_DPU DRM_MSM_DSI DRM_MSM_DSI_7NM_PHY DRM_PANEL_SAMSUNG_EA8076_F1MP DRM_CLIENT_SELECTION DRM_CLIENT_LIB DRM_CLIENT_LOG` 全为 `=y`，且 `CONFIG_DRM_CLIENT_DEFAULT="log"`。

## 3. 驱动源码（直接入库，不依赖 CI 拉取）

- `ack-6.18/drivers/gpu/drm/panel/panel-samsung-ea8076-f1mp.c`：来自 `qaz6750/linux-downstream`（`linux-xiaomi-6.18.y`），GPL-2.0-only；4 lane、RGB888、CMD mode，`prepare` 中按 `vddio/vcie/vci` → reset 脉冲（TLMM GPIO6）→ DSI 初始化序列点亮，并通过 `drm_panel.backlight`（`devm_backlight_device_register`，默认 brightness 1024/2047）在 `drm_panel_enable()` → `backlight_enable()` 时把亮度写入面板。
- `drivers/gpu/drm/panel/Kconfig` / `Makefile`：新增 `CONFIG_DRM_PANEL_SAMSUNG_EA8076_F1MP`。
- `Documentation/devicetree/bindings/display/panel/samsung,ea8076-f1mp.yaml`：自写 binding（`compatible = "samsung,ea8076-f1mp"`，`vddio/vcie/vci-supply`、`reset-gpios`、`pinctrl-names/0/1`、`port`），供 `dtbs_check`。
- 其他使用的均为 ACK 6.18 已有上游代码：`qcom,sm8150-dpu`（`dpu_5_0_sm8150.h`）、`qcom,sm8150-dsi-ctrl`、`qcom,dsi-phy-7nm-8150`、`qcom,sm8150-dispcc`（`dispcc-sm8250.c`）。

## 4. DT 改动

- `sm8150.dtsi`：
  - 新增 `refgen: regulator@88e7000`（`qcom,sm8150-refgen-regulator` + `qcom,sdm845-refgen-regulator`，reg `0x088e7000`/`0x60`）；DSI host 的 `sdm845_dsi_cfg` 调节器列表为 `vdda` + `refgen`，缺 `refgen-supply` 会使 `devm_regulator_bulk_get_const()` 失败。
  - `mdss_dsi0` / `mdss_dsi1` 增加 `refgen-supply = <&refgen>`（上游 6.18 dtsi 漏项，qaz6750 分支已补）。
- `sm8150-xiaomi-cepheus.dts`：
  - 固定稳压器 `vreg_disp_vci`（TLMM GPIO21，active-high，boot-on）。
  - PM8150（`regulators-0`）：`vdd-l13-l16-l17-supply = <&vreg_bob>`；新增 `vreg_l13a_2p7`（LDO13 2.704V，vci）与 `vreg_l14a_1p8`（LDO14 1.8–1.88V，vddio）。
  - TLMM：`sde_dsi_active`/`sde_dsi_suspend`（gpio5/6/7）、`sde_te_active`/`sde_te_suspend`（gpio8 `mdp_vsync`）。
  - `&mdss`、`&mdss_dsi0`（`vdda-supply = <&vreg_l3c_1p2>`）、`&mdss_dsi0_phy`（`vdds-supply = <&vreg_l5a_0p875>`）设为 `okay`。
  - `panel@0`：`compatible = "samsung,ea8076-f1mp"`，`vddio/vcie/vci-supply`、`reset-gpios = <&tlmm 6 GPIO_ACTIVE_LOW>`、`pinctrl-names = "panel_active", "panel_suspend"`；`port/endpoint` 连到 `mdss_dsi0_out`。
  - `&mdss_dsi0_out`：`data-lanes = <0 1 2 3>` + `remote-endpoint = <&panel_in>`。

## 5. 风险与待验证

1. **CI 待验证**：新的 panel 驱动/Kconfig/dtbs_check（新 binding、refgen 节点、regulator 组 supply、panel 节点）尚未经过编译与 `dtbs_check`。
2. **真机待验证**：需确认 `msm` DRM 绑定成功、`drm_log` 注册、DSI link 与面板初始化成功、背光默认亮度生效（若黑屏但日志显示 panel prepare 成功，先查 backlight/DCS 亮度）；以及新增的 display regulator 不应影响 UFS/USB 启动链路。
3. **GPU 不在本次范围**：`sm8150.dtsi` 无 GPU 节点，`add_gpu_components()` 找不到 GPU 组件，DRM 以显示路径独立绑定；未启用 `zap-shader`/GPU 固件。
4. **日志量**：`DRM_CLIENT_LOG` 回放整个内核 log buffer 并实时绘制，早期 `printk` 很多时逐行绘制会拖慢启动；这与串口 `console=ttyGS0` 并存，两者都保留（`console=ttyGS0` 用于 PC 抓完整日志，屏幕用于现场观察）。

## 6. 验收清单

- [ ] CI：配置断言、`dtbs_check`、panel 驱动编译、`Image`/DTB/模块构建通过。
- [ ] 真机：刷入新 boot 后屏幕出现 `Linux version 6.18.39-Euokora-...` 及启动日志（无需 adb）。
- [ ] 真机：日志中可见 `msm_drm`/`dpu`/`dsi`/`panel-samsung-ea8076-f1mp` probe 成功；UFS/触控/USB 串口链路不受影响。
- [ ] 真机：COM3 串口日志与屏幕日志内容一致。
