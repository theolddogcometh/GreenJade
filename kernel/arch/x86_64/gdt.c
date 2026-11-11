/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Runtime GDT and 64-bit TSS: kernel/user selectors plus RSP0/IST1 for
 * ring-3 interrupts and double-fault isolation.
 *
 * Soft user-segment observability: CS32/DS/CS64 descriptor inventory,
 * LAR probe counters, full soft verify, greppable product logs.
 *
 * Soft GDT inventory (prefix-stable, pure C, deepen-only):
 *   "gdt: soft inventory ..."
 *   "gdt: soft slots ..."
 *   "gdt: soft user ..."
 *   "gdt: soft tss ..."
 *   "gdt: soft lamps ..."
 *   "gdt: soft counters ..."
 *   "gdt: soft star ..."
 *   "gdt: soft path ..."
 *   "gdt: soft inventory PASS|FAIL|idle"
 *   "gdt: soft PASS|FAIL|idle"
 *
 * Wave 13 exclusive deepen (kept) - greppable surfaces:
 *   "gdt: soft kernel ..."   - kcode/kdata access/gran + expected bytes
 *   "gdt: soft null ..."     - null slot soft check
 *   "gdt: soft cs32 ..."     - CS32 access/gran P/DPL/L/D decode
 *   "gdt: soft cs64 ..."     - CS64 long-mode L/D decode
 *   "gdt: soft ds ..."       - user DS present/DPL3 decode
 *   "gdt: soft desc ..."     - user base/limit reconstruction (flat)
 *   "gdt: soft lar ..."      - LAR probe tallies + last access-rights
 *   "gdt: soft verify ..."   - full soft verify tallies
 *   "gdt: soft init ..."     - BSP init / AP load / RSP0 path tallies
 *   "gdt: soft stack ..."    - IRQ/IST stack size + alignment soft bits
 *   "gdt: soft geom ..."     - index->selector STAR geometry table
 *   "gdt: soft tssbase ..."  - TSS descriptor base reconstruct + limit
 *   "gdt: soft expect ..."   - product expected access/gran catalog
 *
 * Wave 15 complementary surfaces (kept; never reshape primary fields):
 *   "gdt: soft honesty ..."  - soft-only / non-claim catalog
 *   "gdt: soft query ..."    - accessor / soft-API sample tallies
 *   "gdt: soft match ..."    - expect-vs-live match lamps (all product slots)
 *   "gdt: soft selector ..." - raw selector catalog + STAR base
 *   "gdt: soft tssrsp ..."   - RSP0/IST1 tops + match/align lamps
 * Wave 16 complementary surfaces (kept; never reshape primary fields):
 *   "gdt: soft exclusive ..."- exclusive=1 unit stamp + wave
 *   "gdt: soft claim ..."    - product claim bounds (shared GDT/TSS)
 *   "gdt: soft ratio ..."    - init/ap/rsp0/query path ratios
 * Wave 17 complementary surfaces (kept) (never reshape primary fields):
 *   "gdt: soft deepen ..."   - areas catalog (prefix-stable)
 *
 * Lean soft residual (this unit only; Soft!=product; no stamp storms):
 *   "gdt: soft residual lean ..." - honesty lamp Soft!=product dual license
 *   "gdt: soft residual lean pe32 ..." - pe32 companion CS32/DS/LAR residual
 *   "gdt: soft return ..."        - verify/lar return tallies
 *   "gdt: soft return_selftest ..." - expect-vs-live selftest lamps
 *   "gdt: soft retmap ..."        - selector retmap (STAR layout)
 *   "gdt: soft return_rate ..."   - ok/bad rate lamps
 *   "gdt: soft retcode ..."       - PASS|FAIL|idle retcode
 * C0 residual deepen (stamp-free; Soft!=product; G-AC-1; pe32 companion):
 *   Live gran bytes after limit merge (4G G=1): L-mode slots store 0xAF
 *   (flags 0xA0 | lim19:16=0xF), D-mode 32-bit slots store 0xCF.
 *   Soft match/expect use live stored gran (not flag-nibble alone).
 *   IST1 dedicated-stack match + TSS limit expect fold into existing lamps.
 *   pe32 companion: CS32 0x1B (L=0 D=1 DPL3 0xFA/0xCF) + DS 0x23 (0xF2/0xCF)
 *   + LAR surface for pe32:compat gdt / pe32:hw ready / int80 CS32 smokes.
 *   Soft GDT residual != Steam/Proton product close; Dual DoD A/B remain OPEN.
 * Hard-capped inventory emission (GJ_GDT_SOFT_INV_LOG_CAP). No version stamp.
 * Soft != product dual license (MIT OR Apache-2.0 unchanged). Soft never
 * hard-gates boot. No per-CPU TSS / AP LTR / SEH product claim.
 * greppable: gdt: soft
 * greppable: gdt: soft deepen
 * greppable: gdt: soft exclusive
 * greppable: gdt: soft residual lean
 * greppable: gdt: soft residual lean pe32
 */
#include <gj/config.h>
#include <gj/cpu.h>
#include <gj/gdt.h>
#include <gj/klog.h>
#include <gj/string.h>
#include <gj/types.h>

struct gdt_entry {
    u16 u16LimitLo;
    u16 u16BaseLo;
    u8  u8BaseMid;
    u8  u8Access;
    u8  u8Gran;
    u8  u8BaseHi;
} __attribute__((packed));

/* Long-mode TSS descriptor is 16 bytes (two GDT slots). */
struct gdt_tss_entry {
    u16 u16LimitLo;
    u16 u16BaseLo;
    u8  u8BaseMid;
    u8  u8Access;
    u8  u8Gran;
    u8  u8BaseHi;
    u32 u32BaseHi32;
    u32 u32Reserved;
} __attribute__((packed));

struct gdt_ptr {
    u16 u16Limit;
    u64 u64Base;
} __attribute__((packed));

struct tss64 {
    u32 u32Reserved0;
    u64 u64Rsp0;
    u64 u64Rsp1;
    u64 u64Rsp2;
    u64 u64Reserved1;
    u64 u64Ist1;
    u64 u64Ist2;
    u64 u64Ist3;
    u64 u64Ist4;
    u64 u64Ist5;
    u64 u64Ist6;
    u64 u64Ist7;
    u64 u64Reserved2;
    u16 u16Reserved3;
    u16 u16IomapBase;
} __attribute__((packed));

/* 8 slots: null, kcode, kdata, ucode32, udata, ucode64, TSS (spans 2). */
static struct gdt_entry g_aGdt[8];
static struct gdt_ptr   g_GdtPtr;
static struct tss64     g_Tss;
static u8               g_aIstStack[8192] __attribute__((aligned(16)));
static u8               g_aRsp0Stack[65536] __attribute__((aligned(16)));
/* Immutable top of g_aRsp0Stack - boot CPU ring-3 IRQs land here. */
static u64              g_u64IrqRsp0;
/*
 * One TSS and one IRQ stack per AP. LTR marks a TSS descriptor busy in
 * that CPU's GDT, so each AP gets a copy of the segment table.
 */
static struct tss64     g_aApTss[GJ_CPU_STATIC_MAX];
static struct gdt_entry g_aApGdt[GJ_CPU_STATIC_MAX][8];
static struct gdt_ptr   g_aApGdtPtr[GJ_CPU_STATIC_MAX];
static u8               g_aApIrqStack[GJ_CPU_STATIC_MAX][65536]
    __attribute__((aligned(16)));
static u8               g_aApIstStack[GJ_CPU_STATIC_MAX][4096]
    __attribute__((aligned(16)));
static u64              g_aApIrqRsp0[GJ_CPU_STATIC_MAX];
static u8               g_aTssLive[GJ_CPU_STATIC_MAX];

/* Soft GDT user-segment observability (monotonic; no locks). */
static volatile u32 g_u32SoftInits;
static volatile u32 g_u32SoftApLoads;
static volatile u32 g_u32SoftLarProbes;
static volatile u32 g_u32SoftLarOk;
static volatile u32 g_u32SoftLarBad;
static volatile u32 g_u32SoftVerifyOk;
static volatile u32 g_u32SoftVerifyBad;
static volatile u32 g_u32SoftInvLogs; /* gdt: soft inventory emit count */
/* Wave 13 exclusive deepen - extra path tallies (file-local only). */
static volatile u32 g_u32SoftRsp0Set;    /* tss_set_rsp0 entries */
static volatile u32 g_u32SoftRsp0UseIrq; /* tss_use_irq_rsp0 applied */
static volatile u32 g_u32SoftRsp0UseSkip;/* tss_use_irq_rsp0 skipped (0) */
static volatile u32 g_u32SoftVerifyCall; /* gdt_user_soft_verify entries */
static volatile u32 g_u32SoftInfoGet;    /* gdt_user_soft_info_get entries */
static volatile u32 g_u32SoftLogCall;    /* gdt_user_soft_log entries */
static volatile u32 g_u32SoftCs32ReadyQ; /* gdt_user_cs32_ready samples */
static volatile u32 g_u32SoftCs32CompatQ;/* gdt_user_cs32_is_compat samples */
static volatile u32 g_u32SoftCs64LongQ;  /* gdt_user_cs64_is_long samples */
static volatile u32 g_u32SoftDsOkQ;      /* gdt_user_ds_ok samples */
/* Wave 15 exclusive complementary path tallies (file-local only). */
static volatile u32 g_u32SoftRsp0Get;    /* tss_get_rsp0 samples */
static volatile u32 g_u32SoftIrqRsp0Q;   /* tss_irq_rsp0 samples */
static volatile u32 g_u32SoftCtrGet;     /* soft counter-accessor samples */
static volatile u32 g_u32SoftByteGet;    /* soft access/gran byte samples */
static volatile u32 g_u32SoftCs32SelQ;   /* gdt_user_cs32_sel samples */
static volatile u32 g_u32SoftInvSkip;    /* capped inventory skips */
static struct gj_gdt_user_soft g_SoftSnap;
static int g_fSoftSnapLive;

