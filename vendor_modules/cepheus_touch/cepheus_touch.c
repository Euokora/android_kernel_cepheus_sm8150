// SPDX-License-Identifier: GPL-2.0-only
/*
 * STMicroelectronics FTS521 (FingerTipS) touchscreen driver for
 * Xiaomi Mi 9 (cepheus), written for the ACK 6.18 GKI vendor module model.
 *
 * Hardware and protocol facts (register/command opcodes, 8-byte FIFO event
 * layout, reset timing, gesture mask layout) are recorded in
 * docs/modules/touch.md and memory/discoveries/fts521-protocol.md.  This
 * implementation is a clean-room rewrite against the 6.18 I2C/input/PM
 * frameworks; it does not include any downstream board code or vendor
 * headers, and only uses symbols from the GKI KMI (docs/kmi-used-symbols.md).
 *
 * Power management follows the downstream 4.14 behaviour: the controller
 * keeps its supplies powered during system suspend so that a double tap can
 * wake the device.  On suspend the controller is switched to low power
 * gesture scan (with the double tap bit in the gesture mask) and the IRQ is
 * armed as a wakeup source; on resume pending events are drained first so the
 * wake gesture is reported as KEY_WAKEUP before the controller is reset and
 * returned to active scan.
 */

#include <linux/bits.h>
#include <linux/completion.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/err.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/input/mt.h>
#include <linux/interrupt.h>
#include <linux/ktime.h>
#include <linux/minmax.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/pm_wakeup.h>
#include <linux/property.h>
#include <linux/ratelimit.h>
#include <linux/regulator/consumer.h>
#include <linux/slab.h>
#include <linux/string.h>

#define TS_DRV_NAME		"cepheus_touch"

/* Controller limits (docs/modules/touch.md section 2). */
#define TS_MAX_CONTACTS		10
#define TS_MAX_AREA		2048
#define TS_TOUCH_MINOR_ON	1
#define TS_MAX_DISTANCE		127
#define TS_FIFO_DEPTH		32
#define TS_EVENT_SIZE		8
#define TS_FIFO_REMAINING_MASK	0x1f
#define TS_MAX_XFER		1024

/* FTS host command opcodes (I2C interface). */
#define FTS_CMD_SCAN_MODE	0xa0
#define FTS_CMD_FEATURE		0xa2
#define FTS_CMD_SYSTEM		0xa4
#define FTS_CMD_FRAMEBUFFER_R	0xa6
#define FTS_CMD_FIFO_READ	0x86

/* System commands and host data ids. */
#define FTS_SYS_CMD_LOAD_DATA	0x06
#define FTS_LOAD_SYS_INFO	0x01
#define TS_SYSINFO_SIZE		208
#define TS_HEADER_SIGNATURE	0xa5
#define TS_DATA_HEADER_SIZE	4

/* Scan modes and feature selector. */
#define FTS_SCAN_MODE_ACTIVE	0x00
#define FTS_SCAN_MODE_LOW_POWER	0x01
#define FTS_ACTIVE_SCAN_ALL	0x01
#define FTS_ACTIVE_SCAN_OFF	0x00
#define FTS_FEAT_GESTURE	0x03
#define TS_GESTURE_MASK_SIZE	4
#define TS_GESTURE_DOUBLE_TAP	0x05

/* FIFO event types and touch types. */
#define TS_EVT_NOEVENT		0x00
#define TS_EVT_CONTROLLER_READY	0x03
#define TS_EVT_ENTER_POINT	0x13
#define TS_EVT_MOTION_POINT	0x23
#define TS_EVT_LEAVE_POINT	0x33
#define TS_EVT_STATUS_UPDATE	0x43
#define TS_EVT_USER_REPORT	0x53
#define TS_EVT_ERROR		0xf3

#define TS_USER_GESTURE		0x02

