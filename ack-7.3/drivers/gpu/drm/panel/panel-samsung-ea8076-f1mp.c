/*
 * SPDX-License-Identifier: GPL-2.0-only
 * Samsung EA8076 FHD F1MP DSI driver (Xiaomi Mi 9 / cepheus panel).
 * Copyright (c) 2023 Degdag Mohamed <degdagmohamed@gmail.com>
 * Copyright (c) 2025 XiaoYeZi <qaz6750@outlook.com>
 */

#include <linux/backlight.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/minmax.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/slab.h>
#include <linux/regulator/consumer.h>
#include <linux/workqueue.h>

#include <video/mipi_display.h>

#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>
#include <drm/drm_probe_helper.h>

struct samsung_ea8076_f1mp {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
	struct regulator_bulk_data supplies[3];
	struct gpio_desc *reset_gpio;
	struct delayed_work display_on_work;
	bool display_on_pending;
	bool prepared;
};

static inline
struct samsung_ea8076_f1mp *to_samsung_ea8076_f1mp(struct drm_panel *panel)
{
	return container_of(panel, struct samsung_ea8076_f1mp, panel);
}

static void samsung_ea8076_f1mp_reset(struct samsung_ea8076_f1mp *ctx)
{
	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	usleep_range(1000, 2000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	usleep_range(10000, 11000);
}

#define EA8076_WIDTH	1080
#define EA8076_HEIGHT	2340
#define EA8076_BPP	3	/* RGB888 */

/*
 * Fill the panel GRAM with black before Display On.  In command mode the DPU
 * only starts pushing frames after the panel emits TE pulses, which begin
 * once Display On (0x29) is sent, so the first frames cannot reach GRAM
 * before the panel becomes visible.  Clearing GRAM here guarantees the
 * first visible content is black instead of uninitialised GRAM noise.
 */
static void samsung_ea8076_f1mp_clear_gram(struct samsung_ea8076_f1mp *ctx)
{
	struct mipi_dsi_device *dsi = ctx->dsi;
	const size_t total = (size_t)EA8076_WIDTH * EA8076_HEIGHT * EA8076_BPP;
	/* 3840 bytes = 1280 pixels, fits the MSM 4 KB DSI tx buffer along
	 * with the DCS command byte and packet header. */
	const size_t chunk = 3840;
	size_t done = 0;
	u8 *zeros;
	int ret;

	zeros = kzalloc(chunk, GFP_KERNEL);
	if (!zeros)
		return;

	ret = mipi_dsi_dcs_set_column_address(dsi, 0, EA8076_WIDTH - 1);
	if (ret >= 0)
		ret = mipi_dsi_dcs_set_page_address(dsi, 0, EA8076_HEIGHT - 1);
	if (ret < 0) {
		dev_warn(&dsi->dev, "GRAM clear: address window failed: %d\n", ret);
		kfree(zeros);
		return;
	}

	/* Bulk pixel data must go in high-speed mode */
	dsi->mode_flags &= ~MIPI_DSI_MODE_LPM;
	while (done < total) {
		size_t n = min(chunk, total - done);
		ssize_t w = mipi_dsi_dcs_write(dsi,
					       done ? MIPI_DCS_WRITE_MEMORY_CONTINUE :
						      MIPI_DCS_WRITE_MEMORY_START,
					       zeros, n);
		if (w < 0) {
			ret = (int)w;
			break;
		}
		done += n;
	}
	dsi->mode_flags |= MIPI_DSI_MODE_LPM;

	if (done < total)
		dev_warn(&dsi->dev, "GRAM clear stopped at %zu/%zu: %d\n",
			 done, total, ret);

	kfree(zeros);
}

static int samsung_ea8076_f1mp_on(struct samsung_ea8076_f1mp *ctx)
{
	struct mipi_dsi_device *dsi = ctx->dsi;
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = dsi };

	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xf0, 0x5a, 0x5a);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xfC, 0x5a, 0x5a);

	/* Delay 2ms for VCI1 power */
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xb0, 0x0c);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x10);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xb0, 0x2f);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xd1, 0x01);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xf0, 0xa5, 0xa5);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xfC, 0xa5, 0xa5);

	/* Sleep Out */
	mipi_dsi_dcs_exit_sleep_mode_multi(&dsi_ctx);
	usleep_range(10000, 11000);

	/* TE OUT (Vsync On) */
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xf0, 0x5a, 0x5a);

	mipi_dsi_dcs_set_tear_on_multi(&dsi_ctx, MIPI_DSI_DCS_TEAR_MODE_VBLANK);

	/* DBV Smooth Transition */
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xb7, 0x01, 0x4b);

	/* ELVSS Dim Setting */
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xb0, 0x06);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xb7, 0x10);

	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xf0, 0xa5, 0xa5);

	/* Page Address Set */
	mipi_dsi_dcs_set_page_address_multi(&dsi_ctx, 0x0000, 0x0923);

	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xf0, 0x5a, 0x5a);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xfc, 0x5a, 0x5a);

	/* Set DDIC internal HFP */
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xb0, 0x23);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xd1, 0x33);

	/* FFC Setting: MIPI Speed 82.6Mhz */
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xe9, 0x11, 0x55,
					       0xa6, 0x75, 0xa3,
					       0xb9, 0xa1, 0x4a,
					       0x00, 0x1a, 0xb8);
	
	/* Err_FG Setting */
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xd9,
				     0x14, 0x00, 0x00, 0x8f, 0x6e, 0x00, 0x00,
				     0x8f, 0x2e, 0x6e, 0x34);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc0,
				     0x31, 0x01, 0x03, 0x00, 0x06, 0x00, 0x00,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00, 0x00, 0x00, 0x50, 0x00, 0x00, 0x40,
				     0x3d, 0x00, 0x5e, 0x00, 0x00, 0x00, 0x20,
				     0x07, 0x20, 0x30, 0x58, 0x00, 0x00, 0x00,
				     0x00, 0x00, 0x00, 0xe0, 0x0b, 0x75, 0xd8,
				     0x00, 0x00, 0x00, 0x00, 0xfc, 0x00, 0x00,
				     0x00, 0xf6, 0x97, 0x0f, 0x6d, 0xe6, 0xcd,
				     0x05, 0x21, 0x8b, 0xec, 0xed, 0xed, 0xed,
				     0x0d, 0x3f, 0x60, 0x00, 0x67, 0xfd, 0x6d,
				     0x51, 0xbc, 0xdd, 0xdd, 0x00, 0x00, 0x07,
				     0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00, 0x70, 0x2f, 0x00, 0x00, 0x03, 0x2e,
				     0x3c, 0x20, 0xe0, 0x00, 0x00, 0x00, 0x00,
				     0x00, 0x06, 0x8c);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc0, 0x31);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xe1,
				     0x00, 0x00, 0x02, 0x02, 0x42, 0x02);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xe2,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xb0, 0x0c);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xe1, 0x19);

	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xf0, 0xa5, 0xa5);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xfc, 0xa5, 0xa5);

	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, MIPI_DCS_WRITE_CONTROL_DISPLAY, 0x20);

	/* Brightness Control: apply the backlight's configured brightness.
	 * backlight_device_register() does not call update_status(), and the
	 * legacy 8-bit _multi helper wrote zero, leaving the panel black until
	 * userspace touched /sys/class/backlight. */
	if (!dsi_ctx.accum_err) {
		u16 brightness = 1024;
		int ret;

		if (ctx->panel.backlight)
			brightness = ctx->panel.backlight->props.brightness;
		ret = mipi_dsi_dcs_set_display_brightness_large(dsi, brightness);
		if (ret < 0)
			dsi_ctx.accum_err = ret;
	}

	/*
	 * Leave the panel blanked for now; display-on is deferred to .enable
	 * so the panel only becomes visible once the first frame is ready.
	 * The vendor sequence waits 67 ms after power save off before
	 * Display On; use that window to fill the panel GRAM with black so
	 * the panel never shows uninitialised GRAM (the grey/stripe flash)
	 * while the DPU waits for TE to transfer the first frame.
	 */
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, MIPI_DCS_WRITE_POWER_SAVE, 0x00);
	if (!dsi_ctx.accum_err) {
		msleep(70);
		samsung_ea8076_f1mp_clear_gram(ctx);
	}

	return dsi_ctx.accum_err;
}

