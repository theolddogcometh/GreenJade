/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Freestanding entry for unmodified r8169 linked as a userspace ELF.
 * GPL r8169 sources are not in this file. Not a .ko. Dual DoD B OPEN.
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#include <gj/string.h>
#include <linux/delay.h>
#include <linux/module.h>
#include <linux/netdevice.h>
#include <udx/host.h>
#include <udx/netdev.h>
#include <udx/udx.h>

#define GJ_HEAP_CB (16u * 1024u * 1024u)

struct gj_hdr {
    u32 cb;
    u32 fUsed;
    u32 u32Pad0;
    u32 u32Pad1;
};

static u8 g_aHeap[GJ_HEAP_CB] __attribute__((aligned(16)));
static u32 g_u32HeapUsed;

void *
malloc(size_t cb)
{
    u8 *p;
    u8 *pEnd;
    u32 u32Need;

    if (cb == 0) {
        cb = 1;
    }
    if (cb > 0x7fffffffu) {
        return NULL;
    }
    u32Need = ((u32)cb + 15u) & ~15u;
    p = g_aHeap;
    pEnd = g_aHeap + g_u32HeapUsed;
    while (p + sizeof(struct gj_hdr) <= pEnd) {
        struct gj_hdr *pHdr;

        pHdr = (struct gj_hdr *)p;
        if (pHdr->fUsed == 0 && pHdr->cb >= u32Need) {
            pHdr->fUsed = 1;
            return (void *)(pHdr + 1);
        }
        p += sizeof(struct gj_hdr) + pHdr->cb;
    }
    if (g_u32HeapUsed + sizeof(struct gj_hdr) + u32Need > GJ_HEAP_CB) {
        return NULL;
    }
    {
        struct gj_hdr *pHdr;

        pHdr = (struct gj_hdr *)(g_aHeap + g_u32HeapUsed);
        pHdr->cb = u32Need;
        pHdr->fUsed = 1;
        pHdr->u32Pad0 = 0;
        pHdr->u32Pad1 = 0;
        g_u32HeapUsed += (u32)sizeof(struct gj_hdr) + u32Need;
        return (void *)(pHdr + 1);
    }
}

void *
calloc(size_t n, size_t cb)
{
    void *p;
    size_t cbAll;

    if (n != 0 && cb > ((size_t)-1) / n) {
        return NULL;
    }
    cbAll = n * cb;
    p = malloc(cbAll);
    if (p != NULL && cbAll != 0) {
        gj_memset(p, 0, cbAll);
    }
    return p;
}

void
free(void *p)
{
    struct gj_hdr *pHdr;

    if (p == NULL) {
        return;
    }
    pHdr = ((struct gj_hdr *)p) - 1;
    pHdr->fUsed = 0;
}

void *
memcpy(void *pDst, const void *pSrc, size_t cb)
{
    return gj_memcpy(pDst, pSrc, cb);
}

void *
memset(void *pDst, int nCh, size_t cb)
{
    return gj_memset(pDst, nCh, cb);
}

int
snprintf(char *szBuf, size_t cb, const char *szFmt, ...)
{
    va_list ap;
    size_t n;

    va_start(ap, szFmt);
    n = gj_vsnprintf(szBuf, cb, szFmt, ap);
    va_end(ap);
    return (int)n;
}

void
r8169_udx_c_entry(void)
{
    udx_status_t stBind;
    int nMod;
    unsigned nSpin;

    nSpin = 0;
    udx_printk("linux: r8169: live elf Dual_DoD_B=OPEN\n");
    if (udx_init() != UDX_OK) {
        udx_printk("linux: r8169: udx_init FAIL\n");
    } else {
        nMod = udx_linux_module_init_run();
        if (nMod != 0) {
            udx_printk("linux: r8169: module_init FAIL %d\n", nMod);
        } else {
            stBind = udx_host_bind_by_id(0x10ecu, 0x8168u, NULL);
            udx_printk("linux: r8169: bind 10ec:8168 st=%d probe st=%d "
                       "Dual_DoD_B=OPEN\n",
                       (int)stBind, udx_pci_last_probe_st());
            if (stBind == UDX_OK && udx_pci_last_probe_st() == 0) {
                long nReady;

                nReady = udx_netdev_ready(1);
                if (nReady < 0) {
                    udx_printk("linux: r8169: ready FAIL %ld\n", (long)nReady);
                } else {
                    extern u8 udx_linux_physt_slot0(void);
                    u8 u8Physt;

                    u8Physt = udx_linux_physt_slot0();
                    udx_printk("linux: r8169: physt=0x%02x Dual_DoD_B=OPEN\n",
                               (unsigned)u8Physt);
                    udx_printk("linux: r8169: ready=1 Dual_DoD_B=OPEN\n");
                }
            }
        }
    }
    for (;;) {
        extern u8 udx_linux_physt_slot0(void);
        u8 u8Physt;
        struct {
            int64_t i64Sec;
            int64_t i64Nsec;
        } tsSleep;
        long i64Sl;

        u8Physt = udx_linux_physt_slot0();
        if ((u8Physt & 0x02u) == 0u) {
            udx_linux_link_poll();
            if ((nSpin++ & 0xffffu) == 0u) {
                udx_printk("linux: r8169: physt=0x%02x spin Dual_DoD_B=OPEN\n",
                           (unsigned)u8Physt);
            }
        } else {
            udx_linux_napi_poll();
        }
        /*
         * One poll, then block. A tight loop here was the user
         * core at 100% host CPU. 10 ms matches GJ_TIMER_HZ.
         * Dual DoD B OPEN.
         */
        tsSleep.i64Sec = 0;
        tsSleep.i64Nsec = 10000000;
        __asm__ volatile ("syscall"
                          : "=a"(i64Sl)
                          : "a"(35), "D"(&tsSleep), "S"(0)
                          : "rcx", "r11", "memory");
        (void)i64Sl;
    }
}