#define TS_TOUCH_FINGER		0x01
#define TS_TOUCH_GLOVE		0x02
#define TS_TOUCH_STYLUS		0x03
#define TS_TOUCH_PALM		0x04

/* Timing and retry limits. */
#define TS_I2C_RETRIES		3
#define TS_I2C_RETRY_DELAY_US	2000
#define TS_RESET_RETRIES	3
#define TS_RESET_PULSE_US	10000
#define TS_READY_TIMEOUT_MS	100
#define TS_DATA_TIMEOUT_MS	200
#define TS_RESUME_TIMEOUT_MS	500

struct cepheus_touch {
	struct i2c_client *client;
	struct input_dev *input;
	struct regulator *vdd;
	struct regulator *avdd;
	struct gpio_desc *reset_gpio;

	/*
	 * Serializes all controller accesses (I2C transfers and mode
	 * transitions) between the threaded IRQ handler, system PM callbacks
	 * and remove().
	 */
	struct mutex lock;

	/*
	 * Completed by the system resume callback.  The threaded IRQ handler
	 * waits on it (bounded) when an interrupt arrives while the system is
	 * suspended, so the FIFO is only read once the I2C bus is available
	 * again.
	 */
	struct completion resume_done;

	u16 active_mask;
	u32 max_x;
	u32 max_y;
	u32 max_contacts;
	u32 fw_version;
	u32 config_version;
	bool wakeup_enabled;
	bool wake_irq_enabled;
	bool system_suspended;
	bool reported;
};

static int ts_i2c_write(struct cepheus_touch *ts, const u8 *buf, u16 len)
{
	struct i2c_msg msg = {
		.addr = ts->client->addr,
		.flags = 0,
		.len = len,
		.buf = (u8 *)buf,
	};
	int ret = -EIO;
	int attempt;

	for (attempt = 0; attempt < TS_I2C_RETRIES; attempt++) {
		ret = i2c_transfer(ts->client->adapter, &msg, 1);
		if (ret == 1)
			return 0;
		if (ret >= 0)
			ret = -EIO;
		usleep_range(TS_I2C_RETRY_DELAY_US, TS_I2C_RETRY_DELAY_US + 500);
	}

	return ret;
}

static int ts_i2c_write_read(struct cepheus_touch *ts, const u8 *cmd,
			     u16 cmd_len, u8 *out, u16 out_len)
{
	struct i2c_msg msgs[2] = {
		{
			.addr = ts->client->addr,
			.flags = 0,
			.len = cmd_len,
			.buf = (u8 *)cmd,
		},
		{
			.addr = ts->client->addr,
			.flags = I2C_M_RD,
			.len = out_len,
			.buf = out,
		},
	};
	int ret = -EIO;
	int attempt;

	for (attempt = 0; attempt < TS_I2C_RETRIES; attempt++) {
		ret = i2c_transfer(ts->client->adapter, msgs, 2);
		if (ret == 2)
			return 0;
		if (ret >= 0)
			ret = -EIO;
		usleep_range(TS_I2C_RETRY_DELAY_US, TS_I2C_RETRY_DELAY_US + 500);
	}

	return ret;
}

/* Read memory through the FTS address frame: <cmd><addr big-endian> + read. */
static int ts_read_mem(struct cepheus_touch *ts, u8 cmd, u32 addr,
		       int addr_len, u8 *out, u16 len)
{
	u8 frame[1 + 3];
	int i;

	if (addr_len > 3 || len > TS_MAX_XFER)
		return -EINVAL;

	frame[0] = cmd;
	for (i = 0; i < addr_len; i++)
		frame[1 + i] = (u8)(addr >> ((addr_len - 1 - i) * 8));

	return ts_i2c_write_read(ts, frame, 1 + addr_len, out, len);
}