#define CEP7_DISPLAY_ON_DELAY_MS	150

static void samsung_ea8076_f1mp_display_on_work(struct work_struct *work)
{
	struct samsung_ea8076_f1mp *ctx =
		container_of(to_delayed_work(work), struct samsung_ea8076_f1mp,
			     display_on_work);

	if (!ctx->display_on_pending)
		return;
	ctx->display_on_pending = false;
	mipi_dsi_dcs_set_display_on(ctx->dsi);
}

static int samsung_ea8076_f1mp_enable(struct drm_panel *panel)
{
	struct samsung_ea8076_f1mp *ctx = to_samsung_ea8076_f1mp(panel);

	ctx->display_on_pending = true;
	schedule_delayed_work(&ctx->display_on_work,
			      msecs_to_jiffies(CEP7_DISPLAY_ON_DELAY_MS));

	return 0;
}

static void samsung_ea8076_f1mp_cancel_display_on(struct samsung_ea8076_f1mp *ctx)
{
	ctx->display_on_pending = false;
	cancel_delayed_work_sync(&ctx->display_on_work);
}

static int samsung_ea8076_f1mp_disable(struct drm_panel *panel)
{
	struct samsung_ea8076_f1mp *ctx = to_samsung_ea8076_f1mp(panel);
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = ctx->dsi };

	samsung_ea8076_f1mp_cancel_display_on(ctx);
	mipi_dsi_dcs_set_display_off_multi(&dsi_ctx);

	return dsi_ctx.accum_err;
}

