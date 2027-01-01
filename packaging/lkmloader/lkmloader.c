/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * lkmloader - minimal first-stage init wrapper for cepheus ACK 7.3.
 *
 * It also waits for UFS GPT partition scanning to complete (PARTNAME=system
 * in /sys/class/block) before exec'ing the real init, because ACK 7.3's UFS
 * link startup can finish only ~100 ms before /init and Android's first-stage
 * mount races with ueventd cold boot.
 *
 * BakaSU's kernelsu.ko deliberately keeps SHN_UNDEF references to kernel
 * symbols that are not exported (EXPORT_SYMBOL) by the ACK 7.3 baseline, so a
 * plain insmod / modules.load cannot load it.  This program is an original,
 * dependency-free implementation of the loader protocol used by BakaSU's
 * userspace/ksuinit:
 *
 *   1. mount /proc and read /proc/kallsyms (with kptr_restrict saved/restored);
 *   2. parse the ELF64 .symtab of /kernelsu.ko and rewrite every SHN_UNDEF
 *      symbol entry that resolves in kallsyms to SHN_ABS + runtime address
 *      (the kernel's simplify_symbols() then skips export/CRC lookup);
 *   3. call init_module(2) with parameters built from /ksu_config and
 *      /ksu_block_modules (same defaults as BakaSU ksuinit);
 *   4. unmount /proc, replace /init with a symlink to /init.real (or
 *      /system/bin/init) and execve() the real init with the original
 *      argv/envp.
 *
 * Every failure is logged to /dev/kmsg and never blocks the hand-off to the
 * real init.  No kernel baseline changes are required; the AnyKernel3 packer
 * only swaps /init for this binary in the optional BakaSU zip.
 *
 * Freestanding C (no libc, raw aarch64 Linux syscalls), built by the GitHub
 * Actions workflow with the AOSP clang toolchain and lld.
 */

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long u64;
typedef long s64;

/* aarch64 Linux syscall numbers (asm-generic/unistd.h, verified in ack-7.3) */
#define NR_MKNODAT 33
#define NR_MKDIRAT 34
#define NR_UNLINKAT 35
#define NR_SYMLINKAT 36
#define NR_UMOUNT2 39
#define NR_MOUNT 40
#define NR_OPENAT 56
#define NR_CLOSE 57
#define NR_GETDENTS64 61
#define NR_LSEEK 62
#define NR_READ 63
#define NR_WRITE 64
#define NR_INIT_MODULE 105
#define NR_EXIT_GROUP 94
#define NR_NANOSLEEP 101
#define NR_REBOOT 142
#define NR_SCHED_YIELD 124
#define NR_MUNMAP 215
#define NR_EXECVE 221
#define NR_MMAP 222

#define AT_FDCWD (-100L)
#define O_RDONLY 0
#define O_WRONLY 1
#define O_NONBLOCK 00004000
#define EAGAIN 11
/* arch/arm64/include/uapi/asm/fcntl.h: O_DIRECTORY is (1 << 14) on arm64,
 * not the asm-generic (1 << 16) value. */
#define O_DIRECTORY (1 << 14)
#define SEEK_SET 0
#define SEEK_END 2
#define PROT_RW 3 /* PROT_READ | PROT_WRITE */
#define MAP_PRIVATE_ANON 0x22
#define MNT_DETACH 2
#define EINTR 4

#define S_IFCHR_MODE 0020000
#define DEVMEM_KMSG 0x10b /* makedev(1, 11): /dev/kmsg */

#define SHN_UNDEF 0
#define SHN_ABS 0xfff1
#define SHT_SYMTAB 2

#define MAX_UND 2048
#define NBUCK 1024
#define KALLSYMS_MAX (32L * 1024L * 1024L)
#define DEFAULT_BLOCK_MODULES \
    "vr,vklp,vklp_smaps_rollup,oplus_secure_guard,oplus_secure_guard_new,mkp"

static long g_kmsg = -1;

/* ---- raw syscall helpers ---- */

static inline long sc6(long n, long a0, long a1, long a2, long a3, long a4, long a5)
{
    register long r0 __asm__("x0") = a0;
    register long r1 __asm__("x1") = a1;
    register long r2 __asm__("x2") = a2;
    register long r3 __asm__("x3") = a3;
    register long r4 __asm__("x4") = a4;
    register long r5 __asm__("x5") = a5;
    register long r8 __asm__("x8") = n;
    __asm__ __volatile__("svc #0"
                         : "+r"(r0)
                         : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r8)
                         : "memory");
    return r0;
}

static long ksys_mknodat(long dfd, const char *path, long mode, long dev)
{
    return sc6(NR_MKNODAT, dfd, (long)path, mode, dev, 0, 0);
}

static long ksys_mkdirat(long dfd, const char *path, long mode)
{
    return sc6(NR_MKDIRAT, dfd, (long)path, mode, 0, 0, 0);
}