/* Poll FIFO until an event with the given first (and optional second) byte. */
static int ts_poll_event(struct cepheus_touch *ts, u8 evt_type, u8 evt_sub,
			 unsigned int timeout_ms)
{
	u8 cmd = FTS_CMD_FIFO_READ;
	u8 ev[TS_EVENT_SIZE];
	ktime_t deadline = ktime_add_ms(ktime_get(), timeout_ms);

	do {
		int ret = ts_i2c_write_read(ts, &cmd, 1, ev, sizeof(ev));

		if (!ret &&
		    (ev[0] == evt_type &&
		     (evt_sub == 0xff || ev[1] == evt_sub)))
			return 0;
		usleep_range(2000, 2500);
	} while (ktime_compare(ktime_get(), deadline) < 0);

	return -ETIMEDOUT;
}

/*
 * Set the scan mode.  Low power mode is sent as a two byte command, active
 * mode carries the scan settings byte (docs/modules/touch.md section 2).
 */
static int ts_set_scan_mode(struct cepheus_touch *ts, u8 mode, u8 settings)
{
	u8 cmd[3] = { FTS_CMD_SCAN_MODE, mode, settings };
	u16 len = (mode == FTS_SCAN_MODE_LOW_POWER) ? 2 : 3;

	return ts_i2c_write(ts, cmd, len);
}

static int ts_set_gesture_mask(struct cepheus_touch *ts, const u8 *mask)
{
	u8 cmd[2 + TS_GESTURE_MASK_SIZE] = { FTS_CMD_FEATURE, FTS_FEAT_GESTURE };

	memcpy(&cmd[2], mask, TS_GESTURE_MASK_SIZE);
	return ts_i2c_write(ts, cmd, sizeof(cmd));
}

static int ts_enter_gesture_mode(struct cepheus_touch *ts)
{
	u8 mask[TS_GESTURE_MASK_SIZE] = {
		BIT(TS_GESTURE_DOUBLE_TAP % 8),
	};
	int ret;

	ret = ts_set_gesture_mask(ts, mask);
	if (ret)
		return ret;

	return ts_set_scan_mode(ts, FTS_SCAN_MODE_LOW_POWER, 0);
}

static int ts_fifo_read(struct cepheus_touch *ts, u8 *buf, unsigned int *count)
{
	u8 cmd = FTS_CMD_FIFO_READ;
	u8 first[TS_EVENT_SIZE];
	unsigned int remaining;
	int ret;

	ret = ts_i2c_write_read(ts, &cmd, 1, first, sizeof(first));
	if (ret)
		return ret;

	memcpy(buf, first, TS_EVENT_SIZE);
	remaining = first[7] & TS_FIFO_REMAINING_MASK;
	remaining = min_t(unsigned int, remaining, TS_FIFO_DEPTH - 1);

	if (remaining) {
		ret = ts_i2c_write_read(ts, &cmd, 1, buf + TS_EVENT_SIZE,
					remaining * TS_EVENT_SIZE);
		if (ret)
			return ret;
	}

	*count = remaining + 1;
	return 0;
}

static void ts_release_all(struct cepheus_touch *ts)
{
	unsigned int id;

	if (!ts->active_mask)
		return;

	for (id = 0; id < ts->max_contacts; id++) {
		if (!(ts->active_mask & BIT(id)))
			continue;
		input_mt_slot(ts->input, id);
		input_mt_report_slot_state(ts->input, MT_TOOL_FINGER, false);
	}

	ts->active_mask = 0;
	input_report_key(ts->input, BTN_TOUCH, 0);
	input_mt_sync_frame(ts->input);
	input_sync(ts->input);
}

static void ts_handle_gesture(struct cepheus_touch *ts, const u8 *ev)
{
	if (!ts->wakeup_enabled)
		return;
	if (ev[2] != TS_GESTURE_DOUBLE_TAP)
		return;

	dev_dbg(&ts->client->dev, "double tap wake gesture\n");
	input_report_key(ts->input, KEY_WAKEUP, 1);
	input_sync(ts->input);
	input_report_key(ts->input, KEY_WAKEUP, 0);
	input_sync(ts->input);
}