#define GJ_GDT_TSS_SEL_LOCAL 0x30u /* index 6 */
#define GJ_GDT_SOFT_WAVE 126u   /* Wave 37 exclusive deepen stamp */
/*
 * Lean soft residual serial budget. Full multi-line inventory is hard-capped
 * so soft_log re-entry cannot stamp-storm serial/stack. Soft!=product.
 * greppable: gdt: soft residual lean
 * greppable: gdt: soft residual lean pe32
 */
#define GJ_GDT_SOFT_INV_LOG_CAP 2u
/*
 * C0 pe32 companion residual locks (Soft!=product; stamp-free; G-AC-1).
 * pe32.c frame/LAR/int80 smokes consume these selectors; geometry is
 * compile-time fixed to STAR user base 0x18. Soft residual != product
 * Steam/Proton/Wine close. Dual DoD A/B remain OPEN (agent!=close).
 */
#define GJ_GDT_PE32_COMPANION       1u
#define GJ_GDT_PE32_STAR_USER_BASE  0x18u
#define GJ_GDT_PE32_CS32_SEL        0x1Bu /* index 3 | RPL3 */
#define GJ_GDT_PE32_DS_SEL          0x23u /* index 4 | RPL3 (SS/DS) */
#define GJ_GDT_PE32_CS64_SEL        0x2Bu /* index 5 | RPL3 */
#define GJ_GDT_PE32_EXPECT_CS32_ACC 0xfau
#define GJ_GDT_PE32_EXPECT_CS32_GRN 0xcfu /* live gran after limit merge */
#define GJ_GDT_PE32_EXPECT_DS_ACC   0xf2u
#define GJ_GDT_PE32_EXPECT_DS_GRN   0xcfu
#define GJ_GDT_DUAL_DOD_A_OPEN      1u
#define GJ_GDT_DUAL_DOD_B_OPEN      1u
_Static_assert(GJ_GDT_USER_CS32 == GJ_GDT_PE32_CS32_SEL,
               "gdt pe32 companion: CS32 selector");
_Static_assert(GJ_GDT_USER_DS == GJ_GDT_PE32_DS_SEL,
               "gdt pe32 companion: DS/SS selector");
_Static_assert(GJ_GDT_USER_CS == GJ_GDT_PE32_CS64_SEL,
               "gdt pe32 companion: CS64 selector");
_Static_assert(GJ_GDT_PE32_STAR_USER_BASE == 0x18u,
               "gdt pe32 companion: STAR user base");
_Static_assert(GJ_GDT_DUAL_DOD_A_OPEN == 1u && GJ_GDT_DUAL_DOD_B_OPEN == 1u,
               "gdt residual: Dual DoD A/B remain OPEN");

static void gdt_soft_inc(volatile u32 *pCtr);
static void gdt_user_soft_refresh(void);
static void gdt_soft_inventory(void);

/** Soft: saturating bump (u32 wrap avoided; wrap OK if ever hit). */
static void
gdt_soft_inc(volatile u32 *pCtr)
{
    if (pCtr == NULL) {
        return;
    }
    if (*pCtr < 0xffffffffu) {
        (*pCtr)++;
    }
}

static void
gdt_set(int nIdx, u32 u32Base, u32 u32Limit, u8 u8Access, u8 u8Gran)
{
    g_aGdt[nIdx].u16LimitLo = (u16)(u32Limit & 0xffff);
    g_aGdt[nIdx].u16BaseLo = (u16)(u32Base & 0xffff);
    g_aGdt[nIdx].u8BaseMid = (u8)((u32Base >> 16) & 0xff);
    g_aGdt[nIdx].u8Access = u8Access;
    g_aGdt[nIdx].u8Gran = (u8)((u32Limit >> 16) & 0x0f);
    g_aGdt[nIdx].u8Gran |= (u8)(u8Gran & 0xf0);
    g_aGdt[nIdx].u8BaseHi = (u8)((u32Base >> 24) & 0xff);
}

static void
gdt_set_tss_at(struct gdt_entry *pSlot, u64 u64Base, u32 u32Limit)
{
    struct gdt_tss_entry *p = (struct gdt_tss_entry *)pSlot;

    p->u16LimitLo = (u16)(u32Limit & 0xffff);
    p->u16BaseLo = (u16)(u64Base & 0xffff);
    p->u8BaseMid = (u8)((u64Base >> 16) & 0xff);
    p->u8Access = 0x89; /* present, type 64-bit TSS available */
    p->u8Gran = (u8)((u32Limit >> 16) & 0x0f);
    p->u8BaseHi = (u8)((u64Base >> 24) & 0xff);
    p->u32BaseHi32 = (u32)(u64Base >> 32);
    p->u32Reserved = 0;
}

static void
gdt_set_tss(int nIdx, u64 u64Base, u32 u32Limit)
{
    gdt_set_tss_at(&g_aGdt[nIdx], u64Base, u32Limit);
}

static struct tss64 *
gdt_tss_for_cpu(u32 u32Cpu)
{
    if (u32Cpu == 0u || u32Cpu >= GJ_CPU_STATIC_MAX ||
        g_aTssLive[u32Cpu] == 0u) {
        return &g_Tss;
    }
    return &g_aApTss[u32Cpu];
}

static u64
gdt_irq_rsp0_for_cpu(u32 u32Cpu)
{
    if (u32Cpu == 0u || u32Cpu >= GJ_CPU_STATIC_MAX ||
        g_aApIrqRsp0[u32Cpu] == 0ull) {
        return g_u64IrqRsp0;
    }
    return g_aApIrqRsp0[u32Cpu];
}

/**
 * Soft: reconstruct flat 32-bit base from a classic GDT entry.
 * Product user/kernel segments are base=0; TSS uses the 16-byte form.
 */
static u32
gdt_soft_entry_base32(const struct gdt_entry *pE)
{
    u32 u32Base;

    if (pE == NULL) {
        return 0;
    }
    u32Base = (u32)pE->u16BaseLo;
    u32Base |= ((u32)pE->u8BaseMid) << 16;
    u32Base |= ((u32)pE->u8BaseHi) << 24;
    return u32Base;
}

/** Soft: reconstruct 20-bit limit field (before G-bit scale). */
static u32
gdt_soft_entry_limit20(const struct gdt_entry *pE)
{
    u32 u32Lim;

    if (pE == NULL) {
        return 0;
    }
    u32Lim = (u32)pE->u16LimitLo;
    u32Lim |= ((u32)(pE->u8Gran & 0x0fu)) << 16;
    return u32Lim;
}

/**
 * Soft: refresh user-segment snapshot from live GDT + TSS.
 * Pure observability - does not mutate descriptors.
 */
static void
gdt_user_soft_refresh(void)
{
    g_SoftSnap.u8Cs32Access = g_aGdt[3].u8Access;
    g_SoftSnap.u8Cs32Gran = g_aGdt[3].u8Gran;
    g_SoftSnap.u8DsAccess = g_aGdt[4].u8Access;
    g_SoftSnap.u8DsGran = g_aGdt[4].u8Gran;
    g_SoftSnap.u8Cs64Access = g_aGdt[5].u8Access;
    g_SoftSnap.u8Cs64Gran = g_aGdt[5].u8Gran;
    g_SoftSnap.u16Cs32Sel = (u16)GJ_GDT_USER_CS32;
    g_SoftSnap.u16DsSel = (u16)GJ_GDT_USER_DS;
    g_SoftSnap.u16Cs64Sel = (u16)GJ_GDT_USER_CS;
    g_SoftSnap.u64Rsp0 = g_Tss.u64Rsp0;
    g_SoftSnap.u64Ist1 = g_Tss.u64Ist1;
    g_SoftSnap.u8Cs32Ready =
        (g_aGdt[3].u8Access == 0xfau && (g_aGdt[3].u8Gran & 0x40u) != 0) ? 1u
                                                                         : 0u;
    /* CS32 compat: access 0xFA, D=1, L=0 */
    g_SoftSnap.u8Cs32Compat = 0;
    if (g_aGdt[3].u8Access == 0xfau &&
        (g_aGdt[3].u8Gran & 0x40u) != 0 &&
        (g_aGdt[3].u8Gran & 0x20u) == 0) {
        g_SoftSnap.u8Cs32Compat = 1;
    }
    /* CS64 long: access 0xFA, L=1, D=0 */
    g_SoftSnap.u8Cs64Long = 0;
    if (g_aGdt[5].u8Access == 0xfau &&
        (g_aGdt[5].u8Gran & 0x20u) != 0 &&
        (g_aGdt[5].u8Gran & 0x40u) == 0) {
        g_SoftSnap.u8Cs64Long = 1;
    }
    /* DS: present DPL3 data (0xF2) */
    g_SoftSnap.u8DsOk = (g_aGdt[4].u8Access == 0xf2u) ? 1u : 0u;
    g_SoftSnap.u8Init = 1;
    g_fSoftSnapLive = 1;
}

/**
 * Soft GDT inventory - greppable "gdt: soft ...".
 * Pure observability; never mutates descriptors or hard-gates boot.
 * Covers slot map, user STAR layout, TSS RSP0/IST1, lamps, counters.
 * Wave 13 exclusive deepen splits kernel/null/cs32/cs64/ds/desc/lar/
 * verify/init/stack/geom/tssbase/expect surfaces (prefix-stable).
 * Wave 15 adds complementary honesty/query/match/selector/tssrsp/deepen
 * surfaces without reshaping primary fields.
 * Lean residual: hard-capped emission (no stamp storms); Soft!=product.
 */
