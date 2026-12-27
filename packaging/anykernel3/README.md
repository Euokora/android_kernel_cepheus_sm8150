# AnyKernel3 flashable zip runtime (cepheus)

This directory is the minimal AnyKernel3 runtime committed to this repository so
that `.github/workflows/build-gki.yml` can package a flashable zip without
network access: the workflow only assembles files already in the repository
plus the freshly built `Image`, DTB, `cepheus_touch.ko` and the in-tree
feature modules (WiFi/BT, NFC, LEDs) staged into `ramdisk_modules/` with a
dependency-ordered `cepheus-modules.load` list.

- Upstream: <https://github.com/osm0sis/AnyKernel3>
- Pinned commit: `41f04bdb4ee30a44e429c2c1131d5e8bb32b15f1`
- Included files: `META-INF/com/google/android/{update-binary,updater-script}`,
  `tools/{ak3-core.sh,magiskboot,busybox}`, `LICENSE`.
- `anykernel.sh` is adapted from the upstream template for Xiaomi Mi 9
  (cepheus): A-only raw `boot` partition, legacy boot image header v2,
  no `init_boot`/`vendor_boot`; it overlays `cepheus_touch.ko` and the
  in-tree feature modules (plus `cepheus-modules.load`) into the boot ramdisk
  `/lib/modules`, appends them in dependency order to `modules.load`, then
  replaces the kernel and DTB in the existing boot image in place (preserving
  the ROM ramdisk and boot command line).  It also appends `console=ttyGS0`
  via `patch_cmdline` so the built-in USB serial gadget (`g_serial`, CDC ACM)
  exposes kernel logs on the PC (`/dev/ttyACM*`).
- Two flashable zips are produced by the workflow:
  - `cepheus-AnyKernel3-<KVER>.zip` — hardware modules only, no BakaSU.
  - `cepheus-AnyKernel3-<KVER>-bakasu.zip` — same package plus `kernelsu.ko`
    in the ramdisk overlay.
- Both zips carry `lkmloader` (original freestanding C static aarch64 in
  `packaging/lkmloader/`).  `anykernel.sh` saves `/init` as `/init.real` and
  installs `lkmloader` as `/init` (idempotent).  Before handing off,
  `lkmloader` creates `/dev/block/by-name/*` symlinks from `/sys/class/block`
  uevents and waits for `PARTNAME=system` (ACK 7.3 UFS probe can finish only
  ~100 ms before `/init`, otherwise first-stage mount fails).  In the
  `-bakasu` zip it also mounts `/proc`, rewrites `kernelsu.ko`'s `SHN_UNDEF`
  symbols from `/proc/kallsyms` to `SHN_ABS` + runtime address, calls
  `init_module` with `/ksu_config` + `block_modules=`, then unmounts `/proc`
  and `execve`s `/init.real`.  Every failure is logged to `/dev/kmsg` and
  still hands off to the real init.  `kernelsu.ko` is never registered in
  `modules.load` (plain insmod cannot resolve its non-exported symbols).
  See `memory/discoveries/bakasu-lkm-loader.md` and
  `memory/discoveries/ack73-early-hang-ramoops.md`.
- Optional upstream tools not used on this legacy boot-only target
  (`fec`, `httools_static`, `lptools_static`, `magiskpolicy`,
  `snapshotupdater_static`) are intentionally not bundled.

Binary provenance for GPL compliance:

- `tools/magiskboot`: from Magisk (topjohnwu/Magisk), GPL-3.0; see
  `LICENSE.magisk` and <https://github.com/topjohnwu/Magisk>.
- `tools/busybox`: from AnyKernel3's bundled BusyBox build, GPL-2.0; see
  `LICENSE.busybox` and <https://busybox.net>.
- AnyKernel3 scripts/template: BSD-3-Clause, see `LICENSE`.

The zip includes `LICENSE`, `LICENSE.magisk` and `LICENSE.busybox`.