static void ts_report_contact(struct cepheus_touch *ts, const u8 *ev)
{
	u8 id = ev[1] >> 4;
	u8 type = ev[1] & 0x0f;
	unsigned int x, y, area;

	if (id >= ts->max_contacts)
		return;

	switch (type) {
	case TS_TOUCH_FINGER:
	case TS_TOUCH_GLOVE:
	case TS_TOUCH_STYLUS:
	case TS_TOUCH_PALM:
		break;
	default:
		/* Hover and reserved touch types are not reported. */
		return;
	}

	x = ((unsigned int)(ev[3] & 0x0f) << 8) | ev[2];
	y = ((unsigned int)ev[4] << 4) | ((ev[3] & 0xf0) >> 4);
	if (x >= ts->max_x)
		x = ts->max_x - 1;
	if (y >= ts->max_y)
		y = ts->max_y - 1;

	if (ev[0] == TS_EVT_MOTION_POINT)
		area = ((unsigned int)ev[5] << 8) | ev[6];
	else
		area = TS_TOUCH_MINOR_ON;
	area = min_t(unsigned int, area, TS_MAX_AREA);

	input_mt_slot(ts->input, id);
	input_mt_report_slot_state(ts->input, MT_TOOL_FINGER, true);
	input_report_abs(ts->input, ABS_MT_POSITION_X, x);
	input_report_abs(ts->input, ABS_MT_POSITION_Y, y);
	input_report_abs(ts->input, ABS_MT_TOUCH_MAJOR, area);
	input_report_abs(ts->input, ABS_MT_TOUCH_MINOR, TS_TOUCH_MINOR_ON);
	input_report_abs(ts->input, ABS_MT_DISTANCE, 0);

	ts->active_mask |= BIT(id);
	ts->reported = true;
}

static void ts_report_leave(struct cepheus_touch *ts, const u8 *ev)
{
	u8 id = ev[1] >> 4;

	if (id >= ts->max_contacts)
		return;

	input_mt_slot(ts->input, id);
	input_mt_report_slot_state(ts->input, MT_TOOL_FINGER, false);
	ts->active_mask &= ~BIT(id);
	ts->reported = true;
}

static void ts_handle_events(struct cepheus_touch *ts, const u8 *buf,
			     unsigned int count, bool suspended)
{
	unsigned int i;

	for (i = 0; i < count; i++) {
		const u8 *ev = buf + i * TS_EVENT_SIZE;

		if (ev[0] == TS_EVT_NOEVENT)
			break;

		switch (ev[0]) {
		case TS_EVT_ENTER_POINT:
		case TS_EVT_MOTION_POINT:
			if (!suspended)
				ts_report_contact(ts, ev);
			break;
		case TS_EVT_LEAVE_POINT:
			if (!suspended)
				ts_report_leave(ts, ev);
			break;
		case TS_EVT_USER_REPORT:
			if (ev[1] == TS_USER_GESTURE)
				ts_handle_gesture(ts, ev);
			break;
		case TS_EVT_ERROR:
			dev_warn_ratelimited(&ts->client->dev,
					     "controller error event %02x %02x\n",
					     ev[1], ev[2]);
			break;
		case TS_EVT_CONTROLLER_READY:
		case TS_EVT_STATUS_UPDATE:
		default:
			break;
		}
	}
}

/*
 * Read one batch of FIFO events and dispatch them.  When @suspended is true
 * (system resume drain) only wake gestures are processed.
 */
static int ts_process_fifo(struct cepheus_touch *ts, bool suspended)
{
	u8 buf[TS_EVENT_SIZE * TS_FIFO_DEPTH];
	unsigned int count;
	int ret;

	ret = ts_fifo_read(ts, buf, &count);
	if (ret)
		return ret;

	ts->reported = false;
	ts_handle_events(ts, buf, count, suspended);
	if (!suspended && ts->reported) {
		input_report_key(ts->input, BTN_TOUCH, ts->active_mask != 0);
		input_mt_sync_frame(ts->input);
		input_sync(ts->input);
	}

	return 0;
}

