# lkmloader — first-stage init wrapper for cepheus ACK 7.3

`lkmloader.c` is an original, freestanding (no libc) static aarch64 binary
built by `.github/workflows/build-gki.yml` with the AOSP prebuilt clang/lld.
It runs as `/init` in both AnyKernel3 variants (with `/init.real` holding the
ROM's original first-stage init).  It has two roles:

1. **UFS partition scan wait (both zips)**: mounts `sysfs`, polls
   `/sys/class/block/*/uevent` for `PARTNAME=system` (up to 15 s), then
   unmounts `sysfs` and hands off.  ACK 7.3's UFS link startup can finish only
   ~100 ms before `/init`, so Android's first-stage mount otherwise races with
   ueventd cold boot and aborts with `realpath failed: /dev/block/by-name/system`.
   (ueventd mounts `/dev` tmpfs itself, so pre-creating symlinks here would be
   wiped; waiting for the partitions is the correct fix.)
2. **BakaSU LKM loading (`-bakasu` zip only)**: lets `kernelsu.ko` load on the
   clean ACK 7.3 LTS baseline without exporting non-KMI symbols from the kernel.

## Why the BakaSU loader is needed

BakaSU's `kernelsu.ko` (like upstream KernelSU LKM mode) intentionally keeps
`SHN_UNDEF` references to kernel symbols that ACK 7.3 does not export
(`alloc_uid`, `avc_has_perm`, `path_umount`, `seccomp_filter_release`, ...).
A regular `insmod`/`modules.load` load can only bind exported symbols, so the
module must be pre-processed at runtime from `/proc/kallsyms`, exactly as
BakaSU's own `userspace/ksuinit` does:

1. mount `/proc`, save/restore `/proc/sys/kernel/kptr_restrict` and read
   `/proc/kallsyms`;
2. parse `/kernelsu.ko`'s ELF64 `.symtab` and rewrite every `SHN_UNDEF`
   symbol entry that matches kallsyms to `SHN_ABS` + runtime address (the
   kernel's `simplify_symbols()` then skips export and CRC lookup);
3. call `init_module(2)` with params built from `/ksu_config` and
   `/ksu_block_modules` (default `block_modules` list identical to ksuinit);
4. unmount `/proc`, replace `/init` with a symlink to `/init.real` (the
   original first-stage init saved by `anykernel.sh`) or `/system/bin/init`,
   then `execve()` it with the original argv/envp.

Any error is logged to `/dev/kmsg` with the `lkmloader:` prefix and never
blocks the hand-off to the real init. No kernel tree/baseline changes are
involved; `packaging/anykernel3/anykernel.sh` performs the `/init` swap
(idempotently) and `kernelsu.ko` is loaded only when present in the ramdisk.

## License / provenance

Original C implementation (GPL-3.0-or-later), protocol-compatible with
BakaSU's `userspace/ksuinit` at upstream commit
`07ca95c7633ef9eacdad4690c25487610b5720ef` (no code copied from it or from
the kernel). The loader is a userspace ramdisk binary outside the kernel tree.
