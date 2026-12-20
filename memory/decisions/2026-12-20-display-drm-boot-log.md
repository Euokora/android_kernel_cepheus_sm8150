# 决策：DRM 显示路径 + `DRM_CLIENT_LOG` 屏幕内核启动日志

- 日期：2026-12-20
- 状态：已实施（待 CI / 真机验证）

## 决定

1. **屏幕日志选用 DRM in-kernel log client（`CONFIG_DRM_CLIENT_LOG`）**，而不是 `DRM_FBDEV_EMULATION` + `VT` + `FRAMEBUFFER_CONSOLE`。
   - 依据：ACK 6.18 已提供 `drivers/gpu/drm/clients/drm_log.c`，注册 `drm_log` nbcon console（`CON_PRINTBUFFER | CON_NBCON`），由 `msm_kms.c:msm_drm_kms_post_init()` 的 `drm_client_setup()` 启动，无需 `CONFIG_VT`/fbcon；gki_defconfig 默认 `# CONFIG_VT is not set`，此方案改动最小。
   - 设置 `CONFIG_DRM_CLIENT_DEFAULT_LOG=y`（choice）使 `CONFIG_DRM_CLIENT_DEFAULT="log"`；workflow 额外断言该字符串。
2. **显示驱动路径**：`DRM_MSM=y` + `DPU` + `DSI` + `DSI_7NM_PHY`；关闭 MDP4/MDP5/DP；`SM_DISPCC_8250=y`（同时支持 sm8150-dispcc）；`REGULATOR_QCOM_REFGEN=y`。
3. **面板驱动直接入库**：引入 qaz6750/linux-downstream（`linux-xiaomi-6.18.y`）的 `panel-samsung-ea8076-f1mp.c`（GPL-2.0-only，作者保留），新增 Kconfig/Makefile 与自写 binding；面板供电/复位/pinctrl 采用 qaz cepheus DTS 因子：`vddio=L14A(1.8V)`、`vci=L13A(2.7V)`、`vcie=vreg_disp_vci(GPIO21)`、`reset-gpios=tlmm 6`、`TE=gpio8 mdp_vsync`。
4. **补齐 DSI 的 REFGEN**：在 `sm8150.dtsi` 增加 `refgen: regulator@88e7000`（兼容 `qcom,sm8150-refgen-regulator`、`qcom,sdm845-refgen-regulator`），并在 `mdss_dsi0/dsi1` 加 `refgen-supply = <&refgen>`。
   - 依据：`dsi_cfg.c` 的 `sdm845_dsi_cfg`（DSI v2.4）regulator 列表为 `vdda` + `refgen`，`devm_regulator_bulk_get_const()` 要求两者都存在；上游 6.18 sm8150.dtsi 缺少 refgen 节点，qaz 分支已补。绑定 `qcom,sdm845-refgen-regulator.yaml` 已含 `qcom,sm8150-refgen-regulator` enum。
5. **不启用 GPU 组件**：`sm8150.dtsi` 无 GPU 节点，`add_gpu_components()` 无匹配，DRM 仅绑定显示组件；GPU/固件留待后续阶段，避免缺 `a640_zap.mbn` 阻塞显示。

## 未采纳/暂缓

- VT/fbcon + DRM_FBDEV（需要额外开启 VT/FRAMEBUFFER_CONSOLE 且非日志必需）。
- 修改 `msm` 驱动以强制 `separate_gpu_kms=1`（当前 DT 无 GPU 节点已等价；后续启用 GPU 时再评估 cmdline 参数）。
- qaz dtsi 中 mdss 的 `resets = <&gcc DISP_CC_MDSS_CORE_BCR>`（reset 0 宏属于 dispcc 头文件，且上游/驱动对 reset 为可选；未采用，若真机显示异常再单独核对）。
- 增强面板驱动默认背光/面板参数（先按 qaz 原版验证，`drm_panel_enable→backlight_enable` 会写入默认 1024/2047）。