/* Drop pending FIFO events (bounded) before entering a low power state. */
static void ts_discard_fifo(struct cepheus_touch *ts)
{
	u8 buf[TS_EVENT_SIZE * TS_FIFO_DEPTH];
	unsigned int count;
	int i;

	for (i = 0; i < 2; i++) {
		if (ts_fifo_read(ts, buf, &count))
			return;
		if (buf[0] == TS_EVT_NOEVENT)
			return;
	}
}

/* Pulse the active low reset line and wait for CONTROLLER_READY. */
static int ts_reset(struct cepheus_touch *ts)
{
	int attempt;
	int ret = -ETIMEDOUT;

	for (attempt = 0; attempt < TS_RESET_RETRIES; attempt++) {
		gpiod_set_value_cansleep(ts->reset_gpio, 1);
		usleep_range(TS_RESET_PULSE_US, TS_RESET_PULSE_US + 1000);
		gpiod_set_value_cansleep(ts->reset_gpio, 0);

		ret = ts_poll_event(ts, TS_EVT_CONTROLLER_READY, 0xff,
				    TS_READY_TIMEOUT_MS);
		if (!ret)
			return 0;
	}

	return ret;
}

static u16 ts_le16(const u8 *p)
{
	return (u16)p[0] | ((u16)p[1] << 8);
}

/* Request and parse the 208 byte System Info frame from the controller. */
static int ts_load_sysinfo(struct cepheus_touch *ts)
{
	static const u8 request[3] = {
		FTS_CMD_SYSTEM, FTS_SYS_CMD_LOAD_DATA, FTS_LOAD_SYS_INFO,
	};
	u8 hdr[TS_DATA_HEADER_SIZE];
	u8 info[TS_SYSINFO_SIZE];
	unsigned int old_count, new_count = 0;
	ktime_t deadline;
	int ret;

	ret = ts_read_mem(ts, FTS_CMD_FRAMEBUFFER_R, 0, 2, hdr, sizeof(hdr));
	if (ret)
		return ret;
	if (hdr[0] != TS_HEADER_SIGNATURE)
		return -EPROTO;
	old_count = ((unsigned int)hdr[3] << 8) | hdr[2];

	ret = ts_i2c_write(ts, request, sizeof(request));
	if (ret)
		return ret;

	deadline = ktime_add_ms(ktime_get(), TS_DATA_TIMEOUT_MS);
	do {
		ret = ts_read_mem(ts, FTS_CMD_FRAMEBUFFER_R, 0, 2, hdr,
				  sizeof(hdr));
		if (ret)
			return ret;
		if (hdr[0] != TS_HEADER_SIGNATURE)
			return -EPROTO;
		new_count = ((unsigned int)hdr[3] << 8) | hdr[2];
		if (new_count != old_count)
			break;
		usleep_range(2000, 2500);
	} while (ktime_compare(ktime_get(), deadline) < 0);

	if (new_count == old_count)
		return -ETIMEDOUT;

	ret = ts_read_mem(ts, FTS_CMD_FRAMEBUFFER_R, 0, 2, info, sizeof(info));
	if (ret)
		return ret;
	if (info[0] != TS_HEADER_SIGNATURE || info[1] != FTS_LOAD_SYS_INFO)
		return -EPROTO;

	ts->fw_version = ts_le16(&info[16]);
	ts->config_version = ts_le16(&info[20]);

	dev_info(&ts->client->dev,
		 "FTS521 system info: chip ids 0x%04x/0x%04x, fw 0x%04x, cfg 0x%04x, panel %ux%u\n",
		 ts_le16(&info[10]), ts_le16(&info[14]), ts->fw_version,
		 ts->config_version, ts_le16(&info[80]),
		 ts_le16(&info[82]));

	return 0;
}

