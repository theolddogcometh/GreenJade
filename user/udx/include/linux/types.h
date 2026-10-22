/* SPDX-License-Identifier: MIT OR Apache-2.0 */
/*
 * Types an unmodified Linux PCI net driver names. Little-endian x86_64.
 * Not a .ko loader (G-AC-1). Dual DoD A/B OPEN.
 */
#pragma once

#include <udx/types.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>

typedef u8  __u8;
typedef u16 __u16;
typedef u32 __u32;
typedef u64 __u64;
typedef s8  __s8;
typedef s16 __s16;
typedef s32 __s32;
typedef s64 __s64;

typedef u16 __le16;
typedef u32 __le32;
typedef u64 __le64;
typedef u16 __be16;
typedef u32 __be32;
typedef u64 __be64;

typedef unsigned int gfp_t;
typedef unsigned long kernel_ulong_t;
typedef u64 dma_addr_t;
typedef u64 phys_addr_t;
typedef u64 netdev_features_t;

#define __iomem
#define __force
#define __user
#define __packed __attribute__((packed))
#define __aligned(n) __attribute__((aligned(n)))
#define __must_check
#ifndef __always_inline
#define __always_inline inline __attribute__((always_inline))
#endif

#ifndef fallthrough
#define fallthrough __attribute__((fallthrough))
#endif

#define BITS_PER_LONG 64
#define BIT(nr) (1UL << (nr))
#define BIT_ULL(nr) (1ULL << (nr))
#define GENMASK(h, l) (((~0UL) - (1UL << (l)) + 1UL) & (~0UL >> (BITS_PER_LONG - 1 - (h))))
#define DECLARE_BITMAP(name, bits) \
    unsigned long name[(((bits) + BITS_PER_LONG - 1) / BITS_PER_LONG)]

#define SZ_1K  0x400u
#define SZ_2K  0x800u
#define SZ_4K  0x1000u
#define SZ_8K  0x2000u
#define SZ_16K 0x4000u
#define SZ_64K 0x10000u

#define GFP_KERNEL 0u
#define GFP_ATOMIC 0u

#define IS_ENABLED(opt) 0

#define BUILD_BUG_ON(cond) _Static_assert(!(cond), "BUILD_BUG_ON")
#define DIV_ROUND_UP(n, d) (((n) + (d) - 1) / (d))
#define DIV_ROUND_DOWN(n, d) ((n) / (d))

#define WRITE_ONCE(x, val) (*(volatile __typeof__(x) *)&(x) = (val))
#define READ_ONCE(x) (*(const volatile __typeof__(x) *)&(x))

static inline void set_bit(unsigned long nr, volatile unsigned long *addr)
{
    addr[nr / BITS_PER_LONG] |= 1UL << (nr % BITS_PER_LONG);
}
static inline void clear_bit(unsigned long nr, volatile unsigned long *addr)
{
    addr[nr / BITS_PER_LONG] &= ~(1UL << (nr % BITS_PER_LONG));
}
static inline int test_bit(unsigned long nr, const volatile unsigned long *addr)
{
    return (addr[nr / BITS_PER_LONG] & (1UL << (nr % BITS_PER_LONG))) != 0;
}
static inline int test_and_clear_bit(unsigned long nr, volatile unsigned long *addr)
{
    int old;

    old = test_bit(nr, addr);
    clear_bit(nr, addr);
    return old;
}
#define linkmode_set_bit(nr, addr) set_bit((unsigned long)(nr), (addr))
#define linkmode_clear_bit(nr, addr) clear_bit((unsigned long)(nr), (addr))
#define linkmode_test_bit(nr, addr) test_bit((unsigned long)(nr), (addr))

#define __ETHTOOL_LINK_MODE_MASK_NBITS 64
#define __ETHTOOL_DECLARE_LINK_MODE_MASK(name) \
    DECLARE_BITMAP(name, __ETHTOOL_LINK_MODE_MASK_NBITS)
#define ETHTOOL_LINK_MODE_Pause_BIT 13
#define ETHTOOL_LINK_MODE_Asym_Pause_BIT 14

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define sizeof_field(type, member) sizeof((((type *)0)->member))
#define ALIGN(x, a) (((x) + ((a) - 1)) & ~((a) - 1))
#define PTR_ALIGN(p, a) ((typeof(p))ALIGN((unsigned long)(p), (a)))