static long ksys_unlinkat(long dfd, const char *path, long flags)
{
    return sc6(NR_UNLINKAT, dfd, (long)path, flags, 0, 0, 0);
}

static long ksys_symlinkat(const char *oldpath, long dfd, const char *newpath)
{
    return sc6(NR_SYMLINKAT, (long)oldpath, dfd, (long)newpath, 0, 0, 0);
}

static long ksys_umount2(const char *target, long flags)
{
    return sc6(NR_UMOUNT2, (long)target, flags, 0, 0, 0, 0);
}

static long ksys_mount(const char *src, const char *target, const char *fstype, long flags, const void *data)
{
    return sc6(NR_MOUNT, (long)src, (long)target, (long)fstype, flags, (long)data, 0);
}

static long ksys_openat(long dfd, const char *path, long flags, long mode)
{
    return sc6(NR_OPENAT, dfd, (long)path, flags, mode, 0, 0);
}

static long ksys_close(long fd)
{
    return sc6(NR_CLOSE, fd, 0, 0, 0, 0, 0);
}

static long ksys_lseek(long fd, long off, long whence)
{
    return sc6(NR_LSEEK, fd, off, whence, 0, 0, 0);
}

static long ksys_read(long fd, void *buf, long len)
{
    return sc6(NR_READ, fd, (long)buf, len, 0, 0, 0);
}

static long ksys_write(long fd, const void *buf, long len)
{
    return sc6(NR_WRITE, fd, (long)buf, len, 0, 0, 0);
}

static long ksys_mmap(long addr, long len, long prot, long flags, long fd, long off)
{
    return sc6(NR_MMAP, addr, len, prot, flags, fd, off);
}

static long ksys_init_module(void *buf, long len, const char *params)
{
    return sc6(NR_INIT_MODULE, (long)buf, len, (long)params, 0, 0, 0);
}

static long ksys_execve(const char *path, char *const *argv, char *const *envp)
{
    return sc6(NR_EXECVE, (long)path, (long)argv, (long)envp, 0, 0, 0);
}

static long ksys_sched_yield(void)
{
    return sc6(NR_SCHED_YIELD, 0, 0, 0, 0, 0, 0);
}

static long ksys_getdents64(long fd, void *buf, long len)
{
    return sc6(NR_GETDENTS64, fd, (long)buf, len, 0, 0, 0);
}

static long ksys_nanosleep(long sec, long nsec)
{
    /* struct timespec on aarch64: two longs */
    long req[2] = { sec, nsec };
    return sc6(NR_NANOSLEEP, (long)req, 0, 0, 0, 0, 0);
}

static long ksys_reboot(long magic1, long magic2, long cmd, const char *arg)
{
    return sc6(NR_REBOOT, magic1, magic2, cmd, (long)arg, 0, 0);
}

#define RB_MAGIC1 0xfee1deadL
#define RB_MAGIC2 672274793L /* 0x28121969 */
#define RB_RESTART2 0xa1b2c3d4L

/* ---- tiny string/log helpers (no libc) ---- */

static long my_strlen(const char *s)
{
    long n = 0;
    while (s[n])
        n++;
    return n;
}

static int my_streq_prefix_len(const char *a, const u8 *b, long len)
{
    for (long i = 0; i < len; i++) {
        if ((u8)a[i] != b[i])
            return 0;
    }
    return a[len] == '\0';
}

static int my_streq(const char *a, const char *b)
{
    while (*a && *b) {
        if (*a != *b)
            return 0;
        a++;
        b++;
    }
    return *a == *b;
}

static int my_contains(const char *hay, const char *needle)
{
    long nlen = my_strlen(needle);
    if (!nlen)
        return 1;
    for (; *hay; hay++) {
        long i = 0;
        while (i < nlen && hay[i] == needle[i])
            i++;
        if (i == nlen)
            return 1;
    }
    return 0;
}

static char *buf_put(char *p, const char *s)
{
    while (*s)
        *p++ = *s++;
    return p;
}

static char *buf_dec(char *p, long v)
{
    char tmp[24];
    int n = 0;
    if (v < 0) {
        *p++ = '-';
        v = -v;
    }
    if (v == 0) {
        *p++ = '0';
        return p;
    }
    while (v > 0) {
        tmp[n++] = (char)('0' + (v % 10));
        v /= 10;
    }
    while (n > 0)
        *p++ = tmp[--n];
    return p;
}

static void raw_kmsg_write(const char *buf, long len)
{
    if (g_kmsg >= 0)
        ksys_write(g_kmsg, buf, len);
}

static void klog(const char *msg)
{
    char buf[256];
    char *p = buf;
    p = buf_put(p, "<6>lkmloader: ");
    p = buf_put(p, msg);
    *p++ = '\n';
    raw_kmsg_write(buf, p - buf);
}

static void klog_val(const char *msg, long val)
{
    char buf[256];
    char *p = buf;
    p = buf_put(p, "<6>lkmloader: ");
    p = buf_put(p, msg);
    p = buf_dec(p, val);
    *p++ = '\n';
    raw_kmsg_write(buf, p - buf);
}