/* Reset the controller and enable active scanning. */
static int ts_start_controller(struct cepheus_touch *ts)
{
	int ret;

	ret = ts_reset(ts);
	if (ret)
		return ret;

	/* System info is informational; failure does not prevent scanning. */
	ret = ts_load_sysinfo(ts);
	if (ret)
		dev_warn(&ts->client->dev, "failed to read system info: %d\n",
			 ret);

	ret = ts_set_scan_mode(ts, FTS_SCAN_MODE_ACTIVE, FTS_ACTIVE_SCAN_ALL);
	if (ret)
		return ret;

	return 0;
}

static irqreturn_t ts_irq_thread(int irq, void *data)
{
	struct cepheus_touch *ts = data;
	struct device *dev = &ts->client->dev;
	bool need_wait = false;
	int ret;

	mutex_lock(&ts->lock);
	if (ts->system_suspended) {
		need_wait = true;
	} else {
		ret = ts_process_fifo(ts, false);
		if (ret)
			dev_err_ratelimited(dev, "failed to read touch events: %d\n",
					    ret);
	}
	mutex_unlock(&ts->lock);

	if (!need_wait)
		return IRQ_HANDLED;

	/*
	 * Interrupt while suspended: mark the wakeup source and wait (bounded)
	 * for the system resume callback, which drains the FIFO so a wake
	 * gesture is reported before the controller is re-initialized.
	 */
	if (ts->wakeup_enabled) {
		pm_stay_awake(dev);
		pm_wakeup_event(dev, 0);
	}
	if (!wait_for_completion_timeout(&ts->resume_done,
					 msecs_to_jiffies(TS_RESUME_TIMEOUT_MS)))
		dev_warn_ratelimited(dev, "resume completion timed out\n");
	if (ts->wakeup_enabled)
		pm_relax(dev);

	return IRQ_HANDLED;
}

static int cepheus_touch_suspend(struct device *dev)
{
	struct cepheus_touch *ts = dev_get_drvdata(dev);
	int ret;

	mutex_lock(&ts->lock);

	ts_release_all(ts);
	ts_discard_fifo(ts);

	if (ts->wakeup_enabled) {
		ret = ts_enter_gesture_mode(ts);
		if (ret)
			dev_warn(dev, "failed to enter gesture scan mode: %d\n",
				 ret);
		if (device_may_wakeup(dev)) {
			ret = enable_irq_wake(ts->client->irq);
			if (ret)
				dev_warn(dev, "failed to enable irq wake: %d\n",
					 ret);
			else
				ts->wake_irq_enabled = true;
		}
	} else {
		ret = ts_set_scan_mode(ts, FTS_SCAN_MODE_ACTIVE,
				       FTS_ACTIVE_SCAN_OFF);
		if (ret)
			dev_warn(dev, "failed to stop sensing: %d\n", ret);
	}

	reinit_completion(&ts->resume_done);
	ts->system_suspended = true;
	mutex_unlock(&ts->lock);

	return 0;
}

static int cepheus_touch_resume(struct device *dev)
{
	struct cepheus_touch *ts = dev_get_drvdata(dev);
	int ret;

	mutex_lock(&ts->lock);

	if (ts->wake_irq_enabled) {
		ret = disable_irq_wake(ts->client->irq);
		if (ret)
			dev_warn(dev, "failed to disable irq wake: %d\n", ret);
		ts->wake_irq_enabled = false;
	}

	/*
	 * Supplies stayed on and the controller is in low power gesture scan.
	 * Drain pending events first so a wake gesture is reported as
	 * KEY_WAKEUP before the reset below clears the FIFO.
	 */
	if (ts->wakeup_enabled) {
		ret = ts_process_fifo(ts, true);
		if (ret)
			dev_warn(dev, "failed to read pending events: %d\n", ret);
	}

	ret = ts_start_controller(ts);
	if (ret)
		dev_err(dev, "controller re-initialization failed: %d\n", ret);

	ts->system_suspended = false;
	complete_all(&ts->resume_done);
	mutex_unlock(&ts->lock);

	return 0;
}