static int samsung_ea8076_f1mp_off(struct samsung_ea8076_f1mp *ctx)
{
	struct mipi_dsi_device *dsi = ctx->dsi;
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = dsi };

	samsung_ea8076_f1mp_cancel_display_on(ctx);

	mipi_dsi_dcs_set_display_off_multi(&dsi_ctx);

	mipi_dsi_dcs_enter_sleep_mode_multi(&dsi_ctx);

	mipi_dsi_msleep(&dsi_ctx, 120);

	return dsi_ctx.accum_err;
}

static int samsung_ea8076_f1mp_prepare(struct drm_panel *panel)
{
	struct samsung_ea8076_f1mp *ctx = to_samsung_ea8076_f1mp(panel);
	struct device *dev = &ctx->dsi->dev;
	int ret;

	if (ctx->prepared)
		return 0;

	ret = regulator_bulk_enable(ARRAY_SIZE(ctx->supplies), ctx->supplies);
	if (ret < 0) {
		dev_err(dev, "Failed to enable regulators: %d\n", ret);
		return ret;
	}

	samsung_ea8076_f1mp_reset(ctx);

	ret = samsung_ea8076_f1mp_on(ctx);
	if (ret < 0) {
		dev_err(dev, "Failed to initialize panel: %d\n", ret);
		gpiod_set_value_cansleep(ctx->reset_gpio, 1);
		regulator_bulk_disable(ARRAY_SIZE(ctx->supplies), ctx->supplies);
		return ret;
	}

	ctx->prepared = true;
	return 0;
}

static int samsung_ea8076_f1mp_unprepare(struct drm_panel *panel)
{
	struct samsung_ea8076_f1mp *ctx = to_samsung_ea8076_f1mp(panel);
	struct device *dev = &ctx->dsi->dev;
	int ret;

	if (!ctx->prepared)
		return 0;

	ret = samsung_ea8076_f1mp_off(ctx);
	if (ret < 0)
		dev_err(dev, "Failed to un-initialize panel: %d\n", ret);

	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	regulator_bulk_disable(ARRAY_SIZE(ctx->supplies), ctx->supplies);

	ctx->prepared = false;
	return 0;
}

static const struct drm_display_mode samsung_ea8076_f1mp_mode = {
	.clock = (1080 + 64 + 20 + 64) * (2340 + 64 + 20 + 64) * 60 / 1000,
	.hdisplay = 1080,
	.hsync_start = 1080 + 64,
	.hsync_end = 1080 + 64 + 20,
	.htotal = 1080 + 64 + 20 + 64,
	.vdisplay = 2340,
	.vsync_start = 2340 + 64,
	.vsync_end = 2340 + 64 + 20,
	.vtotal = 2340 + 64 + 20 + 64,
	.width_mm = 68,
	.height_mm = 147,
	.type = DRM_MODE_TYPE_DRIVER,
};

static int samsung_ea8076_f1mp_get_modes(struct drm_panel *panel,
				      struct drm_connector *connector)
{
	return drm_connector_helper_get_modes_fixed(connector, &samsung_ea8076_f1mp_mode);
}

static const struct drm_panel_funcs samsung_ea8076_f1mp_panel_funcs = {
	.prepare = samsung_ea8076_f1mp_prepare,
	.enable = samsung_ea8076_f1mp_enable,
	.disable = samsung_ea8076_f1mp_disable,
	.unprepare = samsung_ea8076_f1mp_unprepare,
	.get_modes = samsung_ea8076_f1mp_get_modes,
};

static int samsung_ea8076_f1mp_bl_update_status(struct backlight_device *bl)
{
	struct mipi_dsi_device *dsi = bl_get_data(bl);
	u16 brightness = backlight_get_brightness(bl);
	int ret;

	dsi->mode_flags &= ~MIPI_DSI_MODE_LPM;

	ret = mipi_dsi_dcs_set_display_brightness_large(dsi, brightness);
	if (ret < 0)
		return ret;

	dsi->mode_flags |= MIPI_DSI_MODE_LPM;

	return 0;
}