static void klog_str(const char *prefix, const char *s)
{
    char buf[256];
    char *p = buf;
    p = buf_put(p, "<6>lkmloader: ");
    p = buf_put(p, prefix);
    long n = my_strlen(s);
    if (n > 160)
        n = 160;
    for (long i = 0; i < n; i++)
        *p++ = s[i];
    *p++ = '\n';
    raw_kmsg_write(buf, p - buf);
}

static void kmsg_setup(void)
{
    long fd = ksys_openat(AT_FDCWD, "/dev/kmsg", O_WRONLY, 0);
    if (fd < 0) {
        ksys_mkdirat(AT_FDCWD, "/dev", 0755);
        ksys_mknodat(AT_FDCWD, "/dev/kmsg", S_IFCHR_MODE | 0600, DEVMEM_KMSG);
        fd = ksys_openat(AT_FDCWD, "/dev/kmsg", O_WRONLY, 0);
    }
    if (fd < 0) {
        ksys_mknodat(AT_FDCWD, "/kmsg", S_IFCHR_MODE | 0600, DEVMEM_KMSG);
        fd = ksys_openat(AT_FDCWD, "/kmsg", O_WRONLY, 0);
    }
    g_kmsg = fd;
}

/* ---- bring-up diagnostics (cmdline: cep7diag) ---- */

static void klog_diag_line(const char *s, long n)
{
    char buf[512];
    char *p = buf;
    p = buf_put(p, "<6>lkmloader: DIAG| ");
    if (n > 440)
        n = 440;
    for (long i = 0; i < n; i++) {
        char c = s[i];
        if (c == '\r')
            continue;
        *p++ = c;
    }
    *p++ = '\n';
    raw_kmsg_write(buf, p - buf);
    /* Pace the dump: printk's ring buffer is 128 KiB and the serial console
     * drains far slower than we can enqueue records; without pacing the
     * ring wraps and the console reports "[missed ... bytes]". */
    ksys_nanosleep(0, 2000000L);
}

static void diag_dump(const char *path)
{
    char hdr[200];
    char *hp = hdr;
    hp = buf_put(hp, "=== ");
    hp = buf_put(hp, path);
    hp = buf_put(hp, " ===");
    *hp = '\0';
    klog(hdr);

    long fd = ksys_openat(AT_FDCWD, path, O_RDONLY, 0);
    if (fd < 0) {
        klog_val("  open failed errno=", -fd);
        return;
    }
    char buf[1024];
    long n = 0;
    for (;;) {
        long r = ksys_read(fd, buf + n, (long)sizeof(buf) - n - 1);
        if (r < 0) {
            if (r == -EINTR)
                continue;
            klog_val("  read errno=", -r);
            break;
        }
        if (r == 0)
            break;
        n += r;
        long start = 0;
        for (long i = 0; i < n; i++) {
            if (buf[i] == '\n') {
                klog_diag_line(buf + start, i - start);
                start = i + 1;
            }
        }
        if (start > 0) {
            long rem = n - start;
            for (long i = 0; i < rem; i++)
                buf[i] = buf[start + i];
            n = rem;
        }
        if (n > (long)sizeof(buf) - 1) {
            klog_diag_line(buf, n);
            n = 0;
        }
    }
    if (n > 0)
        klog_diag_line(buf, n);
    ksys_close(fd);
}

static void diag_dmesg(void)
{
    klog("=== dmesg ===");
    long fd = ksys_openat(AT_FDCWD, "/dev/kmsg", O_RDONLY | O_NONBLOCK, 0);
    if (fd < 0) {
        klog_val("  open /dev/kmsg ro failed errno=", -fd);
        return;
    }
    char buf[2048];
    int records = 0;
    for (;;) {
        long r = ksys_read(fd, buf, (long)sizeof(buf) - 1);
        if (r < 0) {
            if (r == -EAGAIN)
                break;
            if (r == -EINTR)
                continue;
            break;
        }
        if (r == 0)
            break;
        /* Stop once we reach our own dump records: writing DIAG lines to
         * /dev/kmsg appends new records that would otherwise be re-read in
         * an endless feedback loop (and overflow the ring buffer). */
        if (r < (long)sizeof(buf)) {
            buf[r] = '\0';
            if (my_contains(buf, "lkmloader: DIAG|") ||
                my_contains(buf, "lkmloader: ==="))
                break;
        }
        if (++records > 1500)
            break;
        long start = 0;
        for (long i = 0; i < r; i++) {
            if (buf[i] == '\n') {
                klog_diag_line(buf + start, i - start);
                start = i + 1;
            }
        }
        if (start < r)
            klog_diag_line(buf + start, r - start);
    }
    ksys_close(fd);
}

static void diag_write_sysctl(const char *path, const char *val)
{
    long fd = ksys_openat(AT_FDCWD, path, O_WRONLY, 0);
    if (fd < 0) {
        klog_val("diag: open sysctl failed errno=", -fd);
        return;
    }
    long n = my_strlen(val);
    long r = ksys_write(fd, val, n);
    if (r < 0)
        klog_val("diag: write sysctl failed errno=", -r);
    ksys_close(fd);
}

