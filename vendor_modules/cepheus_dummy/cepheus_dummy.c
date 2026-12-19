// SPDX-License-Identifier: GPL-2.0-only
/*
 * Phase-2 dummy vendor module for Xiaomi Mi 9 (cepheus).
 *
 * Purpose: validates the ACK 6.18 GKI vendor-module load path end to end:
 * build as .ko against the KMI, package into the vendor_boot ramdisk
 * (/lib/modules/modules.load), and load from first-stage init without any
 * unresolved KMI symbols.  It intentionally only logs on load/unload.
 */

#include <linux/init.h>
#include <linux/module.h>

static int __init cepheus_dummy_init(void)
{
	pr_info("cepheus_dummy: module loaded\n");
	return 0;
}

static void __exit cepheus_dummy_exit(void)
{
	pr_info("cepheus_dummy: module unloaded\n");
}

module_init(cepheus_dummy_init);
module_exit(cepheus_dummy_exit);

MODULE_DESCRIPTION("Xiaomi Mi 9 (cepheus) vendor module load-path dummy");
MODULE_LICENSE("GPL");
