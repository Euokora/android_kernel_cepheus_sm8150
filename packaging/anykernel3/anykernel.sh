### AnyKernel3 Ramdisk Mod Script
## osm0sis @ xda-developers
## Adapted for Xiaomi Mi 9 (cepheus): A-only legacy boot partition with
## Android boot image header v2 (no init_boot/vendor_boot; retrofit dynamic
## partitions keep boot outside the super partition).

### AnyKernel setup
# global properties
properties() { '
kernel.string=Cepheus ACK 7.3 LTS GKI (Euokora) with BakaSU (LKM)
do.devicecheck=1
do.modules=0
do.systemless=0
do.cleanup=1
do.cleanuponabort=0
device.name1=cepheus
device.name2=
device.name3=
device.name4=
device.name5=
supported.versions=
supported.patchlevels=
supported.vendorpatchlevels=
'; } # end properties


### AnyKernel install
## boot files attributes
boot_attributes() {
set_perm_recursive 0 0 755 644 $RAMDISK/*;
set_perm_recursive 0 0 750 750 $RAMDISK/init* $RAMDISK/sbin;
} # end attributes

# boot shell variables
# cepheus is A-only: the legacy boot partition is a raw physical partition
# (outside the retrofit super partition) and there is no init_boot/vendor_boot.
BLOCK=/dev/block/bootdevice/by-name/boot;
IS_SLOT_DEVICE=0;
RAMDISK_COMPRESSION=auto;
PATCH_VBMETA_FLAG=auto;

# import functions/variables and setup patching - see for reference (DO NOT REMOVE)
. tools/ak3-core.sh;

# boot install
dump_boot;

# Kernel console over the built-in USB serial gadget (ttyGS0, CDC ACM), so
# early kernel logs can be read on a PC via /dev/ttyACM* without display/adb.
patch_cmdline "console=ttyGS0" "console=ttyGS0";

# Mainline drm_log console (CONFIG_DRM_CLIENT_LOG=y, CONFIG_DRM_CLIENT_DEFAULT="log")
# prints the kernel boot log on the panel.  register_console() only enables
# consoles matching a cmdline "console=" entry, so drm_log must be listed
# explicitly even when ttyMSM0/ttyGS0 are present.
patch_cmdline "console=drm_log" "console=drm_log";

# The bootloader leaves the MDSS/DPU/DSI clocks running.  Without this flag
# late_initcall clk_disable_unused() races with drm_log's first atomic commit
# (which runs from the printk console thread as soon as drm_log is enabled)
# and tries to gate display clocks that are still driving the old scanout,
# producing "disp_cc_mdss_* status stuck at 'on'" WARN stacks that flood the
# serial console for seconds.  Keep the clocks alone; the real DPU/DSI drivers
# manage them through runtime PM once the display is taken over.
patch_cmdline "clk_ignore_unused" "clk_ignore_unused";

# Register the GKI-compatible cepheus touch vendor module for first-stage
# init loading from the boot ramdisk (/lib/modules/modules.load).
if [ -f "$RAMDISK/lib/modules/cepheus_touch.ko" ]; then
  set_perm 0 0 755 "$RAMDISK/lib/modules";
  set_perm 0 0 644 "$RAMDISK/lib/modules/cepheus_touch.ko";
  if [ ! -f "$RAMDISK/lib/modules/modules.load" ]; then
    : > "$RAMDISK/lib/modules/modules.load";
  fi;
  grep -q '^cepheus_touch\.ko$' "$RAMDISK/lib/modules/modules.load" || \
    echo 'cepheus_touch.ko' >> "$RAMDISK/lib/modules/modules.load";
  set_perm 0 0 644 "$RAMDISK/lib/modules/modules.load";
fi;

if [ -f "$RAMDISK/lib/modules/cepheus_haptics.ko" ]; then
  set_perm 0 0 755 "$RAMDISK/lib/modules";
  set_perm 0 0 644 "$RAMDISK/lib/modules/cepheus_haptics.ko";
  if [ ! -f "$RAMDISK/lib/modules/modules.load" ]; then
    : > "$RAMDISK/lib/modules/modules.load";
  fi;
  grep -q '^cepheus_haptics\.ko$' "$RAMDISK/lib/modules/modules.load" || \
    echo 'cepheus_haptics.ko' >> "$RAMDISK/lib/modules/modules.load";
  set_perm 0 0 644 "$RAMDISK/lib/modules/modules.load";
fi;

if [ -f "$RAMDISK/lib/modules/cepheus_wlc.ko" ]; then
  set_perm 0 0 755 "$RAMDISK/lib/modules";
  set_perm 0 0 644 "$RAMDISK/lib/modules/cepheus_wlc.ko";
  if [ ! -f "$RAMDISK/lib/modules/modules.load" ]; then
    : > "$RAMDISK/lib/modules/modules.load";
  fi;
  grep -q '^cepheus_wlc\.ko$' "$RAMDISK/lib/modules/modules.load" || \
    echo 'cepheus_wlc.ko' >> "$RAMDISK/lib/modules/modules.load";
  set_perm 0 0 644 "$RAMDISK/lib/modules/modules.load";
fi;

if [ -f "$RAMDISK/lib/modules/cepheus_smb1390.ko" ]; then
  set_perm 0 0 755 "$RAMDISK/lib/modules";
  set_perm 0 0 644 "$RAMDISK/lib/modules/cepheus_smb1390.ko";
  if [ ! -f "$RAMDISK/lib/modules/modules.load" ]; then
    : > "$RAMDISK/lib/modules/modules.load";
  fi;
  grep -q '^cepheus_smb1390\.ko$' "$RAMDISK/lib/modules/modules.load" || \
    echo 'cepheus_smb1390.ko' >> "$RAMDISK/lib/modules/modules.load";
  set_perm 0 0 644 "$RAMDISK/lib/modules/modules.load";
fi;

if [ -f "$RAMDISK/lib/modules/cepheus_fingerprint.ko" ]; then
  set_perm 0 0 755 "$RAMDISK/lib/modules";
  set_perm 0 0 644 "$RAMDISK/lib/modules/cepheus_fingerprint.ko";
  if [ ! -f "$RAMDISK/lib/modules/modules.load" ]; then
    : > "$RAMDISK/lib/modules/modules.load";
  fi;
  grep -q '^cepheus_fingerprint\.ko$' "$RAMDISK/lib/modules/modules.load" || \
    echo 'cepheus_fingerprint.ko' >> "$RAMDISK/lib/modules/modules.load";
  set_perm 0 0 644 "$RAMDISK/lib/modules/modules.load";
fi;

# First-stage init wrapper ($AKHOME/lkmloader, static aarch64):
#  - creates /dev/block/by-name/* symlinks from /sys/class/block uevents and
#    waits for PARTNAME=system (ACK 7.3 UFS probe can finish ~100 ms before
#    /init, otherwise Android's first-stage mount fails with
#    "realpath failed: /dev/block/by-name/system");
#  - in the optional -bakasu variant (ramdisk/kernelsu.ko also present),
#    resolves kernelsu.ko's undefined non-exported symbols from
#    /proc/kallsyms (SHN_ABS rewrite) and calls init_module;
#  - then execs /init.real (original first-stage init) with the original argv.
# Idempotent: an existing /init.real is preserved.
if [ -f "$AKHOME/lkmloader" ]; then
  if [ -e "$RAMDISK/init" ] || [ -L "$RAMDISK/init" ]; then
    if [ ! -e "$RAMDISK/init.real" ] && [ ! -L "$RAMDISK/init.real" ]; then
      mv "$RAMDISK/init" "$RAMDISK/init.real";
    fi;
    cp -f "$AKHOME/lkmloader" "$RAMDISK/init";
    set_perm 0 0 750 "$RAMDISK/init.real";
    set_perm 0 0 755 "$RAMDISK/init";
    if [ -f "$RAMDISK/kernelsu.ko" ]; then
      set_perm 0 0 644 "$RAMDISK/kernelsu.ko";
    fi;
  fi;
fi;

# Register the in-tree feature modules (WiFi/BT, NFC, LEDs) staged by the
# workflow.  cepheus-modules.load holds their names in dependency order as
# resolved by depmod/modprobe during the build; append them to modules.load.
if [ -f "$RAMDISK/lib/modules/cepheus-modules.load" ]; then
  set_perm 0 0 755 "$RAMDISK/lib/modules";
  if [ ! -f "$RAMDISK/lib/modules/modules.load" ]; then
    : > "$RAMDISK/lib/modules/modules.load";
  fi;
  set_perm 0 0 644 "$RAMDISK/lib/modules/"*.ko;
  while IFS= read -r mod; do
    [ -n "$mod" ] || continue;
    grep -q "^${mod}$" "$RAMDISK/lib/modules/modules.load" || \
      echo "$mod" >> "$RAMDISK/lib/modules/modules.load";
  done < "$RAMDISK/lib/modules/cepheus-modules.load";
  set_perm 0 0 644 "$RAMDISK/lib/modules/modules.load";
  set_perm 0 0 644 "$RAMDISK/lib/modules/cepheus-modules.load";
fi;

write_boot;
## end boot install