static void diag_run(void)
{
    /* /dev/kmsg writes from userspace are rate-limited to 10 per 5 s unless
     * printk_devkmsg=on; the whole dump goes through /dev/kmsg. */
    diag_write_sysctl("/proc/sys/kernel/printk_devkmsg", "on\n");
    klog("diag: begin");
    ksys_mkdirat(AT_FDCWD, "/sys", 0755);
    ksys_mount("sysfs", "/sys", "sysfs", 0, 0);
    ksys_mkdirat(AT_FDCWD, "/sys/kernel", 0755);
    ksys_mkdirat(AT_FDCWD, "/sys/kernel/debug", 0755);
    long dr = ksys_mount("debugfs", "/sys/kernel/debug", "debugfs", 0, 0);
    klog_val("diag: mount debugfs ret=", dr);
    diag_dmesg();
    diag_dump("/proc/cmdline");
    diag_dump("/proc/iomem");
    diag_dump("/proc/meminfo");
    diag_dump("/sys/kernel/debug/devices_deferred");
    diag_dump("/sys/kernel/debug/pm_genpd/pm_genpd_summary");
    diag_dump("/sys/kernel/debug/regulator/regulators_summary");
    diag_dump("/sys/kernel/debug/interconnect/interconnect_summary");
    diag_dump("/sys/kernel/debug/clk/clk_summary");
    diag_dump("/sys/kernel/debug/gpio");
    diag_dump("/proc/interrupts");
    diag_dump("/proc/uptime");
    klog("diag: done");
}

/* ---- ELF64 little-endian field access ---- */