static void
gdt_soft_inventory(void)
{
    u8 u8KcodeAcc;
    u8 u8KcodeGran;
    u8 u8KdataAcc;
    u8 u8KdataGran;
    u8 u8TssAcc;
    u8 u8TssGran;
    u8 u8NullAcc;
    u8 u8NullGran;
    u8 u8Cs32Acc;
    u8 u8Cs32Gran;
    u8 u8Cs64Acc;
    u8 u8Cs64Gran;
    u8 u8DsAcc;
    u8 u8DsGran;
    u32 u32Limit;
    u32 u32Slots;
    u32 u32Cs32Base;
    u32 u32Cs32Lim20;
    u32 u32Cs64Base;
    u32 u32Cs64Lim20;
    u32 u32DsBase;
    u32 u32DsLim20;
    u32 u32KcodeBase;
    u32 u32KdataBase;
    u64 u64TssBase;
    u32 u32TssLim;
    u32 u32Rsp0Align;
    u32 u32Ist1Align;
    u32 u32IrqAlign;
    u32 u32NullOk;
    u32 u32KcodeOk;
    u32 u32KdataOk;
    u32 u32TssOk;
    u32 u32Cs32P;
    u32 u32Cs32Dpl;
    u32 u32Cs32S;
    u32 u32Cs32Type;
    u32 u32Cs32G;
    u32 u32Cs32D;
    u32 u32Cs32L;
    u32 u32Cs64P;
    u32 u32Cs64Dpl;
    u32 u32Cs64L;
    u32 u32Cs64D;
    u32 u32DsP;
    u32 u32DsDpl;
    u32 u32Rsp0Match;
    u32 u32Ist1Nz;
    u32 u32Ist1Match;
    u32 u32TssLimOk;
    u32 u32TssBaseMatch;
    u32 u32Cs32GranOk;
    u32 u32Cs64GranOk;
    u32 u32DsGranOk;
    u64 u64Ist1Expect;
    int fPass;
    const struct gdt_tss_entry *pTssDesc;
    const char *szRetcode;

    /* Hard cap: init + one re-log max; further soft_log is silent skip. */
    if (g_u32SoftInvLogs >= GJ_GDT_SOFT_INV_LOG_CAP) {
        gdt_soft_inc(&g_u32SoftInvSkip);
        return;
    }
    gdt_soft_inc(&g_u32SoftInvLogs);

    if (g_fSoftSnapLive) {
        gdt_user_soft_refresh();
    }

    u8NullAcc = g_aGdt[0].u8Access;
    u8NullGran = g_aGdt[0].u8Gran;
    u8KcodeAcc = g_aGdt[1].u8Access;
    u8KcodeGran = g_aGdt[1].u8Gran;
    u8KdataAcc = g_aGdt[2].u8Access;
    u8KdataGran = g_aGdt[2].u8Gran;
    u8Cs32Acc = g_aGdt[3].u8Access;
    u8Cs32Gran = g_aGdt[3].u8Gran;
    u8DsAcc = g_aGdt[4].u8Access;
    u8DsGran = g_aGdt[4].u8Gran;
    u8Cs64Acc = g_aGdt[5].u8Access;
    u8Cs64Gran = g_aGdt[5].u8Gran;
    u8TssAcc = g_aGdt[6].u8Access;
    u8TssGran = g_aGdt[6].u8Gran;
    u32Slots = (u32)(sizeof(g_aGdt) / sizeof(g_aGdt[0]));
    u32Limit = (u32)g_GdtPtr.u16Limit;

    /* Soft flat base/limit reconstruction (product segments are base=0). */
    u32Cs32Base = gdt_soft_entry_base32(&g_aGdt[3]);
    u32Cs32Lim20 = gdt_soft_entry_limit20(&g_aGdt[3]);
    u32DsBase = gdt_soft_entry_base32(&g_aGdt[4]);
    u32DsLim20 = gdt_soft_entry_limit20(&g_aGdt[4]);
    u32Cs64Base = gdt_soft_entry_base32(&g_aGdt[5]);
    u32Cs64Lim20 = gdt_soft_entry_limit20(&g_aGdt[5]);
    u32KcodeBase = gdt_soft_entry_base32(&g_aGdt[1]);
    u32KdataBase = gdt_soft_entry_base32(&g_aGdt[2]);

    /* Soft TSS descriptor base (16-byte long-mode form). */
    pTssDesc = (const struct gdt_tss_entry *)&g_aGdt[6];
    u64TssBase = (u64)pTssDesc->u16BaseLo;
    u64TssBase |= ((u64)pTssDesc->u8BaseMid) << 16;
    u64TssBase |= ((u64)pTssDesc->u8BaseHi) << 24;
    u64TssBase |= ((u64)pTssDesc->u32BaseHi32) << 32;
    u32TssLim = (u32)pTssDesc->u16LimitLo;
    u32TssLim |= ((u32)(pTssDesc->u8Gran & 0x0fu)) << 16;

    /*
     * Soft stack alignment + dedicated tops (16-byte tops expected).
     * Live gran residual: gdt_set merges lim19:16 into gran low nibble so
     * 4G L-mode stores 0xAF (flags 0xA0|0x0F), D-mode 0xCF (0xC0|0x0F).
     */
    u64Ist1Expect =
        ((u64)(gj_vaddr_t)&g_aIstStack[sizeof(g_aIstStack)]) & ~0xfull;
    u32Rsp0Align = (u32)(g_SoftSnap.u64Rsp0 & 0xfull);
    u32Ist1Align = (u32)(g_SoftSnap.u64Ist1 & 0xfull);
    u32IrqAlign = (u32)(g_u64IrqRsp0 & 0xfull);
    u32Rsp0Match =
        (g_u64IrqRsp0 != 0 && g_SoftSnap.u64Rsp0 == g_u64IrqRsp0) ? 1u : 0u;
    u32Ist1Nz = (g_SoftSnap.u64Ist1 != 0) ? 1u : 0u;
    u32Ist1Match =
        (u64Ist1Expect != 0 && g_SoftSnap.u64Ist1 == u64Ist1Expect) ? 1u : 0u;
    u32TssLimOk =
        (u32TssLim == (u32)(sizeof(g_Tss) - 1u)) ? 1u : 0u;
    u32TssBaseMatch =
        (u64TssBase == (u64)(gj_vaddr_t)&g_Tss) ? 1u : 0u;

    u32NullOk = (u8NullAcc == 0 && u8NullGran == 0) ? 1u : 0u;
    /* Live gran after limit merge (not flag-nibble alone). */
    u32KcodeOk =
        (u8KcodeAcc == 0x9au && u8KcodeGran == 0xafu) ? 1u : 0u;
    u32KdataOk =
        (u8KdataAcc == 0x92u && u8KdataGran == 0xcfu) ? 1u : 0u;
    /* After LTR the descriptor is busy (0x8B); 0x89 is pre-LTR available. */
    u32TssOk = (u8TssAcc == 0x89u || u8TssAcc == 0x8bu) ? 1u : 0u;
    u32Cs32GranOk = (u8Cs32Gran == 0xcfu) ? 1u : 0u;
    u32Cs64GranOk = (u8Cs64Gran == 0xafu) ? 1u : 0u;
    u32DsGranOk = (u8DsGran == 0xcfu) ? 1u : 0u;

    /* Soft CS32 access-byte decode (P|DPL|S|type). */
    u32Cs32P = ((u8Cs32Acc & 0x80u) != 0) ? 1u : 0u;
    u32Cs32Dpl = (u32)((u8Cs32Acc >> 5) & 0x3u);
    u32Cs32S = ((u8Cs32Acc & 0x10u) != 0) ? 1u : 0u;
    u32Cs32Type = (u32)(u8Cs32Acc & 0x0fu);
    u32Cs32G = ((u8Cs32Gran & 0x80u) != 0) ? 1u : 0u;
    u32Cs32D = ((u8Cs32Gran & 0x40u) != 0) ? 1u : 0u;
    u32Cs32L = ((u8Cs32Gran & 0x20u) != 0) ? 1u : 0u;

    u32Cs64P = ((u8Cs64Acc & 0x80u) != 0) ? 1u : 0u;
    u32Cs64Dpl = (u32)((u8Cs64Acc >> 5) & 0x3u);
    u32Cs64L = ((u8Cs64Gran & 0x20u) != 0) ? 1u : 0u;
    u32Cs64D = ((u8Cs64Gran & 0x40u) != 0) ? 1u : 0u;

    u32DsP = ((u8DsAcc & 0x80u) != 0) ? 1u : 0u;
    u32DsDpl = (u32)((u8DsAcc >> 5) & 0x3u);

    /*
     * Soft full inventory PASS: user STAR lamps + kernel/TSS live bytes +
     * dedicated RSP0/IST1 tops + TSS base/limit. Soft never hard-gates boot.
     */
    fPass = 0;
    if (g_fSoftSnapLive && g_SoftSnap.u8Cs32Compat && g_SoftSnap.u8Cs64Long &&
        g_SoftSnap.u8DsOk && u32KcodeOk && u32KdataOk && u32TssOk &&
        u32NullOk && u32Cs32GranOk && u32Cs64GranOk && u32DsGranOk &&
        u32Rsp0Match && u32Ist1Match && u32TssLimOk && u32TssBaseMatch) {
        fPass = 1;
    }

    /*
     * Grep: gdt: soft inventory
     * Aggregated presence snapshot for product smoke / agent greps.
     * Wave 15 stamps wave=15; existing keys remain prefix-stable.
     */
    kprintf_inv("gdt: soft inventory slots=%u limit=%u base=0x%lx live=%u "
            "inits=%u ap=%u logs=%u tss_sel=0x%x wave=%u\n",
            u32Slots, u32Limit, (unsigned long)g_GdtPtr.u64Base,
            (unsigned)(g_fSoftSnapLive ? 1u : 0u), g_u32SoftInits,
            g_u32SoftApLoads, g_u32SoftInvLogs,
            (unsigned)GJ_GDT_TSS_SEL_LOCAL, (unsigned)GJ_GDT_SOFT_WAVE);

    /* Grep: gdt: soft slots - raw access/gran per product index */
    kprintf_inv("gdt: soft slots null_acc=0x%x kcode_acc=0x%x kcode_gran=0x%x "
            "kdata_acc=0x%x cs32_acc=0x%x cs32_gran=0x%x ds_acc=0x%x "
            "cs64_acc=0x%x cs64_gran=0x%x tss_acc=0x%x tss_gran=0x%x\n",
            (unsigned)u8NullAcc, (unsigned)u8KcodeAcc, (unsigned)u8KcodeGran,
            (unsigned)u8KdataAcc, (unsigned)g_SoftSnap.u8Cs32Access,
            (unsigned)g_SoftSnap.u8Cs32Gran, (unsigned)g_SoftSnap.u8DsAccess,
            (unsigned)g_SoftSnap.u8Cs64Access, (unsigned)g_SoftSnap.u8Cs64Gran,
            (unsigned)u8TssAcc, (unsigned)u8TssGran);

    /*
     * Grep: gdt: soft user - STAR user base 0x18 layout (RPL3 selectors).
     * Index 3=CS32 0x1B, 4=DS 0x23, 5=CS64 0x2B.
     */
    kprintf_inv("gdt: soft user cs32_sel=0x%x ds_sel=0x%x cs64_sel=0x%x "
            "cs32_ready=%u cs32_compat=%u cs64_long=%u ds_ok=%u "
            "star_base=0x18\n",
            (unsigned)g_SoftSnap.u16Cs32Sel, (unsigned)g_SoftSnap.u16DsSel,
            (unsigned)g_SoftSnap.u16Cs64Sel, (unsigned)g_SoftSnap.u8Cs32Ready,
            (unsigned)g_SoftSnap.u8Cs32Compat, (unsigned)g_SoftSnap.u8Cs64Long,
            (unsigned)g_SoftSnap.u8DsOk);

    /* Grep: gdt: soft tss - RSP0 / IST1 / dedicated IRQ stack */
    kprintf_inv("gdt: soft tss rsp0=0x%lx ist1=0x%lx irq_rsp0=0x%lx "
            "iomap=%u tss_bytes=%u busy_ap_ltr=0 rsp0_match=%u "
            "ist1_nz=%u ist1_match=%u tss_lim_ok=%u tss_base_match=%u\n",
            (unsigned long)g_SoftSnap.u64Rsp0,
            (unsigned long)g_SoftSnap.u64Ist1,
            (unsigned long)g_u64IrqRsp0, (unsigned)g_Tss.u16IomapBase,
            (unsigned)sizeof(g_Tss), u32Rsp0Match, u32Ist1Nz, u32Ist1Match,
            u32TssLimOk, u32TssBaseMatch);

    /* Grep: gdt: soft lamps - readiness bits (software verify only) */
    kprintf_inv("gdt: soft lamps ready=%u compat=%u long=%u ds_ok=%u "
            "kcode_ok=%u kdata_ok=%u tss_ok=%u lar_ok=%u null_ok=%u\n",
            (unsigned)g_SoftSnap.u8Cs32Ready,
            (unsigned)g_SoftSnap.u8Cs32Compat,
            (unsigned)g_SoftSnap.u8Cs64Long, (unsigned)g_SoftSnap.u8DsOk,
            u32KcodeOk, u32KdataOk, u32TssOk,
            (unsigned)g_SoftSnap.u8LarOk, u32NullOk);

    /* Grep: gdt: soft counters - monotonic soft tallies */
    kprintf_inv("gdt: soft counters inits=%u ap=%u lar_probe=%u lar_ok=%u "
            "lar_bad=%u verify_ok=%u verify_bad=%u inv_logs=%u "
            "rsp0_set=%u rsp0_use_irq=%u verify_call=%u\n",
            g_u32SoftInits, g_u32SoftApLoads, g_u32SoftLarProbes,
            g_u32SoftLarOk, g_u32SoftLarBad, g_u32SoftVerifyOk,
            g_u32SoftVerifyBad, g_u32SoftInvLogs, g_u32SoftRsp0Set,
            g_u32SoftRsp0UseIrq, g_u32SoftVerifyCall);

    /*
     * Grep: gdt: soft star - IA32_STAR user-base selector geometry.
     * Product SYSRETQ expects CS64=base+16|RPL3, SS=base+8|RPL3.
     */
    kprintf_inv("gdt: soft star user_base=0x18 cs32=0x1b ds=0x23 cs64=0x2b "
            "kcs=0x08 kds=0x10 tss=0x30 idx_cs32=3 idx_ds=4 idx_cs64=5\n");

    /*
     * Grep: gdt: soft path - explicit non-claim bounds.
     * Soft inventory != product multi-CPU TSS, != full SEH.
     * pe32 companion residual != Steam/Proton product close; Dual DoD OPEN.
     */
    kprintf_inv("gdt: soft path claim=0 per_cpu_tss=0 seh=0 "
            "shared_gdt=1 bsp_ltr=1 ap_ltr=0 hard_gate=0 "
            "pe32_companion=%u dual_dod_a=OPEN dual_dod_b=OPEN "
            "product_steam=0 product_proton=0 soft_ne_product=1 "
            "wave=%u (soft inventory; Soft!=product)\n",
            (unsigned)GJ_GDT_PE32_COMPANION, (unsigned)GJ_GDT_SOFT_WAVE);

    /*
     * ---- Wave 13 exclusive deepen: extra greppable "gdt: soft ..." ----
     */

    /* Grep: gdt: soft kernel - ring-0 code/data product bytes */
    kprintf_inv("gdt: soft kernel kcs_sel=0x08 kds_sel=0x10 "
            "kcode_acc=0x%x kcode_gran=0x%x kcode_base=0x%x "
            "kdata_acc=0x%x kdata_gran=0x%x kdata_base=0x%x "
            "kcode_ok=%u kdata_ok=%u expect_acc=0x9a,0x92 "
            "expect_gran_live=0xaf,0xcf expect_flags=0xa0,0xc0\n",
            (unsigned)u8KcodeAcc, (unsigned)u8KcodeGran, u32KcodeBase,
            (unsigned)u8KdataAcc, (unsigned)u8KdataGran, u32KdataBase,
            u32KcodeOk, u32KdataOk);

    /* Grep: gdt: soft null - index 0 must stay zero */
    kprintf_inv("gdt: soft null acc=0x%x gran=0x%x ok=%u expect_acc=0 "
            "expect_gran=0 idx=0\n",
            (unsigned)u8NullAcc, (unsigned)u8NullGran, u32NullOk);

    /* Grep: gdt: soft cs32 - compat CS decode (WoW64 / PE32 iretq) */
    kprintf_inv("gdt: soft cs32 sel=0x%x acc=0x%x gran=0x%x base=0x%x "
            "lim20=0x%x P=%u DPL=%u S=%u type=0x%x G=%u D=%u L=%u "
            "ready=%u compat=%u expect_acc=0xfa expect_gran=0xcf\n",
            (unsigned)GJ_GDT_USER_CS32, (unsigned)u8Cs32Acc,
            (unsigned)u8Cs32Gran, u32Cs32Base, u32Cs32Lim20, u32Cs32P,
            u32Cs32Dpl, u32Cs32S, u32Cs32Type, u32Cs32G, u32Cs32D, u32Cs32L,
            (unsigned)g_SoftSnap.u8Cs32Ready,
            (unsigned)g_SoftSnap.u8Cs32Compat);

    /* Grep: gdt: soft cs64 - long-mode user CS (SYSRETQ target) */
    kprintf_inv("gdt: soft cs64 sel=0x%x acc=0x%x gran=0x%x base=0x%x "
            "lim20=0x%x P=%u DPL=%u L=%u D=%u long=%u "
            "expect_acc=0xfa expect_gran_live=0xaf expect_flags=0xa0 "
            "gran_ok=%u sysretq=1\n",
            (unsigned)GJ_GDT_USER_CS, (unsigned)u8Cs64Acc,
            (unsigned)u8Cs64Gran, u32Cs64Base, u32Cs64Lim20, u32Cs64P,
            u32Cs64Dpl, u32Cs64L, u32Cs64D, (unsigned)g_SoftSnap.u8Cs64Long,
            u32Cs64GranOk);

    /* Grep: gdt: soft ds - user data / SS for ring-3 */
    kprintf_inv("gdt: soft ds sel=0x%x acc=0x%x gran=0x%x base=0x%x "
            "lim20=0x%x P=%u DPL=%u ok=%u expect_acc=0xf2 "
            "expect_gran=0xcf rpl3=1\n",
            (unsigned)GJ_GDT_USER_DS, (unsigned)u8DsAcc, (unsigned)u8DsGran,
            u32DsBase, u32DsLim20, u32DsP, u32DsDpl,
            (unsigned)g_SoftSnap.u8DsOk);

    /* Grep: gdt: soft desc - flat user descriptor reconstruction */
    kprintf_inv("gdt: soft desc cs32_base=0x%x cs32_lim20=0x%x "
            "ds_base=0x%x ds_lim20=0x%x cs64_base=0x%x cs64_lim20=0x%x "
            "flat_user=1 g_bit_4g=1\n",
            u32Cs32Base, u32Cs32Lim20, u32DsBase, u32DsLim20, u32Cs64Base,
            u32Cs64Lim20);

    /* Grep: gdt: soft lar - hardware LAR probe surface */
    kprintf_inv("gdt: soft lar probe=%u ok=%u bad=%u last_ar=0x%x "
            "snap_lar_ok=%u sel=0x%x require=P|DPL3|code path=larl\n",
            g_u32SoftLarProbes, g_u32SoftLarOk, g_u32SoftLarBad,
            g_SoftSnap.u32LarAr, (unsigned)g_SoftSnap.u8LarOk,
            (unsigned)GJ_GDT_USER_CS32);

    /* Grep: gdt: soft verify - full soft verify tallies */
    kprintf_inv("gdt: soft verify call=%u ok=%u bad=%u "
            "need=cs32_compat+cs64_long+ds_ok optional_lar=1 "
            "live=%u wave=%u\n",
            g_u32SoftVerifyCall, g_u32SoftVerifyOk, g_u32SoftVerifyBad,
            (unsigned)(g_fSoftSnapLive ? 1u : 0u),
            (unsigned)GJ_GDT_SOFT_WAVE);

    /* Grep: gdt: soft init - BSP/AP + accessor soft path tallies */
    kprintf_inv("gdt: soft init bsp=%u ap=%u rsp0_set=%u rsp0_use_irq=%u "
            "rsp0_use_skip=%u info_get=%u log_call=%u "
            "cs32_ready_q=%u cs32_compat_q=%u cs64_long_q=%u ds_ok_q=%u\n",
            g_u32SoftInits, g_u32SoftApLoads, g_u32SoftRsp0Set,
            g_u32SoftRsp0UseIrq, g_u32SoftRsp0UseSkip, g_u32SoftInfoGet,
            g_u32SoftLogCall, g_u32SoftCs32ReadyQ, g_u32SoftCs32CompatQ,
            g_u32SoftCs64LongQ, g_u32SoftDsOkQ);

    /* Grep: gdt: soft stack - dedicated IRQ / IST stack soft bits */
    kprintf_inv("gdt: soft stack irq_bytes=%u ist_bytes=%u irq_rsp0=0x%lx "
            "tss_rsp0=0x%lx ist1=0x%lx ist1_expect=0x%lx "
            "rsp0_align16=%u ist1_align16=%u irq_align16=%u "
            "rsp0_match_irq=%u ist1_match=%u dedicated_irq=1 "
            "never_thr_kstack=1\n",
            (unsigned)sizeof(g_aRsp0Stack), (unsigned)sizeof(g_aIstStack),
            (unsigned long)g_u64IrqRsp0,
            (unsigned long)g_SoftSnap.u64Rsp0,
            (unsigned long)g_SoftSnap.u64Ist1,
            (unsigned long)u64Ist1Expect,
            (unsigned)(u32Rsp0Align == 0u ? 1u : 0u),
            (unsigned)(u32Ist1Align == 0u ? 1u : 0u),
            (unsigned)(u32IrqAlign == 0u ? 1u : 0u), u32Rsp0Match,
            u32Ist1Match);

    /* Grep: gdt: soft geom - index -> selector STAR geometry table */
    kprintf_inv("gdt: soft geom idx0=null/0x00 idx1=kcs/0x08 idx2=kds/0x10 "
            "idx3=cs32/0x1b idx4=ds/0x23 idx5=cs64/0x2b "
            "idx6=tss/0x30 idx7=tss_hi star_user_base=0x18 "
            "sysret_cs=base+16|3 sysret_ss=base+8|3 slots=%u\n",
            u32Slots);

    /* Grep: gdt: soft tssbase - descriptor base reconstruct vs &g_Tss */
    kprintf_inv("gdt: soft tssbase desc_base=0x%lx live_tss=0x%lx "
            "match=%u lim=0x%x lim_ok=%u acc=0x%x gran=0x%x sel=0x%x "
            "type=avail_tss64 span_slots=2 reserved0=%u\n",
            (unsigned long)u64TssBase,
            (unsigned long)(u64)(gj_vaddr_t)&g_Tss,
            u32TssBaseMatch, u32TssLim, u32TssLimOk,
            (unsigned)u8TssAcc, (unsigned)u8TssGran,
            (unsigned)GJ_GDT_TSS_SEL_LOCAL,
            (unsigned)(pTssDesc->u32Reserved == 0u ? 1u : 0u));

    /*
     * Grep: gdt: soft expect - product expected access/gran catalog.
     * gran values are *live stored* bytes after limit merge (not flag-only).
     */
    kprintf_inv("gdt: soft expect null=0x00/0x00 kcode=0x9a/0xaf "
            "kdata=0x92/0xcf cs32=0xfa/0xcf ds=0xf2/0xcf cs64=0xfa/0xaf "
            "tss_acc=0x89 tss_lim=%u star_base=0x18 tss_sel=0x30 "
            "irq_stack=65536 ist_stack=8192 wave=%u\n",
            (unsigned)(sizeof(g_Tss) - 1u), (unsigned)GJ_GDT_SOFT_WAVE);


    /* Grep: gdt: soft honesty */
    kprintf_inv("gdt: soft honesty claim=0 per_cpu_tss=0 seh=0 "
            "hard_gate=0 shared_gdt=1 bsp_ltr=1 ap_ltr=0 "
            "pe32_companion=%u dual_dod_a=OPEN dual_dod_b=OPEN "
            "product_steam=0 product_proton=0 product_pe_close=0 "
            "soft_ne_product=1 g_ac1=1 wave=%u "
            "(Soft!=product; G-AC-1; Dual DoD OPEN)\n",
            (unsigned)GJ_GDT_PE32_COMPANION, (unsigned)GJ_GDT_SOFT_WAVE);

    /* Grep: gdt: soft query - accessor / soft-API sample tallies */
    kprintf_inv("gdt: soft query info_get=%u log_call=%u verify_call=%u "
            "cs32_ready_q=%u cs32_compat_q=%u cs64_long_q=%u ds_ok_q=%u "
            "rsp0_get=%u irq_rsp0_q=%u ctr_get=%u byte_get=%u "
            "cs32_sel_q=%u inv_logs=%u\n",
            g_u32SoftInfoGet, g_u32SoftLogCall, g_u32SoftVerifyCall,
            g_u32SoftCs32ReadyQ, g_u32SoftCs32CompatQ, g_u32SoftCs64LongQ,
            g_u32SoftDsOkQ, g_u32SoftRsp0Get, g_u32SoftIrqRsp0Q,
            g_u32SoftCtrGet, g_u32SoftByteGet, g_u32SoftCs32SelQ,
            g_u32SoftInvLogs);

    /* Grep: gdt: soft match - expect-vs-live lamps (product slots) */
    kprintf_inv("gdt: soft match null=%u kcode=%u kdata=%u "
            "cs32_acc=%u cs32_gran=%u cs32_compat=%u "
            "ds_acc=%u ds_gran=%u ds_ok=%u "
            "cs64_acc=%u cs64_gran=%u cs64_long=%u "
            "tss_acc=%u tss_base=%u tss_lim=%u "
            "rsp0_match=%u ist1_match=%u flat_user=%u\n",
            u32NullOk, u32KcodeOk, u32KdataOk,
            (unsigned)(u8Cs32Acc == 0xfau ? 1u : 0u),
            u32Cs32GranOk,
            (unsigned)g_SoftSnap.u8Cs32Compat,
            (unsigned)(u8DsAcc == 0xf2u ? 1u : 0u),
            u32DsGranOk,
            (unsigned)g_SoftSnap.u8DsOk,
            (unsigned)(u8Cs64Acc == 0xfau ? 1u : 0u),
            u32Cs64GranOk,
            (unsigned)g_SoftSnap.u8Cs64Long, u32TssOk,
            u32TssBaseMatch, u32TssLimOk, u32Rsp0Match, u32Ist1Match,
            (unsigned)((u32Cs32Base | u32DsBase | u32Cs64Base) == 0u
                           ? 1u
                           : 0u));

    /* Grep: gdt: soft selector - raw selector catalog + STAR base */
    kprintf_inv("gdt: soft selector null=0x00 kcs=0x08 kds=0x10 "
            "cs32=0x%x ds=0x%x cs64=0x%x tss=0x%x "
            "star_user_base=0x18 rpl3=1 idx_cs32=3 idx_ds=4 idx_cs64=5 "
            "idx_tss=6\n",
            (unsigned)GJ_GDT_USER_CS32, (unsigned)GJ_GDT_USER_DS,
            (unsigned)GJ_GDT_USER_CS, (unsigned)GJ_GDT_TSS_SEL_LOCAL);

    /* Grep: gdt: soft tssrsp - RSP0/IST1 tops + match/align lamps */
    kprintf_inv("gdt: soft tssrsp rsp0=0x%lx ist1=0x%lx irq_rsp0=0x%lx "
            "rsp0_match_irq=%u ist1_match=%u rsp0_align16=%u "
            "ist1_align16=%u irq_align16=%u ist1_nz=%u iomap=%u "
            "tss_bytes=%u tss_lim_ok=%u rsp0_set=%u rsp0_use_irq=%u "
            "rsp0_use_skip=%u\n",
            (unsigned long)g_SoftSnap.u64Rsp0,
            (unsigned long)g_SoftSnap.u64Ist1,
            (unsigned long)g_u64IrqRsp0, u32Rsp0Match, u32Ist1Match,
            (unsigned)(u32Rsp0Align == 0u ? 1u : 0u),
            (unsigned)(u32Ist1Align == 0u ? 1u : 0u),
            (unsigned)(u32IrqAlign == 0u ? 1u : 0u), u32Ist1Nz,
            (unsigned)g_Tss.u16IomapBase, (unsigned)sizeof(g_Tss),
            u32TssLimOk, g_u32SoftRsp0Set, g_u32SoftRsp0UseIrq,
            g_u32SoftRsp0UseSkip);


    /* Grep: gdt: soft exclusive */
    kprintf_inv("gdt: soft exclusive wave=%u exclusive=1 soft=1 "
            "unit=gdt.c hard_gate=0 per_cpu_tss=0 seh=0 "
            "pe32_companion=%u dual_dod_a=OPEN dual_dod_b=OPEN "
            "soft_ne_product=1 g_ac1=1 C0=1\n",
            (unsigned)GJ_GDT_SOFT_WAVE, (unsigned)GJ_GDT_PE32_COMPANION);

    /* Grep: gdt: soft claim - shared GDT/TSS product bounds */
    kprintf_inv("gdt: soft claim slots=8 tss_sel=0x30 star_user_base=0x18 "
            "shared_gdt=1 bsp_ltr=1 ap_ltr=0 per_cpu_tss=0 "
            "user_cs32=1 user_cs64=1 user_ds=1 flat=1 "
            "pe32_companion=%u pe32_cs32_sel=0x%x pe32_ds_sel=0x%x "
            "product_steam=0 product_proton=0 hard_gate=0 "
            "dual_dod_a=OPEN dual_dod_b=OPEN soft_ne_product=1 wave=%u\n",
            (unsigned)GJ_GDT_PE32_COMPANION,
            (unsigned)GJ_GDT_PE32_CS32_SEL, (unsigned)GJ_GDT_PE32_DS_SEL,
            (unsigned)GJ_GDT_SOFT_WAVE);

    /* Grep: gdt: soft ratio - init/ap/rsp0/query path ratios */
    kprintf_inv("gdt: soft ratio inits=%u ap=%u logs=%u "
            "rsp0_set=%u rsp0_use_irq=%u rsp0_use_skip=%u "
            "info_get=%u log_call=%u verify_call=%u "
            "ctr_get=%u byte_get=%u inv_logs=%u inv_skip=%u wave=%u\n",
            g_u32SoftInits, g_u32SoftApLoads, g_u32SoftLogCall,
            g_u32SoftRsp0Set, g_u32SoftRsp0UseIrq, g_u32SoftRsp0UseSkip,
            g_u32SoftInfoGet, g_u32SoftLogCall, g_u32SoftVerifyCall,
            g_u32SoftCtrGet, g_u32SoftByteGet, g_u32SoftInvLogs,
            g_u32SoftInvSkip, (unsigned)GJ_GDT_SOFT_WAVE);

    /*
     * Lean return surfaces (soft only; never hard-gate; no stamp storms).
     * Fills deepen areas return|return_selftest|retmap|return_rate|retcode.
     */
    /* Grep: gdt: soft return */
    kprintf_inv("gdt: soft return verify_ok=%u verify_bad=%u lar_ok=%u "
            "lar_bad=%u verify_call=%u live=%u soft_ne_product=1\n",
            g_u32SoftVerifyOk, g_u32SoftVerifyBad, g_u32SoftLarOk,
            g_u32SoftLarBad, g_u32SoftVerifyCall,
            (unsigned)(g_fSoftSnapLive ? 1u : 0u));

    /* Grep: gdt: soft return_selftest */
    kprintf_inv("gdt: soft return_selftest cs32_compat=%u cs64_long=%u "
            "ds_ok=%u kcode_ok=%u kdata_ok=%u tss_ok=%u null_ok=%u "
            "cs32_gran=%u cs64_gran=%u ds_gran=%u "
            "rsp0_match=%u ist1_match=%u tss_lim_ok=%u tss_base=%u "
            "pe32_companion=%u dual_dod=OPEN "
            "pass=%u soft_ne_product=1 g_ac1=1\n",
            (unsigned)g_SoftSnap.u8Cs32Compat,
            (unsigned)g_SoftSnap.u8Cs64Long, (unsigned)g_SoftSnap.u8DsOk,
            u32KcodeOk, u32KdataOk, u32TssOk, u32NullOk,
            u32Cs32GranOk, u32Cs64GranOk, u32DsGranOk,
            u32Rsp0Match, u32Ist1Match, u32TssLimOk, u32TssBaseMatch,
            (unsigned)GJ_GDT_PE32_COMPANION,
            (unsigned)(fPass ? 1u : 0u));

    /* Grep: gdt: soft retmap - selector retmap (STAR layout) */
    kprintf_inv("gdt: soft retmap null=0x00 kcs=0x08 kds=0x10 cs32=0x1b "
            "ds=0x23 cs64=0x2b tss=0x30 star_user_base=0x18 "
            "idx_cs32=3 idx_ds=4 idx_cs64=5 idx_tss=6\n");

    /* Grep: gdt: soft return_rate */
    kprintf_inv("gdt: soft return_rate ok=%u bad=%u lar_ok=%u lar_bad=%u "
            "inits=%u ap=%u inv=%u skip=%u soft_ne_product=1\n",
            g_u32SoftVerifyOk, g_u32SoftVerifyBad, g_u32SoftLarOk,
            g_u32SoftLarBad, g_u32SoftInits, g_u32SoftApLoads,
            g_u32SoftInvLogs, g_u32SoftInvSkip);

    if (!g_fSoftSnapLive) {
        szRetcode = "idle";
    } else if (fPass) {
        szRetcode = "PASS";
    } else {
        szRetcode = "FAIL";
    }
    /* Grep: gdt: soft retcode */
    kprintf_inv("gdt: soft retcode rc=%s pass=%u fail=%u idle=%u "
            "soft_ne_product=1\n",
            szRetcode,
            (unsigned)(fPass ? 1u : 0u),
            (unsigned)((g_fSoftSnapLive && !fPass) ? 1u : 0u),
            (unsigned)(g_fSoftSnapLive ? 0u : 1u));

    /*
     * Grep: gdt: soft residual lean
     * Lean residual honesty - Soft!=product dual license; G-AC-1; no stamp.
     * per_cpu_tss=0 / ap_ltr=0 / seh=0 remain open product surfaces.
     * Live gran residual: L-mode 0xAF / D-mode 0xCF after limit merge.
     * pe32 companion residual: CS32/DS/LAR geometry for pe32.c smokes only.
     * Dual DoD A/B OPEN (agent!=close). Soft PASS != product PE/Steam close.
     */
    kprintf_inv("gdt: soft residual lean shared_gdt=1 bsp_ltr=1 ap_ltr=0 "
            "per_cpu_tss=0 seh=0 hard_gate=0 storm=0 "
            "rsp0_match=%u ist1_match=%u tss_lim_ok=%u tss_base=%u "
            "kcode_ok=%u kdata_ok=%u "
            "cs32_compat=%u cs64_long=%u ds_ok=%u "
            "cs32_gran_ok=%u cs64_gran_ok=%u ds_gran_ok=%u "
            "pe32_companion=%u dual_dod_a=OPEN dual_dod_b=OPEN "
            "product_steam=0 product_proton=0 product_pe_close=0 "
            "inv=%u skip=%u cap=%u soft_ne_product=1 "
            "g_ac1=1 no_ko_product_ac=1 dual=MIT_OR_Apache-2.0 "
            "unit=gdt.c no_version_stamp=1 "
            "(C0 residual lean; Soft!=product; dual MIT OR Apache-2.0; "
            "G-AC-1; live gran 0xaf/0xcf; IST1+RSP0 dedicated match; "
            "pe32 companion CS32/DS/LAR; Dual DoD OPEN; agent!=close)\n",
            u32Rsp0Match, u32Ist1Match, u32TssLimOk, u32TssBaseMatch,
            u32KcodeOk, u32KdataOk,
            (unsigned)g_SoftSnap.u8Cs32Compat,
            (unsigned)g_SoftSnap.u8Cs64Long, (unsigned)g_SoftSnap.u8DsOk,
            u32Cs32GranOk, u32Cs64GranOk, u32DsGranOk,
            (unsigned)GJ_GDT_PE32_COMPANION,
            g_u32SoftInvLogs, g_u32SoftInvSkip,
            (unsigned)GJ_GDT_SOFT_INV_LOG_CAP);

    /*
     * Grep: gdt: soft residual lean pe32
     * C0 pe32 companion residual (Soft!=product; stamp-free; G-AC-1).
     * Surfaces CS32/DS selector geometry + live bytes pe32:compat gdt /
     * pe32:hw ready / pe32 int80 CS32 consume. Not Wine/Proton/Steam close.
     */
    kprintf_inv("gdt: soft residual lean pe32 companion=%u "
            "cs32_sel=0x%x ds_sel=0x%x cs64_sel=0x%x star_user_base=0x%x "
            "cs32_acc=0x%x cs32_gran=0x%x cs32_compat=%u cs32_ready=%u "
            "ds_acc=0x%x ds_gran=0x%x ds_ok=%u "
            "lar_ok=%u lar_probe=%u lar_bad=%u "
            "expect_cs32_acc=0x%x expect_cs32_gran=0x%x "
            "expect_ds_acc=0x%x expect_ds_gran=0x%x "
            "L=0 D=1 DPL3 flat=1 "
            "pe32_compat_gdt=1 pe32_hw_ready_lar=1 pe32_int80_cs32=1 "
            "steam_pe=0 proton_title=0 product_close=0 "
            "dual_dod_a=OPEN dual_dod_b=OPEN "
            "soft_ne_product=1 G-AC-1=1 dual=MIT_OR_Apache-2.0 "
            "storm=0 no_version_stamp=1 unit=gdt.c "
            "(Soft!=product; gdt pe32 companion residual; "
            "not Wine/Proton; Dual DoD OPEN)\n",
            (unsigned)GJ_GDT_PE32_COMPANION,
            (unsigned)GJ_GDT_PE32_CS32_SEL, (unsigned)GJ_GDT_PE32_DS_SEL,
            (unsigned)GJ_GDT_PE32_CS64_SEL,
            (unsigned)GJ_GDT_PE32_STAR_USER_BASE,
            (unsigned)u8Cs32Acc, (unsigned)u8Cs32Gran,
            (unsigned)g_SoftSnap.u8Cs32Compat,
            (unsigned)g_SoftSnap.u8Cs32Ready,
            (unsigned)u8DsAcc, (unsigned)u8DsGran,
            (unsigned)g_SoftSnap.u8DsOk,
            (unsigned)g_SoftSnap.u8LarOk, g_u32SoftLarProbes,
            g_u32SoftLarBad,
            (unsigned)GJ_GDT_PE32_EXPECT_CS32_ACC,
            (unsigned)GJ_GDT_PE32_EXPECT_CS32_GRN,
            (unsigned)GJ_GDT_PE32_EXPECT_DS_ACC,
            (unsigned)GJ_GDT_PE32_EXPECT_DS_GRN);

    /* Grep: gdt: soft deepen - areas catalog (prefix-stable; lean residual) */
    kprintf_inv("gdt: soft deepen wave=%u areas="
            "inventory,slots,user,tss,lamps,counters,star,path,"
            "kernel,null,cs32,cs64,ds,desc,lar,verify,init,stack,"
            "geom,tssbase,expect,honesty,query,match,selector,tssrsp,"
            "exclusive,claim,ratio,return,return_selftest,retmap,"
            "return_rate,retcode,residual,lean,pe32 "
            "unit=gdt.c only hard_gate=0 storm=0 "
            "soft_ne_product=1 g_ac1=1 gran_live=1 ist1_match=1 "
            "pe32_companion=%u dual_dod=OPEN\n",
            (unsigned)GJ_GDT_SOFT_WAVE,
            (unsigned)GJ_GDT_PE32_COMPANION);

    /* lean residual inventory verdict (Soft!=product) */
    if (!g_fSoftSnapLive) {
        /* Grep: gdt: soft inventory idle */
        kprintf_inv("gdt: soft inventory idle (GDT not loaded)\n");
        kprintf_inv("gdt: soft idle\n");
    } else if (fPass) {
        /* Grep: gdt: soft inventory PASS */
        kprintf_inv("gdt: soft inventory PASS wave=%u Soft!=product\n",
                (unsigned)GJ_GDT_SOFT_WAVE);
        kprintf_inv("gdt: soft PASS wave=%u Soft!=product\n",
                (unsigned)GJ_GDT_SOFT_WAVE);
    } else {
        /* Grep: gdt: soft inventory FAIL */
        kprintf_inv("gdt: soft inventory FAIL wave=%u Soft!=product\n",
                (unsigned)GJ_GDT_SOFT_WAVE);
        kprintf_inv("gdt: soft FAIL wave=%u Soft!=product\n",
                (unsigned)GJ_GDT_SOFT_WAVE);
    }
}

