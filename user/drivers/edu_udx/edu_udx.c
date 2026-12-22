/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Per-device DMA window test for the QEMU "edu" PCI device (1234:11e8).
 * Loaded as a boot module under QEMU only. It checks that the device reaches
 * memory this driver was granted and nothing else, and that the driver-only
 * syscalls are closed to a process without the driver capability.
 */
#include <stddef.h>
#include <stdint.h>

#define NR_FORK      57
#define NR_EXIT_GRP  231
#define NR_PLATFORM  481
#define NR_DDI       483
#define NR_YIELD     484
#define NR_DEBUG_LOG 486

#define PLAT_IOMMU_GRANT   5
#define PLAT_VIRT_TO_PHYS  6
#define PLAT_PHYS_READ32   10

#define DDI_SCAN          1
#define DDI_GET           2
#define DDI_OPEN          3
#define DDI_MAP_BAR       4
#define DDI_DMA_NOTE      6
#define DDI_DMA_BUF_ALLOC 10
#define DDI_DMA_BUF_FREE  11
#define DDI_CFG_WRITE     16

#define ERR_PERM (-4L)

#define EDU_REG_ID   0x00
#define EDU_REG_SRC  0x80
#define EDU_REG_DST  0x88
#define EDU_REG_CNT  0x90
#define EDU_REG_CMD  0x98
#define EDU_CMD_RUN  1u
#define EDU_CMD_OUT  2u /* device buffer -> memory */
#define EDU_BUF      0x40000ull
#define XFER         256u
#define KERNEL_PA    0x100000ul

struct dev_info {
    uint8_t  bus, slot, func, pad;
    uint16_t vend, dev;
    uint32_t cls;
    uint64_t bar[12];
};

static uint8_t g_aA[4096] __attribute__((aligned(4096)));
static uint8_t g_aB[4096] __attribute__((aligned(4096)));
static uint8_t g_aC[4096] __attribute__((aligned(4096)));
static volatile uint8_t *g_pRegs;
static unsigned g_cFail;

static long
sys4(long nr, long a, long b, long c, long d)
{
    register long r10 __asm__("r10") = d;
    long ret;

    __asm__ volatile("syscall"
                     : "=a"(ret)
                     : "a"(nr), "D"(a), "S"(b), "d"(c), "r"(r10)
                     : "rcx", "r11", "memory");
    return ret;
}

static void
say(const char *pMsg)
{
    size_t n = 0;

    while (pMsg[n] != '\0') {
        n++;
    }
    (void)sys4(NR_DEBUG_LOG, (long)pMsg, (long)n, 0, 0);
}

static void
check(const char *pName, int fOk)
{
    char szLine[96];
    size_t o = 0;
    const char *aPart[3];
    unsigned i;

    aPart[0] = "edu_udx: ";
    aPart[1] = pName;
    aPart[2] = fOk ? " PASS\n" : " FAIL\n";
    for (i = 0; i < 3u; i++) {
        const char *p = aPart[i];

        while (*p != '\0' && o + 1 < sizeof(szLine)) {
            szLine[o++] = *p++;
        }
    }
    szLine[o] = '\0';
    say(szLine);
    if (!fOk) {
        g_cFail++;
    }
}

static void
fill(uint8_t *p, uint8_t v)
{
    unsigned i;

    for (i = 0; i < XFER; i++) {
        ((volatile uint8_t *)p)[i] = v;
    }
}

static int
all(const uint8_t *p, uint8_t v)
{
    unsigned i;

    for (i = 0; i < XFER; i++) {
        if (((const volatile uint8_t *)p)[i] != v) {
            return 0;
        }
    }
    return 1;
}

/*
 * After a refused device read the next write-out carries the buffer's old
 * A pattern or, on QEMU, zeros. Anything else reached memory it must not.
 */
static int
blocked(const uint8_t *p)
{
    return all(p, 0xa1) || all(p, 0x00);
}

static void
reg_write64(unsigned uOff, uint64_t v)
{
    *(volatile uint64_t *)(g_pRegs + uOff) = v;
}

/* One transfer; the device completes it about 100 ms later. */
static int
dma(uint64_t u64Src, uint64_t u64Dst, unsigned uCmd)
{
    unsigned long i;

    reg_write64(EDU_REG_SRC, u64Src);
    reg_write64(EDU_REG_DST, u64Dst);
    reg_write64(EDU_REG_CNT, XFER);
    __asm__ volatile("mfence" ::: "memory");
    reg_write64(EDU_REG_CMD, uCmd | EDU_CMD_RUN);
    for (i = 0; i < 2000000ul; i++) {
        if ((*(volatile uint64_t *)(g_pRegs + EDU_REG_CMD) & EDU_CMD_RUN) ==
            0u) {
            __asm__ volatile("mfence" ::: "memory");
            return 0;
        }
        (void)sys4(NR_YIELD, 0, 0, 0, 0);
    }
    say("edu_udx: dma timeout\n");
    return -1;
}

static int
to_dev(uint64_t u64Pa)
{
    return dma(u64Pa, EDU_BUF, 0u);
}

static int
from_dev(uint64_t u64Pa)
{
    return dma(EDU_BUF, u64Pa, EDU_CMD_OUT);
}

static uint64_t
phys(const void *p)
{
    long pa = sys4(NR_PLATFORM, PLAT_VIRT_TO_PHYS, (long)p, 0, 0);

    return pa > 0 ? (uint64_t)pa : 0u;
}