static u16 get16(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static u32 get32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static u64 get64(const u8 *p)
{
    return (u64)get32(p) | ((u64)get32(p + 4) << 32);
}

static void put16(u8 *p, u16 v)
{
    p[0] = (u8)(v & 0xff);
    p[1] = (u8)((v >> 8) & 0xff);
}

static void put64(u8 *p, u64 v)
{
    for (int i = 0; i < 8; i++)
        p[i] = (u8)((v >> (i * 8)) & 0xff);
}

/* ---- undefined-symbol hash table (module symtab -> kallsyms) ---- */

static const char *und_name[MAX_UND];
static u64 und_off[MAX_UND];
static u64 und_addr[MAX_UND];
static u8 und_done[MAX_UND];
static long und_next[MAX_UND];
static long buckets[NBUCK];
static long und_count;

static u32 sym_hash(const char *s, long len)
{
    u32 h = 2166136261u;
    for (long i = 0; i < len; i++) {
        h ^= (u8)s[i];
        h *= 16777619u;
    }
    return h & (NBUCK - 1);
}

static int add_und_symbol(const char *name, u64 sym_offset)
{
    if (und_count >= MAX_UND)
        return -1;
    u32 h = sym_hash(name, my_strlen(name));
    long idx = und_count++;
    und_name[idx] = name;
    und_off[idx] = sym_offset;
    und_addr[idx] = 0;
    und_done[idx] = 0;
    und_next[idx] = buckets[h];
    buckets[h] = idx;
    return 0;
}

/* ---- kallsyms / file readers ---- */

static long read_regular_file(const char *path, u8 **out_buf, u64 *out_size)
{
    long fd = ksys_openat(AT_FDCWD, path, O_RDONLY, 0);
    if (fd < 0)
        return fd;
    long size = ksys_lseek(fd, 0, SEEK_END);
    if (size <= 0) {
        ksys_close(fd);
        return -1;
    }
    ksys_lseek(fd, 0, SEEK_SET);
    long mp = ksys_mmap(0, size, PROT_RW, MAP_PRIVATE_ANON, -1, 0);
    if (mp < 0) {
        ksys_close(fd);
        return mp;
    }
    long got = 0;
    while (got < size) {
        long r = ksys_read(fd, (void *)(mp + got), size - got);
        if (r < 0) {
            if (r == -EINTR)
                continue;
            ksys_close(fd);
            return r;
        }
        if (r == 0)
            break;
        got += r;
    }
    ksys_close(fd);
    *out_buf = (u8 *)mp;
    *out_size = (u64)got;
    return 0;
}

static long read_small_file(const char *path, char *buf, long cap)
{
    long fd = ksys_openat(AT_FDCWD, path, O_RDONLY, 0);
    if (fd < 0)
        return fd;
    long n = 0;
    while (n < cap - 1) {
        long r = ksys_read(fd, buf + n, cap - 1 - n);
        if (r < 0) {
            if (r == -EINTR)
                continue;
            ksys_close(fd);
            return r;
        }
        if (r == 0)
            break;
        n += r;
    }
    ksys_close(fd);
    buf[n] = '\0';
    return n;
}

static long read_kallsyms(u8 **out_buf, long *out_size)
{
    long fd = ksys_openat(AT_FDCWD, "/proc/kallsyms", O_RDONLY, 0);
    if (fd < 0)
        return fd;
    long mp = ksys_mmap(0, KALLSYMS_MAX, PROT_RW, MAP_PRIVATE_ANON, -1, 0);
    if (mp < 0) {
        ksys_close(fd);
        return mp;
    }
    long total = 0;
    while (total < KALLSYMS_MAX) {
        long r = ksys_read(fd, (void *)(mp + total), KALLSYMS_MAX - total);
        if (r < 0) {
            if (r == -EINTR)
                continue;
            ksys_close(fd);
            return r;
        }
        if (r == 0)
            break;
        total += r;
    }
    ksys_close(fd);
    *out_buf = (u8 *)mp;
    *out_size = total;
    return 0;
}

/* Resolve all pending undefined symbols against a /proc/kallsyms snapshot. */
static long scan_kallsyms(const u8 *ks, long ks_size)
{
    long resolved = 0;
    long p = 0;

    while (p < ks_size && resolved < und_count) {
        long ls = p;
        while (p < ks_size && ks[p] != '\n')
            p++;
        long le = p;
        if (p < ks_size)
            p++;

        /* token 1: hex address */
        long q = ls;
        u64 addr = 0;
        long ndig = 0;
        while (q < le) {
            u8 c = ks[q];
            u8 v;
            if (c >= '0' && c <= '9')
                v = (u8)(c - '0');
            else if (c >= 'a' && c <= 'f')
                v = (u8)(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F')
                v = (u8)(c - 'A' + 10);
            else
                break;
            addr = (addr << 4) | v;
            q++;
            ndig++;
        }
        if (ndig == 0)
            continue;

        /* token 2: single type char */
        while (q < le && (ks[q] == ' ' || ks[q] == '\t'))
            q++;
        if (q >= le)
            continue;
        q++;
        while (q < le && (ks[q] == ' ' || ks[q] == '\t'))
            q++;
        if (q >= le)
            continue;

        /* token 3: symbol name */
        long ns = q;
        while (q < le && ks[q] != ' ' && ks[q] != '\t')
            q++;
        long ne = q;

        /* A fourth token means a module symbol; kernel symbols come first. */
        long r = q;
        while (r < le && (ks[r] == ' ' || ks[r] == '\t'))
            r++;
        if (r < le)
            break;
        if (ne <= ns)
            continue;

        /* Same normalization as BakaSU ksuinit: cut at '$' or ".llvm." */
        long cut = ns;
        while (cut < ne) {
            if (ks[cut] == '$')
                break;
            if (cut + 6 <= ne && ks[cut] == '.' && ks[cut + 1] == 'l' && ks[cut + 2] == 'l' &&
                ks[cut + 3] == 'v' && ks[cut + 4] == 'm' && ks[cut + 5] == '.')
                break;
            cut++;
        }
        long len = cut - ns;
        if (len <= 0)
            continue;

        u32 h = sym_hash((const char *)(ks + ns), len);
        long idx = buckets[h];
        while (idx >= 0) {
            if (!und_done[idx] && my_streq_prefix_len(und_name[idx], ks + ns, len)) {
                und_addr[idx] = addr;
                und_done[idx] = 1;
                resolved++;
            }
            idx = und_next[idx];
        }
    }
    return resolved;
}

static int valid_block_modules(const char *s, long len)
{
    if (len > 255)
        return 0;
    if (len == 0)
        return 1;
    long seg = 0;
    for (long i = 0; i < len; i++) {
        char c = s[i];
        if (c == ',') {
            if (seg == 0)
                return 0;
            seg = 0;
            continue;
        }
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
              c == '-'))
            return 0;
        seg++;
    }
    return seg > 0;
}

/* ---- module loading ---- */

static void build_module_params(char *params, long cap)
{
    long plen = 0;
    char tmp[192];
    long cfg = read_small_file("/ksu_config", tmp, (long)sizeof(tmp));
    if (cfg > 0) {
        if (cfg > cap - 300)
            cfg = cap - 300;
        for (long i = 0; i < cfg; i++)
            params[plen++] = tmp[i];
        char last = params[plen - 1];
        if (!(last == ' ' || last == '\t' || last == '\n' || last == '\r')) {
            if (plen < cap - 300)
                params[plen++] = ' ';
        }
    }

    char lbuf[260];
    long bl = read_small_file("/ksu_block_modules", lbuf, (long)sizeof(lbuf));
    const char *blocked = DEFAULT_BLOCK_MODULES;
    if (bl >= 0) {
        while (bl > 0 && (lbuf[bl - 1] == '\n' || lbuf[bl - 1] == '\r' || lbuf[bl - 1] == ' ' ||
                          lbuf[bl - 1] == '\t'))
            bl--;
        lbuf[bl] = '\0';
        if (valid_block_modules(lbuf, bl)) {
            blocked = lbuf;
        } else {
            klog("invalid /ksu_block_modules, using default");
        }
    }

    const char *prefix = "block_modules=";
    while (*prefix)
        params[plen++] = *prefix++;
    while (*blocked && plen < cap - 1)
        params[plen++] = *blocked++;
    params[plen] = '\0';
}

