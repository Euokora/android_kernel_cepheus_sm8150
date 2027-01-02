// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * libion shim over dma-buf heaps for the ported HyperOS 4 vendor stack.
 *
 * The ROM's /system/lib64/libion.so is the legacy ION userspace client: it
 * opens /dev/ion and talks the ION ioctl ABI.  Mainline 7.3 has no ION
 * driver (Android replaced it with dma-buf heaps), so vendor qseecomd's
 * libQSEEComAPI.so fails in ion_alloc_fd() and qseecomd exits 255 before
 * registering the RPMB/SSD listeners.
 *
 * This is a *userspace* replacement library installed as
 * /vendor/lib64/libion.so so that vendor namespace lookups resolve it
 * before the system one.  It implements the three fd-based entry points
 * libQSEEComAPI.so imports (ion_open, ion_alloc_fd, ion_close) on top of
 * /dev/dma_heap/system.
 *
 * Allocations are rounded up to the dma-buf system heap's native chunk
 * orders (4K / 64K / 1M) so that the returned dma-buf is backed by a single
 * physically contiguous chunk -- QSEECom passes the buffer physical
 * address to the TEE with the legacy register_listener ABI, which needs
 * one contiguous region.
 *
 * Freestanding: no libc, raw aarch64 Linux syscalls, built by CI with the
 * AOSP clang + lld (see .github/workflows/build-gki.yml).
 */

typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned long u64;
typedef long s64;

#define NR_IOCTL   29
#define NR_CLOSE   57
#define NR_OPENAT  56

#define AT_FDCWD   (-100L)
#define O_RDONLY   0
#define O_RDWR     2
#define O_CLOEXEC  02000000

/* _IOWR('H', 0x0, struct dma_heap_allocation_data) with 24-byte struct */
#define DMA_HEAP_IOCTL_ALLOC 0xC0184800UL

struct dma_heap_allocation_data {
	u64 len;
	u32 fd;
	u32 fd_flags;
	u64 heap_flags;
};

#define EXPORT __attribute__((visibility("default")))

static inline long sc3(long n, long a0, long a1, long a2)
{
	register long r0 __asm__("x0") = a0;
	register long r1 __asm__("x1") = a1;
	register long r2 __asm__("x2") = a2;
	register long r8 __asm__("x8") = n;
	__asm__ __volatile__("svc #0"
			     : "+r"(r0)
			     : "r"(r1), "r"(r2), "r"(r8)
			     : "memory");
	return r0;
}

static long sys_openat(long dfd, const char *path, long flags, long mode)
{
	return sc3(NR_OPENAT, dfd, (long)path, flags);
}

static long sys_ioctl(long fd, unsigned long req, void *arg)
{
	return sc3(NR_IOCTL, fd, (long)req, (long)arg);
}

static long sys_close(long fd)
{
	register long r0 __asm__("x0") = fd;
	register long r8 __asm__("x8") = NR_CLOSE;
	__asm__ __volatile__("svc #0" : "+r"(r0) : "r"(r8) : "memory");
	return r0;
}

static const char heap_path[] = "/dev/dma_heap/system";

/*
 * Round up to a single native system-heap chunk so dma_buf_map_attachment()
 * yields a one-entry sg table whose sg_dma_address is the physical base.
 */
static u64 chunk_len(u64 len)
{
	const u64 one_mb = 1UL << 20;

	if (len == 0)
		return 4096;
	if (len <= 4096)
		return 4096;
	if (len <= 65536)
		return 65536;
	if (len <= one_mb)
		return one_mb;
	return (len + one_mb - 1) & ~(one_mb - 1);
}

EXPORT int ion_open(void)
{
	long fd = sys_openat(AT_FDCWD, heap_path, O_RDWR | O_CLOEXEC, 0);

	if (fd < 0)
		return (int)fd;
	return (int)fd;
}

EXPORT int ion_close(int fd)
{
	long r = sys_close(fd);

	return r < 0 ? (int)r : 0;
}

EXPORT int ion_alloc_fd(int fd, u64 len, u64 align, unsigned int heap_mask,
			unsigned int flags, int *handle_fd)
{
	struct dma_heap_allocation_data data;
	long r;

	if (!handle_fd)
		return -22; /* -EINVAL */

	data.len = chunk_len(len);
	data.fd = 0;
	data.fd_flags = O_RDWR | O_CLOEXEC;
	data.heap_flags = 0;

	r = sys_ioctl(fd, DMA_HEAP_IOCTL_ALLOC, &data);
	if (r < 0)
		return (int)r;

	*handle_fd = (int)data.fd;
	return 0;
}

/* Legacy handle-based API: not used by libQSEEComAPI; fail cleanly. */
EXPORT int ion_alloc(int fd, u64 len, u64 align, unsigned int heap_mask,
		     unsigned int flags, void **handle)
{
	if (handle)
		*handle = 0;
	return -38; /* -ENOSYS */
}

EXPORT int ion_map(int fd, void *handle, u64 len, int prot, int flags,
		   long off, void **map, int *map_fd)
{
	if (map)
		*map = 0;
	if (map_fd)
		*map_fd = -1;
	return -38;
}

EXPORT int ion_share(int fd, void *handle, int *share_fd)
{
	if (share_fd)
		*share_fd = -1;
	return -38;
}

EXPORT int ion_import(int fd, int share_fd, void **handle)
{
	if (handle)
		*handle = 0;
	return -38;
}

EXPORT int ion_free(int fd, void *handle)
{
	return -38;
}

EXPORT int ion_sync_fd(int fd, int handle_fd)
{
	return -38;
}

EXPORT int ion_is_legacy(int fd)
{
	(void)fd;
	return 0;
}

EXPORT int ion_is_using_modular_heaps(int fd)
{
	(void)fd;
	return 0;
}

EXPORT int ion_query_heap_cnt(int fd, int *cnt)
{
	if (cnt)
		*cnt = 0;
	return 0;
}

EXPORT int ion_query_get_heaps(int fd, int cnt, void *buf)
{
	(void)fd;
	(void)cnt;
	(void)buf;
	return 0;
}
