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
- BakaSU LKM (`third_party/bakasu/kernelsu.ko`) is intentionally **not**
  injected into the ramdisk / `modules.load`: it keeps unresolved non-exported
  symbols, which must be patched by the KernelSU LKM loader
  (`ksuinit`/`lkmloader`) via `/proc/kallsyms` before load; plain first-stage
  init `insmod` cannot load it.  The workflow still builds it (with
  `KBUILD_MODPOST_WARN=1`) and ships it as a separate artifact only.  See
  `memory/discoveries/bakasu-lkm-loader.md`.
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
