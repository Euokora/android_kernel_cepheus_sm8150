/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Compatibility shims for the downstream QSEECOM driver on ACK 7.3.
 *
 * Provides the small pieces of the old downstream SCM / msm_bus / ICE
 * interfaces that qseecom.c still refers to, mapped onto upstream APIs.
 */
#ifndef __QSEECOM_COMPAT_H
#define __QSEECOM_COMPAT_H

#include <linux/types.h>
#include <linux/kernel.h>
#include <linux/delay.h>
#include <linux/string.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/timer.h>
#include <linux/jiffies.h>
#include <linux/iosys-map.h>
#include <linux/of.h>
#include <linux/clk.h>
#include <linux/platform_device.h>
#include <linux/firmware/qcom/qcom_scm.h>
#include <asm/cacheflush.h>

/* --- SCM --- */
#define SCM_SVC_INFO		0x6
#define SCM_SVC_ES		0x10
#define SCM_SVC_MDTP		0x12
#define SCM_SVC_TZSCHEDULER	0xFC

#define SCM_SIP_FNID(s, c)	(((((s) & 0xFF) << 8) | ((c) & 0xFF)) | 0x02000000)

#define MAX_SCM_ARGS	10
#define MAX_SCM_RETS	3

#define SCM_ARGS_IMPL(num, a, b, c, d, e, f, g, h, i, j, ...) (\
			(((a) & 0xff) << 4) | \
			(((b) & 0xff) << 6) | \
			(((c) & 0xff) << 8) | \
			(((d) & 0xff) << 10) | \
			(((e) & 0xff) << 12) | \
			(((f) & 0xff) << 14) | \
			(((g) & 0xff) << 16) | \
			(((h) & 0xff) << 18) | \
			(((i) & 0xff) << 20) | \
			(((j) & 0xff) << 22) | \
			(num & 0xffff))

#define SCM_ARGS(...) SCM_ARGS_IMPL(__VA_ARGS__, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)

struct scm_desc {
	u32 arginfo;
	u64 args[MAX_SCM_ARGS];
	u64 ret[MAX_SCM_RETS];
};

int qcom_scm_qsee_call(u32 fn_id, u32 arginfo, const u64 *args, u64 *ret);

static inline int scm_call2_noretry(u32 fn_id, struct scm_desc *desc)
{
	return qcom_scm_qsee_call(fn_id, desc->arginfo, desc->args, desc->ret);
}

static inline int scm_call2(u32 fn_id, struct scm_desc *desc)
{
	int ret, n = 0;

	do {
		ret = qcom_scm_qsee_call(fn_id, desc->arginfo,
					 desc->args, desc->ret);
		if (ret == -EBUSY)
			msleep(30);
	} while (ret == -EBUSY && n++ < 67);
	return ret;
}

/* --- msm_bus (bus scaling is disabled on this platform) --- */
struct msm_bus_scale_pdata {
	int dummy;
};

static inline struct msm_bus_scale_pdata *
msm_bus_cl_get_pdata(struct platform_device *pdev)
{
	return NULL;
}

static inline uint32_t
msm_bus_scale_register_client(struct msm_bus_scale_pdata *pdata)
{
	return 0;
}

static inline int
msm_bus_scale_client_update_request(uint32_t client, unsigned int index)
{
	return 0;
}

static inline void msm_bus_scale_unregister_client(uint32_t client)
{
}

/* --- ICE (FDE key management not used without qcom ICE) --- */
static inline int qcom_ice_setup_ice_hw(const char *storage, bool enable)
{
	return 0;
}

static inline void qcom_ice_set_fde_flag(unsigned int flag)
{
}

/* --- cache maintenance helper used by the downstream driver --- */
static inline void qseecom_dmac_flush_range(const void *start, const void *end)
{
	dcache_clean_inval_poc((unsigned long)start, (unsigned long)end);
}
#define dmac_flush_range(start, end) \
	qseecom_dmac_flush_range((const void *)(start), (const void *)(end))

/* --- strlcpy was removed from the kernel; strscpy has the same ABI --- */
static inline size_t qsee_strlcpy(char *dest, const char *src, size_t size)
{
	ssize_t r = strscpy(dest, src, size);

	return r < 0 ? strlen(src) : (size_t)r;
}
#define strlcpy(dest, src, size) qsee_strlcpy((dest), (src), (size))

#endif /* __QSEECOM_COMPAT_H */