static const struct dev_pm_ops cepheus_touch_pm_ops = {
	SYSTEM_SLEEP_PM_OPS(cepheus_touch_suspend, cepheus_touch_resume)
};

static int cepheus_touch_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct cepheus_touch *ts;
	struct input_dev *input;
	u32 val;
	int ret;

	ts = devm_kzalloc(dev, sizeof(*ts), GFP_KERNEL);
	if (!ts)
		return -ENOMEM;

	ts->client = client;
	ts->max_contacts = TS_MAX_CONTACTS;
	mutex_init(&ts->lock);
	init_completion(&ts->resume_done);
	i2c_set_clientdata(client, ts);

	ret = device_property_read_u32(dev, "touchscreen-size-x", &val);
	if (ret)
		return dev_err_probe(dev, ret, "missing touchscreen-size-x\n");
	ts->max_x = val;

	ret = device_property_read_u32(dev, "touchscreen-size-y", &val);
	if (ret)
		return dev_err_probe(dev, ret, "missing touchscreen-size-y\n");
	ts->max_y = val;

	if (!ts->max_x || !ts->max_y)
		return dev_err_probe(dev, -EINVAL, "invalid touchscreen size\n");

	if (device_property_present(dev, "touchscreen-max-contact-count")) {
		ret = device_property_read_u32(dev,
					       "touchscreen-max-contact-count",
					       &val);
		if (ret)
			return dev_err_probe(dev, ret,
					     "invalid touchscreen-max-contact-count\n");
		if (!val || val > TS_MAX_CONTACTS)
			return dev_err_probe(dev, -EINVAL,
					     "touchscreen-max-contact-count %u out of range\n",
					     val);
		ts->max_contacts = val;
	}

	ts->wakeup_enabled = device_property_present(dev, "wakeup-source");

	if (!client->irq)
		return dev_err_probe(dev, -EINVAL, "missing interrupt\n");

	ts->vdd = devm_regulator_get(dev, "vdd");
	if (IS_ERR(ts->vdd))
		return dev_err_probe(dev, PTR_ERR(ts->vdd),
				     "failed to get vdd supply\n");

	ts->avdd = devm_regulator_get(dev, "avdd");
	if (IS_ERR(ts->avdd))
		return dev_err_probe(dev, PTR_ERR(ts->avdd),
				     "failed to get avdd supply\n");

	ts->reset_gpio = devm_gpiod_get(dev, "reset", GPIOD_OUT_LOW);
	if (IS_ERR(ts->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(ts->reset_gpio),
				     "failed to get reset gpio\n");

	ret = regulator_enable(ts->vdd);
	if (ret)
		return dev_err_probe(dev, ret, "failed to enable vdd supply\n");

	ret = regulator_enable(ts->avdd);
	if (ret) {
		dev_err_probe(dev, ret, "failed to enable avdd supply\n");
		goto err_vdd;
	}

	input = devm_input_allocate_device(dev);
	if (!input) {
		ret = -ENOMEM;
		goto err_avdd;
	}

	ts->input = input;
	input->name = "cepheus-touch";
	input->id.bustype = BUS_I2C;
	input->dev.parent = dev;

	input_set_capability(input, EV_KEY, BTN_TOUCH);
	input_set_capability(input, EV_KEY, BTN_TOOL_FINGER);
	if (ts->wakeup_enabled)
		input_set_capability(input, EV_KEY, KEY_WAKEUP);

	input_set_abs_params(input, ABS_MT_POSITION_X, 0, ts->max_x - 1, 0, 0);
	input_set_abs_params(input, ABS_MT_POSITION_Y, 0, ts->max_y - 1, 0, 0);
	input_set_abs_params(input, ABS_MT_TOUCH_MAJOR, 0, TS_MAX_AREA, 0, 0);
	input_set_abs_params(input, ABS_MT_TOUCH_MINOR, 0, TS_TOUCH_MINOR_ON,
			     0, 0);
	input_set_abs_params(input, ABS_MT_DISTANCE, 0, TS_MAX_DISTANCE, 0, 0);

	ret = input_mt_init_slots(input, ts->max_contacts, INPUT_MT_DIRECT);
	if (ret) {
		dev_err_probe(dev, ret, "failed to initialize MT slots\n");
		goto err_avdd;
	}

	ret = ts_start_controller(ts);
	if (ret) {
		dev_err_probe(dev, ret, "controller initialization failed\n");
		goto err_avdd;
	}

	ret = input_register_device(input);
	if (ret) {
		dev_err_probe(dev, ret, "failed to register input device\n");
		goto err_avdd;
	}

	ret = devm_request_threaded_irq(dev, client->irq, NULL, ts_irq_thread,
					IRQF_ONESHOT, dev_name(dev), ts);
	if (ret) {
		dev_err_probe(dev, ret, "failed to request irq %d\n",
			      client->irq);
		goto err_avdd;
	}

	ret = device_init_wakeup(dev, ts->wakeup_enabled);
	if (ret)
		dev_warn(dev, "failed to initialize wakeup: %d\n", ret);

	dev_info(dev, "FTS521 touchscreen ready: %ux%u, %u contacts%s\n",
		 ts->max_x, ts->max_y, ts->max_contacts,
		 ts->wakeup_enabled ? ", wake gesture enabled" : "");

	return 0;

err_avdd:
	if (regulator_disable(ts->avdd))
		dev_warn(dev, "failed to disable avdd supply on error path\n");
err_vdd:
	if (regulator_disable(ts->vdd))
		dev_warn(dev, "failed to disable vdd supply on error path\n");
	return ret;
}

