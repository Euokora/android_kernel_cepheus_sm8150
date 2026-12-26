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

# Register the BakaSU LKM module (built out-of-tree from third_party/bakasu)
# for first-stage init loading from the boot ramdisk (/lib/modules/modules.load).
# BakaSU is not part of the kernel tree or Image; the workflow packages its
# external-module output into the ramdisk.
if [ -f "$RAMDISK/lib/modules/kernelsu.ko" ]; then
  set_perm 0 0 755 "$RAMDISK/lib/modules";
  set_perm 0 0 644 "$RAMDISK/lib/modules/kernelsu.ko";
  if [ ! -f "$RAMDISK/lib/modules/modules.load" ]; then
    : > "$RAMDISK/lib/modules/modules.load";
  fi;
  grep -q '^kernelsu\.ko$' "$RAMDISK/lib/modules/modules.load" || \
    echo 'kernelsu.ko' >> "$RAMDISK/lib/modules/modules.load";
  set_perm 0 0 644 "$RAMDISK/lib/modules/modules.load";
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