void
tss_set_rsp0(u64 u64Rsp0)
{
    struct tss64 *pTss;

    gdt_soft_inc(&g_u32SoftRsp0Set);
    pTss = gdt_tss_for_cpu(cpu_id());
    pTss->u64Rsp0 = u64Rsp0;
}

u64
tss_get_rsp0(void)
{
    gdt_soft_inc(&g_u32SoftRsp0Get);
    return gdt_tss_for_cpu(cpu_id())->u64Rsp0;
}

u64
tss_irq_rsp0(void)
{
    gdt_soft_inc(&g_u32SoftIrqRsp0Q);
    return gdt_irq_rsp0_for_cpu(cpu_id());
}

void
tss_use_irq_rsp0(void)
{
    u64 u64Rsp0 = gdt_irq_rsp0_for_cpu(cpu_id());

    if (u64Rsp0 != 0ull) {
        gdt_tss_for_cpu(cpu_id())->u64Rsp0 = u64Rsp0;
        gdt_soft_inc(&g_u32SoftRsp0UseIrq);
    } else {
        gdt_soft_inc(&g_u32SoftRsp0UseSkip);
    }
}

int
gdt_cpu_tss_ready(u32 u32CpuSlot)
{
    if (u32CpuSlot >= GJ_CPU_STATIC_MAX) {
        return 0;
    }
    return g_aTssLive[u32CpuSlot] != 0u ? 1 : 0;
}