static long
grant(uint32_t u32Bdf, uint64_t u64Pa)
{
    long ret = sys4(NR_PLATFORM, PLAT_IOMMU_GRANT, (long)u32Bdf, (long)u64Pa,
                    4096);

    /* Success returns the window count. */
    return ret < 0 ? ret : 0;
}

static void
run(void)
{
    struct dev_info info;
    long c, h = 0, va, pa;
    long i;
    uint32_t bdf = 0;
    uint64_t paA, paB, paC, paBuf;

    c = sys4(NR_DDI, DDI_SCAN, 0, 0, 0);
    for (i = 0; i < c; i++) {
        if (sys4(NR_DDI, DDI_GET, i, (long)&info, 0) < 0) {
            continue;
        }
        if (info.vend == 0x1234u && info.dev == 0x11e8u) {
            h = sys4(NR_DDI, DDI_OPEN, i, 0, 0);
            bdf = ((uint32_t)info.bus << 16) | ((uint32_t)info.slot << 8) |
                  info.func;
            break;
        }
    }
    if (h <= 0) {
        say("edu_udx: no edu device SKIP\n");
        return;
    }
    va = sys4(NR_DDI, DDI_MAP_BAR, h, 0, 0);
    if (va <= 0) {
        check("map_bar", 0);
        return;
    }
    g_pRegs = (volatile uint8_t *)va;
    check("bar_id",
          (*(volatile uint32_t *)(g_pRegs + EDU_REG_ID) & 0xffffu) == 0x00edu);
    check("cfg_write", sys4(NR_DDI, DDI_CFG_WRITE, h, 4, 0x6) == 0);

    fill(g_aA, 0xa1);
    fill(g_aB, 0xb2);
    fill(g_aC, 0xc3);
    paA = phys(g_aA);
    paB = phys(g_aB);
    paC = phys(g_aC);
    check("virt_to_phys", paA != 0 && paB != 0 && paC != 0);

    check("grant_own_page", grant(bdf, paA) == 0);
    fill(g_aA + 2048, 0);
    check("roundtrip", to_dev(paA) == 0 && from_dev(paA + 2048) == 0 &&
                           all(g_aA + 2048, 0xa1));

    /* B was never granted: the device buffer must not pick up its bytes. */
    fill(g_aA + 2048, 0);
    (void)to_dev(paA);
    (void)to_dev(paB);
    (void)from_dev(paA + 2048);
    check("ungranted_read_blocked", blocked(g_aA + 2048));

    (void)to_dev(paA);
    (void)from_dev(paC);
    check("ungranted_write_blocked", all(g_aC, 0xc3));

    /* Control: the same two transfers work once the pages are granted. */
    check("grant_more", grant(bdf, paB) == 0 && grant(bdf, paC) == 0);
    (void)to_dev(paB);
    (void)from_dev(paC);
    check("granted_read_write", all(g_aC, 0xb2));

    check("kernel_grant_refused", grant(bdf, KERNEL_PA) == ERR_PERM);
    check("kernel_dma_note_refused",
          sys4(NR_DDI, DDI_DMA_NOTE, h, KERNEL_PA, 4096) == ERR_PERM);
    check("kernel_phys_read_refused",
          sys4(NR_PLATFORM, PLAT_PHYS_READ32, (long)KERNEL_PA, 0, 0) ==
              ERR_PERM);
    (void)to_dev(paA);
    (void)to_dev(KERNEL_PA);
    fill(g_aA + 2048, 0);
    (void)from_dev(paA + 2048);
    check("kernel_dma_read_blocked", blocked(g_aA + 2048));

    /* DMA_BUF: usable while held, gone from the window once freed. */
    pa = sys4(NR_DDI, DDI_DMA_BUF_ALLOC, h, 1, 0);
    paBuf = pa > 0 ? (uint64_t)pa : 0u;
    check("dma_buf_alloc", paBuf != 0);
    if (paBuf != 0) {
        (void)to_dev(paB);
        (void)from_dev(paBuf);
        check("dma_buf_write",
              (uint32_t)sys4(NR_PLATFORM, PLAT_PHYS_READ32, (long)paBuf, 0,
                             0) == 0xb2b2b2b2u);
        check("dma_buf_free",
              sys4(NR_DDI, DDI_DMA_BUF_FREE, h, (long)paBuf, 1) == 0);
        (void)to_dev(paA);
        (void)to_dev(paBuf);
        fill(g_aA + 2048, 0);
        (void)from_dev(paA + 2048);
        check("freed_buf_read_blocked", blocked(g_aA + 2048));
    }

    c = sys4(NR_FORK, 0, 0, 0, 0);
    if (c == 0) {
        int fOk = sys4(NR_DDI, DDI_SCAN, 0, 0, 0) == ERR_PERM &&
                  sys4(NR_PLATFORM, PLAT_PHYS_READ32, (long)paA, 0, 0) ==
                      ERR_PERM &&
                  grant(bdf, paA) == ERR_PERM;

        check("child_without_cap_refused", fOk);
        (void)sys4(NR_EXIT_GRP, fOk ? 0 : 1, 0, 0, 0);
    }
    check("fork", c > 0);
    /* Let the child report before the parent exits. */
    for (i = 0; i < 2000; i++) {
        (void)sys4(NR_YIELD, 0, 0, 0, 0);
    }
}

void
edu_udx_c_entry(void)
{
    run();
    say(g_cFail == 0u ? "edu_udx: DONE fail=0\n" : "edu_udx: DONE fail>0\n");
    (void)sys4(NR_EXIT_GRP, 0, 0, 0, 0);
    for (;;) {
        __asm__ volatile("pause");
    }
}