static void load_kernelsu(void)
{
    u8 *mbuf = 0;
    u64 msize = 0;
    long ret = read_regular_file("/kernelsu.ko", &mbuf, &msize);
    if (ret < 0) {
        klog_val("open/read /kernelsu.ko failed errno=", ret < 0 ? -ret : ret);
        return;
    }
    if (msize < 64) {
        klog("/kernelsu.ko too small");
        return;
    }
    const u8 *h = mbuf;
    if (!(h[0] == 0x7f && h[1] == 'E' && h[2] == 'L' && h[3] == 'F' && h[4] == 2 && h[5] == 1)) {
        klog("/kernelsu.ko is not a little-endian ELF64 file");
        return;
    }

    u64 e_shoff = get64(h + 40);
    u16 e_shentsize = get16(h + 58);
    u16 e_shnum = get16(h + 60);
    if (e_shoff == 0 || e_shentsize < 64 || e_shnum == 0) {
        klog("bad ELF section header table");
        return;
    }
    if (e_shoff >= msize || (u64)e_shnum * (u64)e_shentsize > msize - e_shoff) {
        klog("ELF section header table out of bounds");
        return;
    }

    u64 sym_sec = 0, sym_size = 0, sym_entsize = 24;
    u32 sym_link = 0;
    int found = 0;
    for (u16 i = 0; i < e_shnum; i++) {
        const u8 *sh = h + e_shoff + (u64)i * e_shentsize;
        if (get32(sh + 4) == SHT_SYMTAB) {
            sym_sec = get64(sh + 24);
            sym_size = get64(sh + 32);
            sym_link = get32(sh + 40);
            u64 ent = get64(sh + 56);
            if (ent >= 24)
                sym_entsize = ent;
            found = 1;
            break;
        }
    }
    if (!found) {
        klog("no SHT_SYMTAB section (stripped module?)");
        return;
    }
    if (sym_link >= e_shnum || sym_sec >= msize || sym_size > msize - sym_sec) {
        klog("bad symtab bounds");
        return;
    }
    const u8 *lsh = h + e_shoff + (u64)sym_link * e_shentsize;
    u64 str_sec = get64(lsh + 24);
    u64 str_size = get64(lsh + 32);
    if (str_sec >= msize || str_size > msize - str_sec) {
        klog("bad strtab bounds");
        return;
    }

    for (long i = 0; i < NBUCK; i++)
        buckets[i] = -1;
    und_count = 0;

    u64 nsyms = sym_size / sym_entsize;
    for (u64 i = 1; i < nsyms; i++) {
        const u8 *s = h + sym_sec + i * sym_entsize;
        if (get16(s + 6) != SHN_UNDEF)
            continue;
        u32 st_name = get32(s);
        if (st_name == 0 || (u64)st_name >= str_size)
            continue;
        const char *name = (const char *)(h + str_sec + st_name);
        if (!name[0])
            continue;
        if (add_und_symbol(name, sym_sec + i * sym_entsize) < 0) {
            klog("too many undefined symbols");
            break;
        }
    }
    klog_val("kernelsu.ko undefined symbols=", und_count);

    if (und_count > 0) {
        char kptr_old[20];
        long kptr_len = read_small_file("/proc/sys/kernel/kptr_restrict", kptr_old, (long)sizeof(kptr_old));
        int kptr_changed = 0;
        if (kptr_len >= 0) {
            long fd = ksys_openat(AT_FDCWD, "/proc/sys/kernel/kptr_restrict", O_WRONLY, 0);
            if (fd >= 0) {
                if (ksys_write(fd, "1\n", 2) == 2)
                    kptr_changed = 1;
                ksys_close(fd);
            }
        }
        if (!kptr_changed) {
            /* Without readable kallsyms addresses, binding symbols to 0
             * would crash the kernel; skip loading and hand off to init.
             */
            klog("cannot prepare kptr_restrict; skipping module load");
            return;
        }

        u8 *ks = 0;
        long ks_size = 0;
        ret = read_kallsyms(&ks, &ks_size);
        if (ret < 0) {
            klog_val("cannot read /proc/kallsyms errno=", -ret);
        } else {
            long resolved = scan_kallsyms(ks, ks_size);
            klog_val("kallsyms bytes=", ks_size > 0 ? ks_size : 0);
            klog_val("symbols bound to kallsyms=", resolved);
            long unresolved = und_count - resolved;
            if (unresolved > 0) {
                klog_val("unresolved undefined symbols=", unresolved);
                long logged = 0;
                for (long i = 0; i < und_count && logged < 4; i++) {
                    if (!und_done[i]) {
                        klog_str("  not in kallsyms: ", und_name[i]);
                        logged++;
                    }
                }
            }
            for (long i = 0; i < und_count; i++) {
                if (!und_done[i])
                    continue;
                u8 *s = mbuf + und_off[i];
                put16(s + 6, (u16)SHN_ABS);
                put64(s + 8, und_addr[i]);
            }
        }

        if (kptr_changed) {
            long fd = ksys_openat(AT_FDCWD, "/proc/sys/kernel/kptr_restrict", O_WRONLY, 0);
            if (fd >= 0) {
                ksys_write(fd, kptr_old, kptr_len);
                ksys_close(fd);
            }
        }
    }

    /* If kptr_restrict preparation failed above, load_kernelsu returned
     * early; reaching here means either there were no undefined symbols or
     * they were resolved (or kallsyms read failed, in which case the kernel
     * will simply report unknown symbols).
     */
    char params[512];
    build_module_params(params, (long)sizeof(params));
    ret = ksys_init_module(mbuf, (long)msize, params);
    if (ret < 0)
        klog_val("init_module failed errno=", -ret);
    else
        klog("kernelsu.ko loaded");
}