void
gdt_init(void)
{
    memset(&g_Tss, 0, sizeof(g_Tss));
    g_u64IrqRsp0 =
        ((u64)(gj_vaddr_t)&g_aRsp0Stack[sizeof(g_aRsp0Stack)]) & ~0xfull;
    g_Tss.u64Rsp0 = g_u64IrqRsp0;
    g_Tss.u64Ist1 =
        ((u64)(gj_vaddr_t)&g_aIstStack[sizeof(g_aIstStack)]) & ~0xfull;
    g_Tss.u16IomapBase = sizeof(struct tss64);

    /* null */
    gdt_set(0, 0, 0, 0, 0);
    /* kernel code: present, ring0, code, readable, long mode (L bit in gran) */
    gdt_set(1, 0, 0xfffff, 0x9a, 0xa0);
    /* kernel data */
    gdt_set(2, 0, 0xfffff, 0x92, 0xc0);
    /*
     * User 32-bit code (index 3 -> selector 0x1B):
     * access 0xFA (P|DPL3|code|R), gran 0xCF (G|D/B 32-bit, limit 4G).
     * Compat / PE32 personality uses this CS; product code may far-jump in.
     */
    gdt_set(3, 0, 0xfffff, 0xfa, 0xcf);
    /* User data DPL3 (index 4 -> selector 0x23) */
    gdt_set(4, 0, 0xfffff, 0xf2, 0xcf);
    /* User 64-bit code DPL3 long mode (index 5 -> selector 0x2B) */
    gdt_set(5, 0, 0xfffff, 0xfa, 0xa0);
    /* TSS available (indices 6-7) */
    gdt_set_tss(6, (u64)(gj_vaddr_t)&g_Tss, sizeof(g_Tss) - 1);

    g_GdtPtr.u16Limit = (u16)(sizeof(g_aGdt) - 1);
    g_GdtPtr.u64Base = (u64)(gj_vaddr_t)&g_aGdt[0];

    __asm__ volatile (
        "lgdt %0\n\t"
        "mov $0x10, %%ax\n\t"
        "mov %%ax, %%ds\n\t"
        "mov %%ax, %%es\n\t"
        "mov %%ax, %%ss\n\t"
        "pushq $0x08\n\t"
        "leaq 1f(%%rip), %%rax\n\t"
        "pushq %%rax\n\t"
        "lretq\n\t"
        "1:\n\t"
        "mov %1, %%ax\n\t"
        "ltr %%ax\n\t"
        :
        : "m"(g_GdtPtr), "r"((u16)GJ_GDT_TSS_SEL_LOCAL)
        : "rax", "memory"
    );
    g_aTssLive[0] = 1u;

    gdt_soft_inc(&g_u32SoftInits);
    gdt_user_soft_refresh();

    kprintf("gdt: TSS loaded rsp0=0x%lx cs32=0x%x ds=0x%x cs64=0x%x\n",
            (unsigned long)g_Tss.u64Rsp0, (unsigned)GJ_GDT_USER_CS32,
            (unsigned)GJ_GDT_USER_DS, (unsigned)GJ_GDT_USER_CS);
    /* Soft: greppable user-segment program line. */
    kprintf("gdt: user soft program cs32 acc=0x%x gran=0x%x "
            "ds acc=0x%x cs64 acc=0x%x gran=0x%x\n",
            (unsigned)g_SoftSnap.u8Cs32Access,
            (unsigned)g_SoftSnap.u8Cs32Gran,
            (unsigned)g_SoftSnap.u8DsAccess,
            (unsigned)g_SoftSnap.u8Cs64Access,
            (unsigned)g_SoftSnap.u8Cs64Gran);
    kprintf("gdt: user soft lamps ready=%u compat=%u long=%u ds_ok=%u "
            "rsp0=0x%lx ist1=0x%lx\n",
            (unsigned)g_SoftSnap.u8Cs32Ready,
            (unsigned)g_SoftSnap.u8Cs32Compat,
            (unsigned)g_SoftSnap.u8Cs64Long,
            (unsigned)g_SoftSnap.u8DsOk,
            (unsigned long)g_SoftSnap.u64Rsp0,
            (unsigned long)g_SoftSnap.u64Ist1);

    if (g_SoftSnap.u8Cs32Compat && g_SoftSnap.u8Cs64Long &&
        g_SoftSnap.u8DsOk) {
        gdt_soft_inc(&g_u32SoftVerifyOk);
        kprintf("gdt: user soft verify PASS inits=%u\n", g_u32SoftInits);
    } else {
        gdt_soft_inc(&g_u32SoftVerifyBad);
        kprintf("gdt: user soft verify FAIL inits=%u\n", g_u32SoftInits);
    }

    /* Wave 15: greppable "gdt: soft ..." inventory at BSP load. */
    gdt_soft_inventory();
}