static void cepheus_touch_remove(struct i2c_client *client)
{
	struct cepheus_touch *ts = i2c_get_clientdata(client);
	struct device *dev = &client->dev;
	int ret;

	device_init_wakeup(dev, false);

	/* Stop new interrupts before powering the controller down. */
	disable_irq(client->irq);

	mutex_lock(&ts->lock);
	ts->system_suspended = true;
	ret = ts_set_scan_mode(ts, FTS_SCAN_MODE_ACTIVE, FTS_ACTIVE_SCAN_OFF);
	if (ret)
		dev_warn(dev, "failed to stop sensing on remove: %d\n", ret);
	ts_release_all(ts);
	mutex_unlock(&ts->lock);

	if (regulator_disable(ts->avdd))
		dev_warn(dev, "failed to disable avdd supply\n");
	if (regulator_disable(ts->vdd))
		dev_warn(dev, "failed to disable vdd supply\n");
}

static const struct of_device_id cepheus_touch_of_match[] = {
	{ .compatible = "st,fts" },
	{ }
};
MODULE_DEVICE_TABLE(of, cepheus_touch_of_match);

static const struct i2c_device_id cepheus_touch_id[] = {
	{ "st,fts" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, cepheus_touch_id);

static struct i2c_driver cepheus_touch_driver = {
	.driver = {
		.name = TS_DRV_NAME,
		.of_match_table = cepheus_touch_of_match,
		.pm = pm_sleep_ptr(&cepheus_touch_pm_ops),
	},
	.probe = cepheus_touch_probe,
	.remove = cepheus_touch_remove,
	.id_table = cepheus_touch_id,
};

module_i2c_driver(cepheus_touch_driver);

MODULE_DESCRIPTION("STMicroelectronics FTS521 touchscreen driver for Xiaomi Mi 9 (cepheus)");
MODULE_LICENSE("GPL");