/* ---- wait for UFS GPT partition scan before first-stage init ---- */

struct linux_dirent64 {
    u64 d_ino;
    s64 d_off;
    u16 d_reclen;
    u8 d_type;
    char d_name[];
};

static u8 g_dent_buf[8192];
static u8 g_uevent[1024];
static char g_path[256];

/* Extract "KEY=value" from a NUL-terminated uevent buffer; returns pointer to
 * value (NUL-terminated in place) or 0. */
static char *uevent_value(char *buf, const char *key)
{
    long klen = my_strlen(key);
    for (char *p = buf; *p; ) {
        char *e = p;
        while (*e && *e != '\n')
            e++;
        if (*e == '\n')
            *e = '\0';
        if (my_strlen(p) >= klen + 1) {
            int match = 1;
            for (long i = 0; i < klen; i++) {
                if (p[i] != key[i]) {
                    match = 0;
                    break;
                }
            }
            if (match && p[klen] == '=')
                return p + klen + 1;
        }
        p = e + 1;
    }
    return 0;
}

/*
 * On cepheus with ACK 7.3, UFS link startup can finish only ~100 ms before
 * the kernel invokes /init.  Android's first-stage init starts ueventd cold
 * boot (which mounts tmpfs on /dev) and then immediately calls
 * realpath("/dev/block/by-name/system"); if the last GPT partitions have not
 * been scanned yet, init aborts with "Failed to create devices required for
 * first stage mount" and reboots to recovery.  Because ueventd mounts /dev
 * itself, pre-creating symlinks here would be wiped; instead mount sysfs and
 * wait until PARTNAME=system appears in /sys/class/block, then unmount sysfs
 * and hand off so ueventd's cold boot sees every partition at once.
 */
static void wait_for_ufs_partitions(void)
{
    ksys_mkdirat(AT_FDCWD, "/sys", 0755);
    long smret = ksys_mount("sysfs", "/sys", "sysfs", 0, 0);
    if (smret < 0) {
        klog_val("mount sysfs failed errno=", -smret);
        return;
    }

    int found_system = 0;
    for (int round = 0; round < 150 && !found_system; round++) {
        long dfd = ksys_openat(AT_FDCWD, "/sys/class/block",
                               O_RDONLY | O_DIRECTORY, 0);
        if (dfd < 0) {
            if (round == 0 || round == 50)
                klog_val("open /sys/class/block failed errno=", -dfd);
        } else {
            int entries = 0, shown = 0;
            for (;;) {
                long n = ksys_getdents64(dfd, g_dent_buf, (long)sizeof(g_dent_buf));
                if (n <= 0) {
                    if (round == 0)
                        klog_val("getdents64 /sys/class/block ret=", n);
                    break;
                }
                for (long off = 0; off < n; ) {
                    struct linux_dirent64 *d =
                        (struct linux_dirent64 *)(g_dent_buf + off);
                    off += d->d_reclen;
                    const char *name = d->d_name;
                    if (name[0] == '.' &&
                        (name[1] == '\0' || (name[1] == '.' && name[2] == '\0')))
                        continue;
                    entries++;
                    char *p = g_path, *end = g_path + sizeof(g_path) - 32;
                    p = buf_put(p, "/sys/class/block/");
                    for (const char *s = name; *s && p < end; )
                        *p++ = *s++;
                    p = buf_put(p, "/uevent");
                    *p = '\0';

                    long ufd = ksys_openat(AT_FDCWD, g_path, O_RDONLY, 0);
                    if (ufd < 0)
                        continue;
                    long ulen = ksys_read(ufd, g_uevent, (long)sizeof(g_uevent) - 1);
                    ksys_close(ufd);
                    if (ulen <= 0)
                        continue;
                    g_uevent[ulen] = '\0';
                    char *part = uevent_value((char *)g_uevent, "PARTNAME");
                    if (part && round == 0 && shown < 8) {
                        klog_str("  PARTNAME=", part);
                        shown++;
                    }
                    if (part && my_streq(part, "system")) {
                        found_system = 1;
                        break;
                    }
                }
                if (found_system || n < (long)sizeof(g_dent_buf))
                    break;
            }
            if (round == 0)
                klog_val("/sys/class/block entries=", entries);
            ksys_close(dfd);
            if (found_system) {
                klog("UFS system partition ready");
                break;
            }
        }
        ksys_nanosleep(0, 100000000L);
    }
    if (!found_system)
        klog("UFS system partition wait timed out");
    ksys_umount2("/sys", MNT_DETACH);
}