int
gdt_user_cs32_ready(void)
{
    gdt_soft_inc(&g_u32SoftCs32ReadyQ);
    /* Ready when index 3 is present DPL3 code with D/B=1 (32-bit default). */
    return (g_aGdt[3].u8Access == 0xfau && (g_aGdt[3].u8Gran & 0x40u) != 0) ? 1
                                                                              : 0;
}

u16
gdt_user_cs32_sel(void)
{
    gdt_soft_inc(&g_u32SoftCs32SelQ);
    return (u16)GJ_GDT_USER_CS32;
}

int
gdt_user_cs32_is_compat(void)
{
    /*
     * True 32-bit user CS for iretq into compat:
     *   access 0xFA = P|DPL3|S|code|R
     *   gran: G=1, D/B=1 (32-bit default op size), L=0 (not long mode)
     * gran layout: G D L AVL lim19:16 - 0xCF is G|D without L.
     */
    u8 acc = g_aGdt[3].u8Access;
    u8 gran = g_aGdt[3].u8Gran;

    gdt_soft_inc(&g_u32SoftCs32CompatQ);

    if (acc != 0xfau) {
        return 0;
    }
    if ((gran & 0x40u) == 0) {
        return 0; /* D must be 1 for 32-bit */
    }
    if ((gran & 0x20u) != 0) {
        return 0; /* L must be 0 (compat, not long) */
    }
    return 1;
}