static int samsung_ea8076_f1mp_bl_get_brightness(struct backlight_device *bl)
{
	struct mipi_dsi_device *dsi = bl_get_data(bl);
	u16 brightness;
	int ret;

	dsi->mode_flags &= ~MIPI_DSI_MODE_LPM;

	ret = mipi_dsi_dcs_get_display_brightness_large(dsi, &brightness);
	if (ret < 0)
		return ret;

	dsi->mode_flags |= MIPI_DSI_MODE_LPM;

	return brightness;
}

static const struct backlight_ops samsung_ea8076_f1mp_bl_ops = {
	.update_status = samsung_ea8076_f1mp_bl_update_status,
	.get_brightness = samsung_ea8076_f1mp_bl_get_brightness,
};

static struct backlight_device *
samsung_ea8076_f1mp_create_backlight(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	const struct backlight_properties props = {
		.type = BACKLIGHT_RAW,
		.brightness = 1024,
		.max_brightness = 2047,
	};

	return devm_backlight_device_register(dev, dev_name(dev), dev, dsi,
					      &samsung_ea8076_f1mp_bl_ops, &props);
}

static int samsung_ea8076_f1mp_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct samsung_ea8076_f1mp *ctx;
	int ret;

	ctx = devm_drm_panel_alloc(dev, struct samsung_ea8076_f1mp, panel,
				   &samsung_ea8076_f1mp_panel_funcs,
				   DRM_MODE_CONNECTOR_DSI);
	if (IS_ERR(ctx))
		return PTR_ERR(ctx);

	ctx->supplies[0].supply = "vddio";
	ctx->supplies[1].supply = "vcie";
	ctx->supplies[2].supply = "vci";
	ret = devm_regulator_bulk_get(dev, ARRAY_SIZE(ctx->supplies),
				      ctx->supplies);
	if (ret < 0)
		return dev_err_probe(dev, ret, "Failed to get regulators\n");

	ctx->reset_gpio = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->reset_gpio),
				     "Failed to get reset-gpios\n");

	ctx->dsi = dsi;
	mipi_dsi_set_drvdata(dsi, ctx);
	INIT_DELAYED_WORK(&ctx->display_on_work,
			  samsung_ea8076_f1mp_display_on_work);

	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->mode_flags = MIPI_DSI_MODE_VIDEO_BURST |
			  MIPI_DSI_CLOCK_NON_CONTINUOUS | MIPI_DSI_MODE_LPM;

	ctx->panel.prepare_prev_first = true;

	ctx->panel.backlight = samsung_ea8076_f1mp_create_backlight(dsi);
	if (IS_ERR(ctx->panel.backlight))
		return dev_err_probe(dev, PTR_ERR(ctx->panel.backlight),
				     "Failed to create backlight\n");

	drm_panel_add(&ctx->panel);

	ret = devm_mipi_dsi_attach(dev, dsi);
	if (ret < 0) {
		drm_panel_remove(&ctx->panel);
		return dev_err_probe(dev, ret, "Failed to attach to DSI host\n");
	}

	return 0;
}

static void samsung_ea8076_f1mp_remove(struct mipi_dsi_device *dsi)
{
	struct samsung_ea8076_f1mp *ctx = mipi_dsi_get_drvdata(dsi);

	samsung_ea8076_f1mp_cancel_display_on(ctx);
	drm_panel_remove(&ctx->panel);
}

static const struct of_device_id samsung_ea8076_f1mp_of_match[] = {
	{ .compatible = "samsung,ea8076-f1mp" },
	{ }
};
MODULE_DEVICE_TABLE(of, samsung_ea8076_f1mp_of_match);

static struct mipi_dsi_driver samsung_ea8076_f1mp_driver = {
	.probe = samsung_ea8076_f1mp_probe,
	.remove = samsung_ea8076_f1mp_remove,
	.driver = {
		.name = "panel-samsung-ea8076-f1mp",
		.of_match_table = samsung_ea8076_f1mp_of_match,
	},
};
module_mipi_dsi_driver(samsung_ea8076_f1mp_driver);

MODULE_AUTHOR("degdag-mohamed <degdagmohamed@gmail.com>");
MODULE_AUTHOR("XiaoYeZi <qaz6750@outlook.com>");
MODULE_DESCRIPTION("DRM driver for Samsung ea8076 f1mp fhd cmd dsi panel");
MODULE_LICENSE("GPL");