#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define clamp(v, lo, hi) (min(max((v), (lo)), (hi)))
#define min_t(t, a, b) min((t)(a), (t)(b))
#define max_t(t, a, b) max((t)(a), (t)(b))

#define likely(x) __builtin_expect(!!(x), 1)
#define unlikely(x) __builtin_expect(!!(x), 0)

#define container_of(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))

#define IS_ERR_VALUE(x) ((unsigned long)(void *)(x) >= (unsigned long)-4095)
#define IS_ERR(ptr) IS_ERR_VALUE(ptr)
#define PTR_ERR(ptr) ((long)(void *)(ptr))
#define ERR_PTR(err) ((void *)(long)(err))
#define IS_ERR_OR_NULL(ptr) (!(ptr) || IS_ERR(ptr))

#define E2BIG      7
#define EAGAIN     11
#define ENOMEM     12
#define EBUSY      16
#define EEXIST     17
#define ENODEV     19
#define EINVAL     22
#define ERANGE     34
#define ENOSYS     38
#define EOVERFLOW  75
#define EOPNOTSUPP 95
#define ETIMEDOUT  110
#define ENOENT     2
#define EIO        5
#define ELNRNG     35
#define EUNATCH    49

#ifndef UINT_MAX
#define UINT_MAX (~0u)
#endif
#define lower_32_bits(n) ((u32)(n))
#define upper_32_bits(n) ((u32)(((u64)(n) >> 16) >> 16))
#define ffs __builtin_ffs

static inline int gj_warn_on(int cond) { return cond; }
#define WARN_ON(cond) gj_warn_on(!!(cond))
#define WARN_ON_ONCE(cond) gj_warn_on(!!(cond))
#define WARN(cond, fmt, ...) gj_warn_on(!!(cond))
#define WARN_ONCE(cond, fmt, ...) gj_warn_on(!!(cond))

#define kfree(p) free(p)
#define kzalloc(sz, gfp) calloc(1, (sz))
#define kmalloc(sz, gfp) malloc(sz)
#include <stdlib.h>

#define cpu_to_le16(x) ((__le16)(u16)(x))
#define cpu_to_le32(x) ((__le32)(u32)(x))
#define cpu_to_le64(x) ((__le64)(u64)(x))
#define le16_to_cpu(x) ((u16)(x))
#define le32_to_cpu(x) ((u32)(x))
#define le64_to_cpu(x) ((u64)(x))
#define __cpu_to_le16 cpu_to_le16
#define __cpu_to_le32 cpu_to_le32
#define __cpu_to_le64 cpu_to_le64
#define __le16_to_cpu le16_to_cpu
#define __le32_to_cpu le32_to_cpu
#define __le64_to_cpu le64_to_cpu

#define swab16(v) ((u16)(((u16)(v) << 8) | ((u16)(v) >> 8)))
#define swab32(v) ((u32)(((u32)(v) << 24) | (((u32)(v) << 8) & 0xff0000u) | \
                         (((u32)(v) >> 8) & 0xff00u) | ((u32)(v) >> 24)))
#define htons(v) swab16(v)
#define ntohs(v) swab16(v)
#define htonl(v) swab32(v)
#define ntohl(v) swab32(v)
#define __cpu_to_be16 htons
#define __be16_to_cpu ntohs
#define __cpu_to_be32 htonl
#define __be32_to_cpu ntohl

void *memcpy(void *pDst, const void *pSrc, size_t cb);
void *memset(void *pDst, int nCh, size_t cb);
int   memcmp(const void *pA, const void *pB, size_t cb);
size_t strlen(const char *sz);
int   strcmp(const char *szA, const char *szB);
int   snprintf(char *szBuf, size_t cb, const char *szFmt, ...);
int   sprintf(char *szBuf, const char *szFmt, ...);

static inline long
strscpy(char *szDst, const char *szSrc, size_t cb)
{
    size_t i;

    if (szDst == NULL || cb == 0) {
        return -EINVAL;
    }
    if (szSrc == NULL) {
        szDst[0] = 0;
        return -EINVAL;
    }
    for (i = 0; i + 1 < cb && szSrc[i] != 0; i++) {
        szDst[i] = szSrc[i];
    }
    szDst[i] = 0;
    if (szSrc[i] != 0) {
        return -E2BIG;
    }
    return (long)i;
}