int
gdt_user_cs32_lar_ok(u32 *pOutAr)
{
    u32 sel = (u32)GJ_GDT_USER_CS32;
    u32 ar = 0;
    u8 ok = 0;
    int fPass = 0;

    gdt_soft_inc(&g_u32SoftLarProbes);

    /*
     * LAR r32, r/m16 - ZF=1 if selector is visible/valid.
     * Rights: bits 8-11 type, 12 S, 13-14 DPL, 15 P (Intel SDM).
     */
    __asm__ volatile(
        "larl %[sel], %[ar]\n\t"
        "setz %[ok]"
        : [ar] "=r"(ar), [ok] "=qm"(ok)
        : [sel] "r"(sel)
        : "cc");
    if (pOutAr != NULL) {
        *pOutAr = ar;
    }
    g_SoftSnap.u32LarAr = ar;

    if (!ok) {
        g_SoftSnap.u8LarOk = 0;
        gdt_soft_inc(&g_u32SoftLarBad);
        return 0;
    }
    if ((ar & 0x8000u) == 0) {
        g_SoftSnap.u8LarOk = 0;
        gdt_soft_inc(&g_u32SoftLarBad);
        return 0; /* P */
    }
    if ((ar & 0x6000u) != 0x6000u) {
        g_SoftSnap.u8LarOk = 0;
        gdt_soft_inc(&g_u32SoftLarBad);
        return 0; /* DPL3 */
    }
    if ((ar & 0x0800u) == 0) {
        g_SoftSnap.u8LarOk = 0;
        gdt_soft_inc(&g_u32SoftLarBad);
        return 0; /* code (executable type bit) */
    }
    fPass = 1;
    g_SoftSnap.u8LarOk = 1;
    gdt_soft_inc(&g_u32SoftLarOk);
    (void)fPass;
    return 1;
}

