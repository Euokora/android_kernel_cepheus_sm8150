# BakaSU (out-of-tree LKM)

Upstream: <https://github.com/Baka-SU/BakaSU> — the `kernel/` tree snapshot
(GPL-2.0-only, see `LICENSE`), pinned at commit
`07ca95c7633ef9eacdad4690c25487610b5720ef` (main, 2026-12-19).

This directory is **not** part of the ACK kernel tree (`ack-7.3/`). The ACK
tree stays a clean baseline; BakaSU is built as an external kernel module
against the kernel build output:

```sh
make -C ack-7.3 O=out ARCH=arm64 LLVM=1 \
  M="$PWD/third_party/bakasu" \
  CONFIG_KSU=m CONFIG_KSU_TRACEPOINT_HOOK=y CONFIG_KSU_MULTI_MANAGER_SUPPORT=y \
  modules
```

produces `third_party/bakasu/kernelsu.ko`, which the GitHub Actions workflow
packs into the AnyKernel3 zip under `ramdisk/lib/modules/` and registers in
`modules.load`. In-kernel Kconfig symbols (`CONFIG_KSU*`) do not exist; the
`CONFIG_KSU*` values above are make variables consumed by `Kbuild` and
`tools/ddk_compatible.mk` only. SUSFS and KPM stay disabled.