/* ---- hand-off to the real first-stage init ---- */

static void handoff(char *const *argv, char *const *envp)
{
    const char *target = "/system/bin/init";
    long fd = ksys_openat(AT_FDCWD, "/init.real", O_RDONLY, 0);
    if (fd >= 0) {
        ksys_close(fd);
        target = "/init.real";
    }
    klog_str("hand-off to ", target);

    ksys_unlinkat(AT_FDCWD, "/init", 0);
    long s = ksys_symlinkat(target, AT_FDCWD, "/init");
    long er = -1;
    if (s < 0) {
        /* Never exec /init if the symlink could not be installed: that path
         * may still be this loader (or a stale file).  Exec target directly.
         */
        klog_val("symlink /init failed errno=", -s);
    } else {
        er = ksys_execve("/init", argv, envp);
    }
    if (er < 0) {
        long er2 = ksys_execve(target, argv, envp);
        klog_val("exec real init failed errno=", er2 < 0 ? -er2 : -er);
    }
    for (;;)
        ksys_sched_yield();
}

void lkmloader_main(const u64 *sp)
{
    long argc = (long)sp[0];
    char **argv = (char **)(sp + 1);
    char **envp = argv + argc + 1;

    kmsg_setup();
    klog("start");

    /* Mount /proc and read cmdline before touching UFS so that the early
     * diagnostic hooks (cep7diag / cep7panic / cep7fastboot) always run. */
    ksys_mkdirat(AT_FDCWD, "/proc", 0755);
    long mret = ksys_mount("proc", "/proc", "proc", 0, 0);
    int proc_mounted = (mret == 0);
    if (!proc_mounted)
        klog_val("mount /proc failed errno=", -mret);

    static char g_cmdline[1024];
    long cl = read_small_file("/proc/cmdline", g_cmdline, (long)sizeof(g_cmdline));
    klog_val("cmdline bytes=", cl);
    if (cl > 0 && my_contains(g_cmdline, "cep7diag")) {
        diag_run();
        klog("diag: complete");
        if (my_contains(g_cmdline, "cep7panic")) {
            klog("diag: triggering sysrq crash");
            long sfd = ksys_openat(AT_FDCWD, "/proc/sysrq-trigger", O_WRONLY, 0);
            if (sfd >= 0) {
                ksys_write(sfd, "c", 1);
                ksys_close(sfd);
            } else {
                klog_val("open sysrq-trigger failed errno=", -sfd);
            }
        }
        if (my_contains(g_cmdline, "cep7fastboot")) {
            klog("diag: requesting reboot to bootloader");
            long rr = ksys_reboot(RB_MAGIC1, RB_MAGIC2, RB_RESTART2,
                                  "bootloader");
            klog_val("reboot syscall returned errno=", -rr);
        }
        klog("cep7diag: idling");
        for (;;)
            ksys_nanosleep(1, 0);
    }

    if (cl > 0 && my_contains(g_cmdline, "cep7panic")) {
        klog("cep7panic: triggering sysrq crash");
        long sfd = ksys_openat(AT_FDCWD, "/proc/sysrq-trigger", O_WRONLY, 0);
        if (sfd >= 0) {
            ksys_write(sfd, "c", 1);
            ksys_close(sfd);
        } else {
            klog_val("open sysrq-trigger failed errno=", -sfd);
        }
    }

    wait_for_ufs_partitions();
    klog("ufs wait returned");

    if (cl > 0 && my_contains(g_cmdline, "cep7_hold")) {
        klog("cep7_hold: skipping handoff and idling");
        for (;;)
            ksys_nanosleep(0, 500000000L);
    }

    load_kernelsu();

    if (proc_mounted)
        ksys_umount2("/proc", MNT_DETACH);

    handoff(argv, envp);
}

/* Compiler may still emit calls to these despite -fno-builtin. */
void *memcpy(void *dst, const void *src, unsigned long n)
{
    u8 *d = dst;
    const u8 *s = src;
    while (n--)
        *d++ = *s++;
    return dst;
}

void *memset(void *dst, int c, unsigned long n)
{
    u8 *d = dst;
    while (n--)
        *d++ = (u8)c;
    return dst;
}

__asm__(".global _start\n"
        ".type _start, %function\n"
        "_start:\n"
        "mov x0, sp\n"
        "bl lkmloader_main\n"
        "mov x0, #1\n"
        "mov x8, #94\n"
        "svc #0\n");