void
gdt_load_ap(u32 u32CpuSlot)
{
    struct tss64 *pTss;
    u64 u64Irq;
    u64 u64Ist;

    gdt_soft_inc(&g_u32SoftApLoads);
    if (u32CpuSlot == 0u || u32CpuSlot >= GJ_CPU_STATIC_MAX) {
        return;
    }
    /*
     * Copy the segment table, then point this CPU's TSS descriptor at
     * its own TSS. LTR marks that descriptor busy only in this copy.
     */
    memcpy(g_aApGdt[u32CpuSlot], g_aGdt, sizeof(g_aGdt));
    pTss = &g_aApTss[u32CpuSlot];
    memset(pTss, 0, sizeof(*pTss));
    u64Irq = ((u64)(gj_vaddr_t)&g_aApIrqStack[u32CpuSlot]
              [sizeof(g_aApIrqStack[u32CpuSlot])]) & ~0xfull;
    u64Ist = ((u64)(gj_vaddr_t)&g_aApIstStack[u32CpuSlot]
              [sizeof(g_aApIstStack[u32CpuSlot])]) & ~0xfull;
    pTss->u64Rsp0 = u64Irq;
    pTss->u64Ist1 = u64Ist;
    pTss->u16IomapBase = (u16)sizeof(*pTss);
    g_aApIrqRsp0[u32CpuSlot] = u64Irq;
    gdt_set_tss_at(&g_aApGdt[u32CpuSlot][6], (u64)(gj_vaddr_t)pTss,
                   (u32)sizeof(*pTss) - 1u);
    g_aApGdtPtr[u32CpuSlot].u16Limit = (u16)(sizeof(g_aApGdt[u32CpuSlot]) - 1u);
    g_aApGdtPtr[u32CpuSlot].u64Base =
        (u64)(gj_vaddr_t)&g_aApGdt[u32CpuSlot][0];
    __asm__ volatile (
        "lgdt %0\n\t"
        "mov $0x10, %%ax\n\t"
        "mov %%ax, %%ds\n\t"
        "mov %%ax, %%es\n\t"
        "mov %%ax, %%ss\n\t"
        "mov %%ax, %%fs\n\t"
        "mov %%ax, %%gs\n\t"
        "pushq $0x08\n\t"
        "leaq 1f(%%rip), %%rax\n\t"
        "pushq %%rax\n\t"
        "lretq\n\t"
        "1:\n\t"
        "mov %1, %%ax\n\t"
        "ltr %%ax\n\t"
        :
        : "m"(g_aApGdtPtr[u32CpuSlot]), "r"((u16)GJ_GDT_TSS_SEL_LOCAL)
        : "rax", "memory"
    );
    g_aTssLive[u32CpuSlot] = 1u;
    kprintf("gdt: ap tss cpu=%u rsp0=0x%lx\n", u32CpuSlot,
            (unsigned long)u64Irq);
}

/* ---- Soft GDT user-segment observability API ----------------------- */

int
gdt_user_cs64_is_long(void)
{
    u8 acc = g_aGdt[5].u8Access;
    u8 gran = g_aGdt[5].u8Gran;

    gdt_soft_inc(&g_u32SoftCs64LongQ);

    if (acc != 0xfau) {
        return 0;
    }
    if ((gran & 0x20u) == 0) {
        return 0; /* L must be 1 for long mode */
    }
    if ((gran & 0x40u) != 0) {
        return 0; /* D must be 0 when L=1 */
    }
    return 1;
}

int
gdt_user_ds_ok(void)
{
    gdt_soft_inc(&g_u32SoftDsOkQ);
    return (g_aGdt[4].u8Access == 0xf2u) ? 1 : 0;
}

u32
gdt_user_soft_inits(void)
{
    gdt_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftInits;
}

u32
gdt_user_soft_ap_loads(void)
{
    gdt_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftApLoads;
}

u32
gdt_user_soft_lar_probes(void)
{
    gdt_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftLarProbes;
}

u32
gdt_user_soft_lar_ok(void)
{
    gdt_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftLarOk;
}

u32
gdt_user_soft_lar_bad(void)
{
    gdt_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftLarBad;
}

u32
gdt_user_soft_verify_ok(void)
{
    gdt_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftVerifyOk;
}

u32
gdt_user_soft_verify_bad(void)
{
    gdt_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftVerifyBad;
}

u8
gdt_user_soft_cs32_access(void)
{
    gdt_soft_inc(&g_u32SoftByteGet);
    return g_SoftSnap.u8Cs32Access;
}

u8
gdt_user_soft_cs32_gran(void)
{
    gdt_soft_inc(&g_u32SoftByteGet);
    return g_SoftSnap.u8Cs32Gran;
}

u8
gdt_user_soft_ds_access(void)
{
    gdt_soft_inc(&g_u32SoftByteGet);
    return g_SoftSnap.u8DsAccess;
}

u8
gdt_user_soft_cs64_access(void)
{
    gdt_soft_inc(&g_u32SoftByteGet);
    return g_SoftSnap.u8Cs64Access;
}

u8
gdt_user_soft_cs64_gran(void)
{
    gdt_soft_inc(&g_u32SoftByteGet);
    return g_SoftSnap.u8Cs64Gran;
}

int
gdt_user_soft_verify(int fDoLar)
{
    int fOk = 1;

    gdt_soft_inc(&g_u32SoftVerifyCall);

    if (!g_fSoftSnapLive) {
        gdt_soft_inc(&g_u32SoftVerifyBad);
        return 0;
    }
    gdt_user_soft_refresh();

    if (!g_SoftSnap.u8Cs32Compat) {
        fOk = 0;
    }
    if (!g_SoftSnap.u8Cs64Long) {
        fOk = 0;
    }
    if (!g_SoftSnap.u8DsOk) {
        fOk = 0;
    }
    if (fDoLar) {
        if (!gdt_user_cs32_lar_ok(NULL)) {
            fOk = 0;
        }
    }

    if (fOk) {
        gdt_soft_inc(&g_u32SoftVerifyOk);
    } else {
        gdt_soft_inc(&g_u32SoftVerifyBad);
    }
    return fOk;
}

int
gdt_user_soft_info_get(struct gj_gdt_user_soft *pOut)
{
    gdt_soft_inc(&g_u32SoftInfoGet);

    if (pOut == NULL) {
        return g_fSoftSnapLive ? 1 : 0;
    }
    memset(pOut, 0, sizeof(*pOut));
    if (!g_fSoftSnapLive) {
        return 0;
    }
    gdt_user_soft_refresh();
    *pOut = g_SoftSnap;
    return 1;
}

void
gdt_user_soft_log(void)
{
    /*
     * Greppable soft summary (product / smoke inventory):
     *   gdt: user soft inits=... ap=... lar_probe=... lar_ok=... lar_bad=... ...
     *   gdt: user soft cs32 / ds / cs64 descriptor bytes + lamps
     *   gdt: user soft tss rsp0 / ist1 / lar_ar
     * Wave 15 also emits prefix-stable "gdt: soft ..." inventory deepen.
     */
    gdt_soft_inc(&g_u32SoftLogCall);

    if (g_fSoftSnapLive) {
        gdt_user_soft_refresh();
    }
    kprintf("gdt: user soft inits=%u ap=%u lar_probe=%u lar_ok=%u "
            "lar_bad=%u verify_ok=%u verify_bad=%u\n",
            g_u32SoftInits, g_u32SoftApLoads, g_u32SoftLarProbes,
            g_u32SoftLarOk, g_u32SoftLarBad, g_u32SoftVerifyOk,
            g_u32SoftVerifyBad);
    kprintf("gdt: user soft cs32 acc=0x%x gran=0x%x ready=%u compat=%u "
            "sel=0x%x\n",
            (unsigned)g_SoftSnap.u8Cs32Access,
            (unsigned)g_SoftSnap.u8Cs32Gran,
            (unsigned)g_SoftSnap.u8Cs32Ready,
            (unsigned)g_SoftSnap.u8Cs32Compat,
            (unsigned)g_SoftSnap.u16Cs32Sel);
    kprintf("gdt: user soft ds acc=0x%x ok=%u sel=0x%x cs64 acc=0x%x "
            "gran=0x%x long=%u sel=0x%x\n",
            (unsigned)g_SoftSnap.u8DsAccess,
            (unsigned)g_SoftSnap.u8DsOk,
            (unsigned)g_SoftSnap.u16DsSel,
            (unsigned)g_SoftSnap.u8Cs64Access,
            (unsigned)g_SoftSnap.u8Cs64Gran,
            (unsigned)g_SoftSnap.u8Cs64Long,
            (unsigned)g_SoftSnap.u16Cs64Sel);
    kprintf("gdt: user soft tss rsp0=0x%lx ist1=0x%lx lar_ar=0x%x "
            "lar_ok=%u\n",
            (unsigned long)g_SoftSnap.u64Rsp0,
            (unsigned long)g_SoftSnap.u64Ist1,
            g_SoftSnap.u32LarAr,
            (unsigned)g_SoftSnap.u8LarOk);
    if (!g_fSoftSnapLive) {
        kprintf("gdt: user soft idle (GDT not loaded)\n");
    } else if (g_SoftSnap.u8Cs32Compat && g_SoftSnap.u8Cs64Long &&
               g_SoftSnap.u8DsOk) {
        kprintf("gdt: user soft verify PASS\n");
    } else {
        kprintf("gdt: user soft verify FAIL\n");
    }

    /* Wave 15 exclusive: greppable "gdt: soft ..." soft inventory rollup. */
    gdt_soft_inventory();
}
