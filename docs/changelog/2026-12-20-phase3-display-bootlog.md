# 阶段 3 补充：DRM 显示路径 + 屏幕内核启动日志（DRM_CLIENT_LOG）

- 日期：2026-12-20
- 关联提交：基于 `9ce936ed2`（UFS reset + HWSPINLOCK；CI run 50593757581 success）
- 状态：**已实现（本地静态检查通过；CI 与真机验证待做）**

## 1. 需求

用户要求下一次提交支持“在屏幕上打印内核启动日志”。在无 adb、无 fbcon/VT（`gki_defconfig` `# CONFIG_VT is not set`）的现状下，让 6.18 内核直接点亮 Mi 9 面板并把内核 log 显示到屏幕，便于现场观察启动进度、配合 `console=ttyGS0` 串口日志定位 UFS/root 阶段的后续问题。

## 2. 方案与实现

1. **显示驱动链（全部使用 ACK 6.18 已有上游代码 + 一个面板驱动）**
   - `CONFIG_DRM_MSM=y`（DPU + DSI + 7nm DSI PHY，关闭未用的 MDP4/MDP5/DP），`CONFIG_SM_DISPCC_8250=y`（`qcom,sm8150-dispcc`），`CONFIG_REGULATOR_QCOM_REFGEN=y`。
   - 新增 `panel-samsung-ea8076-f1mp.c`（来自 qaz6750/linux-downstream `linux-xiaomi-6.18.y`，GPL-2.0-only，本地入库），Kconfig 符号 `DRM_PANEL_SAMSUNG_EA8076_F1MP`，自写 binding `samsung,ea8076-f1mp.yaml`。
2. **屏幕日志客户端**：`CONFIG_DRM_CLIENT_LOG=y` + `CONFIG_DRM_CLIENT_DEFAULT_LOG=y` → `CONFIG_DRM_CLIENT_DEFAULT="log"`。`msm_drv.c` 已在 `drm_dev_register()` 后调用 `drm_client_setup()`（`msm_kms.c:msm_drm_kms_post_init`），`DRM_CLIENT_LOG` 注册 `drm_log` nbcon console（`CON_PRINTBUFFER | CON_NBCON`），首次写入时建立 DRM scanout buffer，回放完整 log buffer 并实时绘制。
3. **DT**
   - `sm8150.dtsi`：补 `refgen` 节点（`qcom,sm8150-refgen-regulator` + `qcom,sdm845-refgen-regulator`，`0x088e7000/0x60`），`mdss_dsi0`/`mdss_dsi1` 增加 `refgen-supply`（DSI host `sdm845_dsi_cfg` 的 regulator 列表为 `vdda` + `refgen`，缺失会 probe 失败）。
   - `sm8150-xiaomi-cepheus.dts`：`vreg_disp_vci`（TLMM21 固定稳压器）；PM8150 `vdd-l13-l16-l17-supply = <&vreg_bob>`、`vreg_l13a_2p7`（vci）、`vreg_l14a_1p8`（vddio）；TLMM `sde_dsi_active/suspend`（gpio5/6/7）与 `sde_te_active/suspend`（gpio8 `mdp_vsync`）；`&mdss`、`&mdss_dsi0`（`vdda-supply`）、`&mdss_dsi0_phy`（`vdds-supply = <&vreg_l5a_0p875>`）设为 `okay`；`panel@0` 连接 `mdss_dsi0_out`。
4. **面板供电与点亮**：`vddio = L14A 1.8V`，`vci = L13A 2.7V`，`vcie = vreg_disp_vci`；driver `prepare()` 中 bulk enable → reset（TLMM6，ACTIVE_LOW）→ EA8076 DCS 初始化；`drm_panel_enable()` 调 `backlight_enable()` 写默认 brightness 1024/2047。

## 3. 注意事项

- `DRM_MSM` Kconfig 依赖 `QCOM_LLCC || =n`、`QCOM_AOSS_QMP || =n`、`QCOM_OCMEM || =n`，当前构建配置满足（未启用这些符号）。
- `sm8150.dtsi` 无 GPU 节点（`add_gpu_components` 找不到 GPU 组件），DRM 以显示组件独立绑定，不涉及 GPU/zap 固件；后续 GPU 模块阶段再补。
- `panel` binding 使用 `unevaluatedProperties: false` 并显式声明 `pinctrl-names/0/1`，避免 dtbs_check 因 pinctrl 属性报错。
- 屏幕日志与 `console=ttyGS0` 并存：PC 串口仍可抓到完整日志，屏幕上同时显示。
- 风险：`drm_log` 逐行绘制 + 回放全量 log buffer 可能拖慢启动；若真机黑屏需先看串口日志中 `mdss`/`dsi`/`panel` probe 与 backlight 状态。

## 4. 修改文件

- `ack-6.18/drivers/gpu/drm/panel/panel-samsung-ea8076-f1mp.c`（新增）
- `ack-6.18/drivers/gpu/drm/panel/Kconfig`、`Makefile`
- `ack-6.18/Documentation/devicetree/bindings/display/panel/samsung,ea8076-f1mp.yaml`（新增）
- `ack-6.18/arch/arm64/boot/dts/qcom/sm8150.dtsi`
- `ack-6.18/arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`
- `device/xiaomi/cepheus/cepheus.config`
- `.github/workflows/build-gki.yml`（断言）
- `docs/modules/display.md`（新增）、`docs/dt-bindings.md` §6
- `memory/decisions/2026-12-20-display-drm-boot-log.md`、`memory/blockers/display-bootlog-validation.md`

## 5. 验证状态

- 本地：Python 检查 DTS 括号平衡；面板驱动使用的全部 MIPI/DRM API 在 6.18 头文件存在；`verify_kernel_tree.sh`（规则 19/20 不本地编译）。
- CI：待推送后验证配置断言（含 `CONFIG_DRM_CLIENT_DEFAULT="log"`）、`dtbs_check`（新 binding/refgen/panel）、编译 `panel-samsung-ea8076-f1mp.o` 与 `drm_log.o`、DTB/Image/模块构建。
- 真机：待刷入后确认屏幕出现内核日志、面板与背光点亮、UFS/触控/串口链路正常。
