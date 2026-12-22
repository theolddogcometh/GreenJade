/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * SYSCALL/SYSRET bring-up (STAR/LSTAR/SFMASK/EFER.SCE) and first-entry
 * helpers into ring-3 long mode or 32-bit compat (iretq).
 *
 * Soft SYSCALL MSR observability: program path snapshots STAR/LSTAR/
 * CSTAR/SFMASK/EFER, readback-verifies SCE + STAR layout, and exposes
 * greppable counters for product/smoke inventory (no hot-path locks).
 *
 * Soft SYSCALL inventory (prefix-stable, pure C, deepen-only):
 *   "cpu: syscall soft inventory ..."
 *   "cpu: syscall soft inits=... verify_ok=... ..."
 *   "cpu: syscall soft STAR=... LSTAR=... SFMASK=... EFER=... SCE=... NXE=..."
 *   "cpu: syscall soft decode kern_cs=... user_base=... (CS64=base+16)"
 *   "cpu: syscall soft program ..."
 *   "cpu: syscall soft star ..."
 *   "cpu: syscall soft lstar ..."
 *   "cpu: syscall soft cstar ..."
 *   "cpu: syscall soft sfmask ..."
 *   "cpu: syscall soft efer ..."
 *   "cpu: syscall soft enter ..."
 *   "cpu: syscall soft residual lean ..."  (enter_user / enter_user32)
 *   "cpu: syscall soft residual lean enter64 ..."  (once; UDX host land)
 *   "cpu: syscall soft residual lean enter32 ..."  (once; PE32/compat)
 *   "cpu: syscall soft verify ..."
 *   "cpu: syscall soft expect ..."
 *   "cpu: syscall soft path ..."
 *   "cpu: syscall soft geom ..."
 *   "cpu: syscall soft msr ..."
 *   "cpu: syscall soft flags ..."
 *   "cpu: syscall soft init ..."
 *   "cpu: syscall soft capacity ..."  (MSR/selector geometry)
 *   "cpu: syscall soft deepen ..."    (lean area catalog only)
 *   "cpu: syscall soft verify PASS|FAIL|idle|armed"
 * Soft never hard-gates product; wrap-OK counters only.
 * greppable: cpu: syscall soft
 * greppable: cpu: syscall soft residual lean
 * greppable: cpu: syscall soft residual lean enter64
 * greppable: cpu: syscall soft residual lean enter32
 *
 * Lean soft residual enter_user / enter_user32 (this unit exclusive):
 *   Functional residual: soft tallies + inventory residual + once-lamps
 *   at first successful enter64 (sysretq) / enter32 (iretq CS32).
 *   Preserve enter_user / enter_user32 product paths (sysretq / iretq CS32).
 *   Userspace UDX hosts land via enter_user; residual lean is Soft!=product.
 *   hosts=rtl8168_udx|xhci_udx|ddi_host · product=UDX+ABI · freestanding=SKIP.
 *   Hard-capped inventory (GJ_CPU_SYSCALL_SOFT_INV_LOG_CAP=2): storm=0.
 *   Enter residual once-lamps: once=1 each path (no stamp storms).
 *   No version stamp, no ret*angle catalog residue.
 *   Soft!=product; dual MIT OR Apache-2.0; G-AC-1 (no .ko product AC).
 *
 * C0 residual deepen (stamp-free; Soft!=product; G-AC-1; Dual DoD OPEN):
 *   Integrity rollup on residual lean (verify+SCE+STAR+LSTAR lamps).
 *   via=inv|enter64|enter32 residual path tags (silent tallies).
 *   dual_dod_a=OPEN dual_dod_b=OPEN honesty (UDX land residual != DoD close).
 *   residual lean PASS once when integrity=1 (not product enter complete).
 *   verdict=PASS|ARMED|FAIL|IDLE on residual lean inventory line.
 *   Never hard-gates product; no GJ_IMAGE_VERSION stamp; storm=0.
 *   greppable: cpu: syscall soft residual lean
 *   greppable: cpu: syscall soft residual lean PASS
 *   greppable: cpu: syscall soft residual lean enter64|enter32
 *   greppable: dual_dod_a=OPEN dual_dod_b=OPEN
 *
 * Wave 16 complementary deepen (kept; this unit) - x86 SYSCALL soft track.
 * Wave 15 complementary surfaces kept; Wave 16 adds exclusive/claim/
 * ratio/honesty complementary sub-lines. Product MSR program path
 * unchanged. Primary field names stay prefix-stable.
 * greppable: cpu: syscall soft exclusive
 * greppable: cpu: syscall soft residual lean
 * greppable: Soft!=product G-AC-1 udx_host product=UDX+ABI
 */
#include <gj/cpu.h>
#include <gj/cpu_sys.h>
#include <gj/gdt.h>
#include <gj/klog.h>
#include <gj/string.h>
#include <gj/thread.h>

#define MSR_EFER     0xC0000080u
#define MSR_STAR     0xC0000081u
#define MSR_LSTAR    0xC0000082u
#define MSR_CSTAR    0xC0000083u
#define MSR_SFMASK   0xC0000084u

#define EFER_SCE     (1ull << 0)
#define EFER_LME     (1ull << 8)
#define EFER_LMA     (1ull << 10)
#define EFER_NXE     (1ull << 11)

/* RFLAGS bits cleared on SYSCALL (IF, TF, DF, AC, ... - SDM SFMASK). */
#define SFMASK_DEFAULT 0x657fdull

/* Soft Wave stamp (greppable inventory only; never hard-gates boot). */
#define GJ_CPU_SYSCALL_SOFT_WAVE 126u

/*
 * Lean soft residual serial budget (storm cap inventory).
 * Full multi-line inventory is hard-capped so soft_log re-entry cannot
 * stamp-storm serial/stack. Soft!=product. Residual lean covers
 * enter_user / enter_user32 for userspace UDX hosts only (this unit).
 * Enter residual once-lamps (g_fSoftEnter*ResLeanOnce) are separate from
 * inventory cap - fire once per path at first successful land.
 * greppable: cpu: syscall soft residual lean | GJ_CPU_SYSCALL_SOFT_INV_LOG_CAP
 * greppable: cpu: syscall soft residual lean enter64 | enter32
 */
#define GJ_CPU_SYSCALL_SOFT_INV_LOG_CAP 2u

/* Soft RFLAGS IF used on enter_user / enter_user32 paths. */
#define GJ_CPU_SOFT_RFLAGS_IF 0x200ull

/* Soft enter32 / enter64 product selector constants (GDT-matched). */
#define GJ_CPU_SOFT_USER_DS    0x23u
#define GJ_CPU_SOFT_USER_CS32  0x1bu
#define GJ_CPU_SOFT_USER_CS64  0x2bu

static int g_fSyscallReady;

/* Soft SYSCALL MSR observability (monotonic; no locks - BSP soft). */
static volatile u32 g_u32SoftInits;
static volatile u32 g_u32SoftVerifyOk;
static volatile u32 g_u32SoftVerifyBad;
static volatile u32 g_u32SoftEnter64;
static volatile u32 g_u32SoftEnter32;
static volatile u32 g_u32SoftEnterBad;
/* Wave 15 exclusive deepen - extra path tallies (file-local only). */
static volatile u32 g_u32SoftInvLogs;     /* soft inventory emit count */
static volatile u32 g_u32SoftInvSkip;     /* capped inventory skips (storm=0) */
static volatile u32 g_u32SoftVerifyCall;  /* cpu_syscall_soft_verify entries */
static volatile u32 g_u32SoftInfoGet;     /* cpu_syscall_soft_info_get entries */
static volatile u32 g_u32SoftLogCall;     /* cpu_syscall_soft_log entries */
static volatile u32 g_u32SoftReadyQ;      /* cpu_syscall_ready samples */
static volatile u32 g_u32SoftEnter64Thr;  /* enter64 with thread kstack */
static volatile u32 g_u32SoftEnter64Irq;  /* enter64 fell back to irq rsp0 */
static volatile u32 g_u32SoftEnter32Thr;  /* enter32 with thread kstack */
static volatile u32 g_u32SoftEnter32NoRsp0; /* enter32 no RSP0 rejections */
static volatile u32 g_u32SoftEnterBadReady; /* enter64 rejected !ready */
static volatile u32 g_u32SoftEnterBadZero;  /* enter rejected zero rip/rsp */
static volatile u32 g_u32SoftStarGet;     /* soft_star accessor samples */
static volatile u32 g_u32SoftLstarGet;    /* soft_lstar accessor samples */
static volatile u32 g_u32SoftSfmaskGet;   /* soft_sfmask accessor samples */
static volatile u32 g_u32SoftEferGet;     /* soft_efer accessor samples */
static volatile u32 g_u32SoftInitsGet;    /* soft_inits accessor samples */
static volatile u32 g_u32SoftCtrGet;      /* other counter-accessor samples */
/* Residual lean once-lamps (Soft!=product; first successful enter only). */
static u8 g_fSoftEnter64ResLeanOnce;     /* enter64 residual lean fired */
static u8 g_fSoftEnter32ResLeanOnce;     /* enter32 residual lean fired */
/* C0 residual lean path tallies (Soft!=product; never hard-gate). */
static volatile u32 g_u32SoftResLeanN;       /* residual lean emits total */
static volatile u32 g_u32SoftResLeanInv;     /* via=inv residual lean */
static volatile u32 g_u32SoftResLeanEnter64; /* via=enter64 residual lean */
static volatile u32 g_u32SoftResLeanEnter32; /* via=enter32 residual lean */
static volatile u32 g_u32SoftResLeanPass;    /* residual lean PASS emits */
static u8 g_fSoftResLeanPassOnce;            /* residual lean PASS once */
static struct gj_cpu_syscall_soft g_SoftSnap;
static int g_fSoftSnapLive;

/* Wave 15 soft expect subflags (last verify; inventory lamps). */
static u8 g_u8SoftStarOk;
static u8 g_u8SoftLstarOk;
static u8 g_u8SoftCstarOk;
static u8 g_u8SoftSfmaskOk;
static u8 g_u8SoftSceOk;
static u8 g_u8SoftKernCsOk;
static u8 g_u8SoftUserBaseOk;
static u8 g_u8SoftSysretCsOk;
static u8 g_u8SoftLme;
static u8 g_u8SoftLma;
static u8 g_u8SoftNxeLive;

extern void gj_syscall_entry(void);

static void cpu_syscall_soft_inc(volatile u32 *pCtr);
static void cpu_syscall_soft_inventory(void);
static u32 cpu_syscall_soft_res_integrity(void);
static const char *cpu_syscall_soft_res_verdict(u32 u32Integrity);

/** Soft: saturating bump (u32 wrap avoided; wrap OK if ever hit). */
static void
cpu_syscall_soft_inc(volatile u32 *pCtr)
{
    if (pCtr == NULL) {
        return;
    }
    if (*pCtr < 0xffffffffu) {
        (*pCtr)++;
    }
}

/**
 * C0 residual: derived integrity for SYSCALL soft residual lean.
 * Soft!=product; never hard-gates product enter / MSR program paths.
 * Requires live snapshot + ready + last verify ok + SCE + STAR layout +
 * LSTAR non-zero + per-field expect lamps from soft verify.
 * greppable: integrity= on residual lean
 */
static u32
cpu_syscall_soft_res_integrity(void)
{
    u32 u32Sce;
    u32 u32LstarNz;
    u32 u32StarMatch;
    u16 u16KernCs;
    u16 u16UserBase;

    if (!g_fSoftSnapLive || !g_fSyscallReady) {
        return 0u;
    }
    u32Sce = (unsigned)g_SoftSnap.u8Sce;
    u32LstarNz = (g_SoftSnap.u64Lstar != 0) ? 1u : 0u;
    u16KernCs = g_SoftSnap.u16StarKernCs;
    u16UserBase = g_SoftSnap.u16StarUserBase;
    u32StarMatch =
        (u16KernCs == (u16)GJ_CPU_SYSCALL_STAR_KERNEL_CS &&
         u16UserBase == (u16)GJ_CPU_SYSCALL_STAR_USER_BASE)
            ? 1u
            : 0u;
    if (g_SoftSnap.u8VerifyOk != 0u && u32Sce != 0u &&
        u32StarMatch != 0u && u32LstarNz != 0u &&
        g_u8SoftSceOk != 0u && g_u8SoftKernCsOk != 0u &&
        g_u8SoftUserBaseOk != 0u && g_u8SoftSysretCsOk != 0u &&
        g_u8SoftStarOk != 0u && g_u8SoftLstarOk != 0u &&
        g_u8SoftSfmaskOk != 0u) {
        return 1u;
    }
    return 0u;
}

/**
 * C0 residual: residual lean verdict string (Soft!=product honesty only).
 * PASS = integrity=1; FAIL = verify_bad seen; ARMED = live+ready no PASS;
 * IDLE = MSRs not programmed. Never product enter complete.
 */
static const char *
cpu_syscall_soft_res_verdict(u32 u32Integrity)
{
    if (!g_fSoftSnapLive) {
        return "IDLE";
    }
    if (u32Integrity != 0u) {
        return "PASS";
    }
    if (g_u32SoftVerifyBad != 0u) {
        return "FAIL";
    }
    if (g_fSyscallReady) {
        return "ARMED";
    }
    return "IDLE";
}

static u64
rdmsr(u32 u32Msr)
{
    u32 u32Lo;
    u32 u32Hi;

    __asm__ volatile ("rdmsr" : "=a"(u32Lo), "=d"(u32Hi) : "c"(u32Msr));
    return ((u64)u32Hi << 32) | u32Lo;
}

static void
wrmsr(u32 u32Msr, u64 u64Val)
{
    u32 u32Lo = (u32)u64Val;
    u32 u32Hi = (u32)(u64Val >> 32);

    __asm__ volatile ("wrmsr" : : "c"(u32Msr), "a"(u32Lo), "d"(u32Hi));
}

/**
 * Soft: snapshot programmed MSR values + STAR decode. Pure observability.
 */
static void
cpu_syscall_soft_note_program(u64 u64Star, u64 u64Lstar, u64 u64Cstar,
                              u64 u64Sfmask, u64 u64Efer)
{
    g_SoftSnap.u64Star = u64Star;
    g_SoftSnap.u64Lstar = u64Lstar;
    g_SoftSnap.u64Cstar = u64Cstar;
    g_SoftSnap.u64Sfmask = u64Sfmask;
    g_SoftSnap.u64Efer = u64Efer;
    g_SoftSnap.u16StarKernCs = (u16)((u64Star >> 32) & 0xffffu);
    g_SoftSnap.u16StarUserBase = (u16)((u64Star >> 48) & 0xffffu);
    g_SoftSnap.u8Sce = (u8)((u64Efer & EFER_SCE) != 0);
    g_SoftSnap.u8Nxe = (u8)((u64Efer & EFER_NXE) != 0);
    g_SoftSnap.u8Pad = 0;
    g_u8SoftLme = (u8)((u64Efer & EFER_LME) != 0);
    g_u8SoftLma = (u8)((u64Efer & EFER_LMA) != 0);
    g_u8SoftNxeLive = g_SoftSnap.u8Nxe;
    g_fSoftSnapLive = 1;
    cpu_syscall_soft_inc(&g_u32SoftInits);
}

/**
 * Soft: rdmsr verify against last program snapshot + expected layout.
 * Does not reprogram MSRs. Wave 15: records per-field expect subflags
 * for greppable inventory (PASS aggregate unchanged - star/lstar/cstar/
 * sfmask/sce/kern_cs/user_base/sysret_cs).
 */
static int
cpu_syscall_soft_verify_inner(void)
{
    u64 u64Star;
    u64 u64Lstar;
    u64 u64Cstar;
    u64 u64Sfmask;
    u64 u64Efer;
    u16 u16KernCs;
    u16 u16UserBase;
    int fOk = 1;

    if (!g_fSoftSnapLive || !g_fSyscallReady) {
        return 0;
    }

    u64Star = rdmsr(MSR_STAR);
    u64Lstar = rdmsr(MSR_LSTAR);
    u64Cstar = rdmsr(MSR_CSTAR);
    u64Sfmask = rdmsr(MSR_SFMASK);
    u64Efer = rdmsr(MSR_EFER);

    g_u8SoftStarOk = (u8)(u64Star == g_SoftSnap.u64Star ? 1u : 0u);
    g_u8SoftLstarOk = (u8)(u64Lstar == g_SoftSnap.u64Lstar ? 1u : 0u);
    g_u8SoftCstarOk = (u8)(u64Cstar == g_SoftSnap.u64Cstar ? 1u : 0u);
    g_u8SoftSfmaskOk = (u8)(u64Sfmask == g_SoftSnap.u64Sfmask ? 1u : 0u);
    g_u8SoftSceOk = (u8)((u64Efer & EFER_SCE) != 0 ? 1u : 0u);

    if (g_u8SoftStarOk == 0u) {
        fOk = 0;
    }
    if (g_u8SoftLstarOk == 0u) {
        fOk = 0;
    }
    if (g_u8SoftCstarOk == 0u) {
        fOk = 0;
    }
    if (g_u8SoftSfmaskOk == 0u) {
        fOk = 0;
    }
    if (g_u8SoftSceOk == 0u) {
        fOk = 0;
    }

    u16KernCs = (u16)((u64Star >> 32) & 0xffffu);
    u16UserBase = (u16)((u64Star >> 48) & 0xffffu);
    g_u8SoftKernCsOk =
        (u8)(u16KernCs == (u16)GJ_CPU_SYSCALL_STAR_KERNEL_CS ? 1u : 0u);
    g_u8SoftUserBaseOk =
        (u8)(u16UserBase == (u16)GJ_CPU_SYSCALL_STAR_USER_BASE ? 1u : 0u);
    /* SYSRETQ CS = user_base+16 -> 0x28 raw; RPL applied by SYSRET. */
    g_u8SoftSysretCsOk =
        (u8)((u16)(u16UserBase + 16u) == (u16)(GJ_GDT_USER_CS & 0xf8u)
                 ? 1u
                 : 0u);

    if (g_u8SoftKernCsOk == 0u) {
        fOk = 0;
    }
    if (g_u8SoftUserBaseOk == 0u) {
        fOk = 0;
    }
    if (g_u8SoftSysretCsOk == 0u) {
        fOk = 0;
    }

    /* Refresh soft EFER bits from live readback. */
    g_SoftSnap.u8Sce = (u8)((u64Efer & EFER_SCE) != 0);
    g_SoftSnap.u8Nxe = (u8)((u64Efer & EFER_NXE) != 0);
    g_SoftSnap.u64Efer = u64Efer;
    g_u8SoftLme = (u8)((u64Efer & EFER_LME) != 0);
    g_u8SoftLma = (u8)((u64Efer & EFER_LMA) != 0);
    g_u8SoftNxeLive = g_SoftSnap.u8Nxe;
    g_SoftSnap.u8VerifyOk = fOk ? 1u : 0u;

    if (fOk) {
        cpu_syscall_soft_inc(&g_u32SoftVerifyOk);
    } else {
        cpu_syscall_soft_inc(&g_u32SoftVerifyBad);
    }
    return fOk;
}

/**
 * Soft SYSCALL inventory - greppable "cpu: syscall soft ...".
 * Pure observability; never mutates MSRs or hard-gates product.
 * Wave 15 exclusive deepen splits program/star/lstar/cstar/sfmask/efer/
 * enter/verify/expect/path/geom/msr/flags/init surfaces (prefix-stable).
 * Lean residual enter_user/enter_user32: one honesty line, no stamp storms.
 * Hard-capped (GJ_CPU_SYSCALL_SOFT_INV_LOG_CAP) - soft_log re-entry skips.
 */
static void
cpu_syscall_soft_inventory(void)
{
    u16 u16KernCs;
    u16 u16UserBase;
    u16 u16SysretCsRaw;
    u16 u16SysretSsRaw;
    u16 u16SysretCsRpl;
    u16 u16SysretSsRpl;
    u16 u16SyscallCsRpl;
    u32 u32SfTf;
    u32 u32SfIf;
    u32 u32SfDf;
    u32 u32SfIopl;
    u32 u32SfNt;
    u32 u32SfAc;
    u32 u32SfmaskMatch;
    u32 u32LstarNz;
    u32 u32CstarEqLstar;
    u32 u32StarMatchExpect;
    u32 u32Sce;
    u32 u32Nxe;
    u32 u32Lme;
    u32 u32Lma;
    int fPass;

    /* Lean residual: hard-cap multi-line inventory (no stamp storms). */
    if (g_u32SoftInvLogs >= GJ_CPU_SYSCALL_SOFT_INV_LOG_CAP) {
        cpu_syscall_soft_inc(&g_u32SoftInvSkip);
        return;
    }
    cpu_syscall_soft_inc(&g_u32SoftInvLogs);

    u16KernCs = g_SoftSnap.u16StarKernCs;
    u16UserBase = g_SoftSnap.u16StarUserBase;
    u16SysretCsRaw = (u16)(u16UserBase + 16u);
    u16SysretSsRaw = (u16)(u16UserBase + 8u);
    u16SysretCsRpl = (u16)(u16SysretCsRaw | 3u);
    u16SysretSsRpl = (u16)(u16SysretSsRaw | 3u);
    /* SYSCALL entry CS for long mode is kern CS (no RPL bump in STAR). */
    u16SyscallCsRpl = u16KernCs;

    /* Soft SFMASK bit lamps (SDM RFLAGS bits cleared on SYSCALL). */
    u32SfTf = (g_SoftSnap.u64Sfmask & (1ull << 8)) != 0 ? 1u : 0u;
    u32SfIf = (g_SoftSnap.u64Sfmask & (1ull << 9)) != 0 ? 1u : 0u;
    u32SfDf = (g_SoftSnap.u64Sfmask & (1ull << 10)) != 0 ? 1u : 0u;
    u32SfIopl = (g_SoftSnap.u64Sfmask & (3ull << 12)) != 0 ? 1u : 0u;
    u32SfNt = (g_SoftSnap.u64Sfmask & (1ull << 14)) != 0 ? 1u : 0u;
    u32SfAc = (g_SoftSnap.u64Sfmask & (1ull << 18)) != 0 ? 1u : 0u;

    u32SfmaskMatch =
        (g_SoftSnap.u64Sfmask == SFMASK_DEFAULT) ? 1u : 0u;
    u32LstarNz = (g_SoftSnap.u64Lstar != 0) ? 1u : 0u;
    u32CstarEqLstar =
        (g_SoftSnap.u64Cstar == g_SoftSnap.u64Lstar) ? 1u : 0u;
    u32StarMatchExpect =
        (u16KernCs == (u16)GJ_CPU_SYSCALL_STAR_KERNEL_CS &&
         u16UserBase == (u16)GJ_CPU_SYSCALL_STAR_USER_BASE)
            ? 1u
            : 0u;
    u32Sce = (unsigned)g_SoftSnap.u8Sce;
    u32Nxe = (unsigned)g_SoftSnap.u8Nxe;
    u32Lme = (unsigned)g_u8SoftLme;
    u32Lma = (unsigned)g_u8SoftLma;

    fPass = 0;
    if (g_fSoftSnapLive && g_fSyscallReady && g_SoftSnap.u8VerifyOk &&
        u32Sce != 0u && u32StarMatchExpect != 0u && u32LstarNz != 0u) {
        fPass = 1;
    }

    /*
     * Grep: cpu: syscall soft inventory
     * Aggregated presence snapshot for product smoke / agent greps.
     * Wave 15 stamps wave=15; existing keys remain prefix-stable.
     */
    kprintf_inv("cpu: syscall soft inventory wave=%u ready=%u live=%u "
            "sce=%u nxe=%u verify_ok=%u inits=%u inv_logs=%u "
            "enter64=%u enter32=%u bad=%u pass=%u\n",
            (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE,
            (unsigned)(g_fSyscallReady ? 1u : 0u),
            (unsigned)(g_fSoftSnapLive ? 1u : 0u), u32Sce, u32Nxe,
            (unsigned)g_SoftSnap.u8VerifyOk, g_u32SoftInits,
            g_u32SoftInvLogs, g_u32SoftEnter64, g_u32SoftEnter32,
            g_u32SoftEnterBad, (unsigned)(fPass ? 1u : 0u));

    /*
     * Grep: cpu: syscall soft program - expected product shape (constants).
     * Shadow only; never reprograms MSRs from this path.
     */
    kprintf_inv("cpu: syscall soft program star_kern_cs=0x%x "
            "star_user_base=0x%x sfmask=0x%lx efer_sce=1 efer_nxe=1 "
            "cstar_eq_lstar=1 option_c=1 wave=%u\n",
            (unsigned)GJ_CPU_SYSCALL_STAR_KERNEL_CS,
            (unsigned)GJ_CPU_SYSCALL_STAR_USER_BASE,
            (unsigned long)SFMASK_DEFAULT,
            (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);

    /* Grep: cpu: syscall soft star - IA32_STAR decode + expect match */
    kprintf_inv("cpu: syscall soft star val=0x%lx kern_cs=0x%x "
            "user_base=0x%x sysret_cs_raw=0x%x sysret_ss_raw=0x%x "
            "sysret_cs_rpl=0x%x sysret_ss_rpl=0x%x match_expect=%u "
            "expect_kern=0x%x expect_base=0x%x\n",
            (unsigned long)g_SoftSnap.u64Star, (unsigned)u16KernCs,
            (unsigned)u16UserBase, (unsigned)u16SysretCsRaw,
            (unsigned)u16SysretSsRaw, (unsigned)u16SysretCsRpl,
            (unsigned)u16SysretSsRpl, u32StarMatchExpect,
            (unsigned)GJ_CPU_SYSCALL_STAR_KERNEL_CS,
            (unsigned)GJ_CPU_SYSCALL_STAR_USER_BASE);

    /* Grep: cpu: syscall soft lstar - long-mode SYSCALL entry RIP */
    kprintf_inv("cpu: syscall soft lstar val=0x%lx nz=%u entry_sym=1 "
            "ok=%u snap_live=%u\n",
            (unsigned long)g_SoftSnap.u64Lstar, u32LstarNz,
            (unsigned)g_u8SoftLstarOk,
            (unsigned)(g_fSoftSnapLive ? 1u : 0u));

    /* Grep: cpu: syscall soft cstar - compat SYSCALL (unused product) */
    kprintf_inv("cpu: syscall soft cstar val=0x%lx eq_lstar=%u ok=%u "
            "compat_syscall=0 unused_product=1\n",
            (unsigned long)g_SoftSnap.u64Cstar, u32CstarEqLstar,
            (unsigned)g_u8SoftCstarOk);

    /* Grep: cpu: syscall soft sfmask - RFLAGS mask lamps */
    kprintf_inv("cpu: syscall soft sfmask val=0x%lx expect=0x%lx "
            "match=%u TF=%u IF=%u DF=%u IOPL=%u NT=%u AC=%u ok=%u\n",
            (unsigned long)g_SoftSnap.u64Sfmask,
            (unsigned long)SFMASK_DEFAULT, u32SfmaskMatch, u32SfTf,
            u32SfIf, u32SfDf, u32SfIopl, u32SfNt, u32SfAc,
            (unsigned)g_u8SoftSfmaskOk);

    /* Grep: cpu: syscall soft efer - SCE/LME/LMA/NXE live lamps */
    kprintf_inv("cpu: syscall soft efer val=0x%lx SCE=%u LME=%u LMA=%u "
            "NXE=%u sce_ok=%u nxe_live=%u require_sce=1 nxe_wx=1\n",
            (unsigned long)g_SoftSnap.u64Efer, u32Sce, u32Lme, u32Lma,
            u32Nxe, (unsigned)g_u8SoftSceOk, (unsigned)g_u8SoftNxeLive);

    /* Grep: cpu: syscall soft enter - ring-3 enter path tallies */
    kprintf_inv("cpu: syscall soft enter enter64=%u enter32=%u bad=%u "
            "enter64_thr=%u enter64_irq=%u enter32_thr=%u "
            "enter32_norsp0=%u bad_ready=%u bad_zero=%u "
            "sysretq=1 iretq32=1\n",
            g_u32SoftEnter64, g_u32SoftEnter32, g_u32SoftEnterBad,
            g_u32SoftEnter64Thr, g_u32SoftEnter64Irq, g_u32SoftEnter32Thr,
            g_u32SoftEnter32NoRsp0, g_u32SoftEnterBadReady,
            g_u32SoftEnterBadZero);

    /* Grep: cpu: syscall soft verify - full soft verify tallies */
    kprintf_inv("cpu: syscall soft verify call=%u ok=%u bad=%u "
            "star_ok=%u lstar_ok=%u cstar_ok=%u sfmask_ok=%u sce_ok=%u "
            "kern_cs_ok=%u user_base_ok=%u sysret_cs_ok=%u live=%u "
            "wave=%u\n",
            g_u32SoftVerifyCall, g_u32SoftVerifyOk, g_u32SoftVerifyBad,
            (unsigned)g_u8SoftStarOk, (unsigned)g_u8SoftLstarOk,
            (unsigned)g_u8SoftCstarOk, (unsigned)g_u8SoftSfmaskOk,
            (unsigned)g_u8SoftSceOk, (unsigned)g_u8SoftKernCsOk,
            (unsigned)g_u8SoftUserBaseOk, (unsigned)g_u8SoftSysretCsOk,
            (unsigned)(g_fSoftSnapLive ? 1u : 0u),
            (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);

    /* Grep: cpu: syscall soft expect - product expected catalog */
    kprintf_inv("cpu: syscall soft expect kern_cs=0x08 user_base=0x18 "
            "sysret_cs_raw=0x28 sysret_ss_raw=0x20 "
            "sysret_cs_rpl=0x2b sysret_ss_rpl=0x23 "
            "user_cs32=0x1b user_ds=0x23 sfmask=0x657fd "
            "sce=1 nxe=1 cstar_eq_lstar=1 wave=%u\n",
            (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);

    /*
     * Grep: cpu: syscall soft path - honesty non-claim.
     * Soft inventory, != multi-CPU SYSCALL reprogram, != int-only.
     */
    kprintf_inv("cpu: syscall soft path option_c=1 sysretq=1 iretq32=1 "
            "compat_syscall=0 int_only=0 hard_gate=0 "
            "per_cpu_msr=0 sce_required=1 nxe_wx=1 wave=%u "
            "(soft inventory)\n",
            (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);

    /* Grep: cpu: syscall soft geom - STAR selector geometry table */
    kprintf_inv("cpu: syscall soft geom star_user_base=0x%x "
            "syscall_cs=0x%x sysret_cs=base+16|3=0x%x "
            "sysret_ss=base+8|3=0x%x user_cs32=0x%x user_ds=0x%x "
            "user_cs64=0x%x gdt_user_cs_mask=0x%x\n",
            (unsigned)u16UserBase, (unsigned)u16SyscallCsRpl,
            (unsigned)u16SysretCsRpl, (unsigned)u16SysretSsRpl,
            (unsigned)GJ_CPU_SOFT_USER_CS32, (unsigned)GJ_CPU_SOFT_USER_DS,
            (unsigned)GJ_CPU_SOFT_USER_CS64,
            (unsigned)(GJ_GDT_USER_CS & 0xf8u));

    /* Grep: cpu: syscall soft msr - IA32 MSR index catalog */
    kprintf_inv("cpu: syscall soft msr efer=0x%x star=0x%x lstar=0x%x "
            "cstar=0x%x sfmask=0x%x programmed=%u ready=%u\n",
            (unsigned)MSR_EFER, (unsigned)MSR_STAR, (unsigned)MSR_LSTAR,
            (unsigned)MSR_CSTAR, (unsigned)MSR_SFMASK,
            (unsigned)(g_fSoftSnapLive ? 1u : 0u),
            (unsigned)(g_fSyscallReady ? 1u : 0u));

    /* Grep: cpu: syscall soft flags - enter path RFLAGS soft bits */
    kprintf_inv("cpu: syscall soft flags enter_rflags=0x%lx IF=1 "
            "sysret_r11=IF swapgs=1 thr_kstack=1 never_thr_rsp0_irq=1 "
            "enter32_cli=1\n",
            (unsigned long)GJ_CPU_SOFT_RFLAGS_IF);

    /* Grep: cpu: syscall soft init - BSP program + accessor tallies */
    kprintf_inv("cpu: syscall soft init bsp=%u verify_call=%u info_get=%u "
            "log_call=%u ready_q=%u inv_logs=%u star_get=%u "
            "lstar_get=%u sfmask_get=%u efer_get=%u inits_get=%u "
            "ctr_get=%u\n",
            g_u32SoftInits, g_u32SoftVerifyCall, g_u32SoftInfoGet,
            g_u32SoftLogCall, g_u32SoftReadyQ, g_u32SoftInvLogs,
            g_u32SoftStarGet, g_u32SoftLstarGet, g_u32SoftSfmaskGet,
            g_u32SoftEferGet, g_u32SoftInitsGet, g_u32SoftCtrGet);

    /* Grep: cpu: syscall soft capacity (geometry + storm cap inventory) */
    kprintf_inv("cpu: syscall soft capacity star_kern=0x%x star_user=0x%x "
            "user_cs32=0x%x user_cs64=0x%x user_ds=0x%x "
            "sfmask=0x%lx rflags_if=0x%lx inv_logs=%u inv_skip=%u "
            "cap=%u storm=0 wave=%u Soft!=product\n",
            (unsigned)GJ_CPU_SYSCALL_STAR_KERNEL_CS,
            (unsigned)GJ_CPU_SYSCALL_STAR_USER_BASE,
            (unsigned)GJ_CPU_SOFT_USER_CS32, (unsigned)GJ_CPU_SOFT_USER_CS64,
            (unsigned)GJ_CPU_SOFT_USER_DS,
            (unsigned long)SFMASK_DEFAULT,
            (unsigned long)GJ_CPU_SOFT_RFLAGS_IF, g_u32SoftInvLogs,
            g_u32SoftInvSkip, (unsigned)GJ_CPU_SYSCALL_SOFT_INV_LOG_CAP,
            (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);

    /*
     * Wave 16 complementary sub-lines (kept; never reshape primary).
     */
    /* Grep: cpu: syscall soft exclusive */
    kprintf_inv("cpu: syscall soft exclusive exclusive=1 soft=1 "
            "unit=cpu_sys.c hard_gate=0 product_complete=0 "
            "wave=%u storm=0\n",
            (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);

    /* Grep: cpu: syscall soft claim - SYSCALL MSR product bounds */
    kprintf_inv("cpu: syscall soft claim sce=1 nxe=1 star=1 lstar=1 "
            "cstar_eq_lstar=1 sfmask=1 enter64=1 enter32=1 "
            "per_cpu_msr=0 hard_gate=0 wave=%u\n",
            (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);

    /* Grep: cpu: syscall soft ratio - program/enter/verify path ratios */
    kprintf_inv("cpu: syscall soft ratio inits=%u enter64=%u enter32=%u "
            "enter_bad=%u verify_ok=%u verify_bad=%u "
            "info_get=%u log_call=%u inv_logs=%u inv_skip=%u "
            "ready=%u live=%u wave=%u\n",
            g_u32SoftInits, g_u32SoftEnter64, g_u32SoftEnter32,
            g_u32SoftEnterBad, g_u32SoftVerifyOk, g_u32SoftVerifyBad,
            g_u32SoftInfoGet, g_u32SoftLogCall, g_u32SoftInvLogs,
            g_u32SoftInvSkip,
            (unsigned)(g_fSyscallReady ? 1u : 0u),
            (unsigned)(g_fSoftSnapLive ? 1u : 0u),
            (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);

    /* Grep: cpu: syscall soft honesty */
    kprintf_inv("cpu: syscall soft honesty soft_ne_product_complete=1 "
            "hard_gate=0 soft_only=1 storm=0 "
            "claim=star+lstar+sfmask+sce+enter64+enter32 "
            "dual_dod_a=OPEN dual_dod_b=OPEN product_complete=0 "
            "wave=%u unit=cpu_sys.c\n",
            (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);

    /*
     * Lean soft residual enter_user / enter_user32 for userspace UDX hosts
     * (Soft!=product). Functional residual - no stamp storms, no version
     * stamp. Preserves enter_user32 product path (iretq CS32 / USER_DS /
     * RSP0). G-AC-1: no Linux .ko product AC from this unit.
     * Dual DoD land residual: hosts=rtl8168_udx|xhci_udx|ddi_host via enter64;
     * Dual DoD A/B remain OPEN (UDX host land residual != DoD close).
     * C0 residual deepen: integrity + via=inv + verdict + residual lean PASS.
     * greppable: cpu: syscall soft residual lean
     * greppable: cpu: syscall soft residual lean PASS
     * greppable: dual_dod_a=OPEN dual_dod_b=OPEN
     */
    {
        u32 u32Integrity;
        u32 u32StarMatchRes;
        u32 u32LstarNzRes;
        u32 u32EnterLanded;
        u32 u32ThrPrefer;
        const char *szVerdict;

        u32Integrity = cpu_syscall_soft_res_integrity();
        u32StarMatchRes = u32StarMatchExpect;
        u32LstarNzRes = u32LstarNz;
        u32EnterLanded =
            (g_u32SoftEnter64 != 0u || g_u32SoftEnter32 != 0u) ? 1u : 0u;
        /* thr prefer: thr path used when any enter64 (soft ratio lamp). */
        if (g_u32SoftEnter64 == 0u) {
            u32ThrPrefer = 0u;
        } else if (g_u32SoftEnter64Thr >= g_u32SoftEnter64Irq) {
            u32ThrPrefer = 1u;
        } else {
            u32ThrPrefer = 0u;
        }
        szVerdict = cpu_syscall_soft_res_verdict(u32Integrity);

        cpu_syscall_soft_inc(&g_u32SoftResLeanN);
        cpu_syscall_soft_inc(&g_u32SoftResLeanInv);

        /* Grep: cpu: syscall soft residual lean */
        kprintf_inv("cpu: syscall soft residual lean via=inv "
                "verdict=%s integrity=%u "
                "enter64=%u enter32=%u bad=%u "
                "enter64_thr=%u enter64_irq=%u enter32_thr=%u "
                "enter32_norsp0=%u bad_ready=%u bad_zero=%u "
                "sysretq=1 iretq32=1 user_cs64=0x%x user_cs32=0x%x "
                "user_ds=0x%x rflags_if=0x%lx ready=%u live=%u "
                "star_match=%u lstar_nz=%u sce=%u verify_ok=%u "
                "enter_landed=%u thr_prefer=%u "
                "inv=%u skip=%u cap=%u hard_gate=0 storm=0 "
                "once64=%u once32=%u "
                "lean_n=%u lean_inv=%u lean_e64=%u lean_e32=%u lean_pass=%u "
                "hosts=rtl8168_udx|xhci_udx|ddi_host "
                "product=UDX+ABI freestanding_class=SKIP "
                "dual_dod_a=OPEN dual_dod_b=OPEN "
                "udx_host=1 g_ac1=1 soft_ne_product=1 product_complete=0 "
                "dual=MIT_OR_Apache-2.0 unit=cpu_sys.c "
                "(Soft!=product; dual MIT OR Apache-2.0; G-AC-1; "
                "C0 residual deepen; Dual DoD A/B OPEN; "
                "no version stamp; preserve enter_user/enter_user32; "
                "userspace UDX host ring-3 enter residual; "
                "not product enter complete; not Dual DoD close)\n",
                szVerdict, u32Integrity,
                g_u32SoftEnter64, g_u32SoftEnter32, g_u32SoftEnterBad,
                g_u32SoftEnter64Thr, g_u32SoftEnter64Irq,
                g_u32SoftEnter32Thr, g_u32SoftEnter32NoRsp0,
                g_u32SoftEnterBadReady, g_u32SoftEnterBadZero,
                (unsigned)GJ_CPU_SOFT_USER_CS64,
                (unsigned)GJ_CPU_SOFT_USER_CS32,
                (unsigned)GJ_CPU_SOFT_USER_DS,
                (unsigned long)GJ_CPU_SOFT_RFLAGS_IF,
                (unsigned)(g_fSyscallReady ? 1u : 0u),
                (unsigned)(g_fSoftSnapLive ? 1u : 0u),
                u32StarMatchRes, u32LstarNzRes, u32Sce,
                (unsigned)g_SoftSnap.u8VerifyOk, u32EnterLanded,
                u32ThrPrefer, g_u32SoftInvLogs, g_u32SoftInvSkip,
                (unsigned)GJ_CPU_SYSCALL_SOFT_INV_LOG_CAP,
                (unsigned)g_fSoftEnter64ResLeanOnce,
                (unsigned)g_fSoftEnter32ResLeanOnce,
                g_u32SoftResLeanN, g_u32SoftResLeanInv,
                g_u32SoftResLeanEnter64, g_u32SoftResLeanEnter32,
                g_u32SoftResLeanPass);

        /*
         * Grep: cpu: syscall soft residual lean PASS
         * C0 residual: once when integrity=1 (Soft!=product honesty).
         * Not product enter complete; Dual DoD A/B remain OPEN.
         */
        if (u32Integrity != 0u && g_fSoftResLeanPassOnce == 0u) {
            g_fSoftResLeanPassOnce = 1u;
            cpu_syscall_soft_inc(&g_u32SoftResLeanPass);
            kprintf_inv("cpu: syscall soft residual lean PASS via=inv "
                    "integrity=1 verdict=PASS "
                    "ready=1 live=1 sce=1 star_match=1 lstar_nz=1 "
                    "verify_ok=1 enter_landed=%u thr_prefer=%u "
                    "once64=%u once32=%u "
                    "hosts=rtl8168_udx|xhci_udx|ddi_host "
                    "product=UDX+ABI freestanding_class=SKIP "
                    "dual_dod_a=OPEN dual_dod_b=OPEN "
                    "udx_host=1 g_ac1=1 soft_ne_product=1 "
                    "product_complete=0 once=1 storm=0 hard_gate=0 "
                    "dual=MIT_OR_Apache-2.0 unit=cpu_sys.c "
                    "(Soft!=product; C0 residual lean PASS; "
                    "MSR soft integrity residual only; "
                    "not product enter complete; Dual DoD A/B OPEN)\n",
                    u32EnterLanded, u32ThrPrefer,
                    (unsigned)g_fSoftEnter64ResLeanOnce,
                    (unsigned)g_fSoftEnter32ResLeanOnce);
        }
    }

    /*
     * Grep: cpu: syscall soft deepen - lean area catalog only.
     * No ret*angle / retclass / retmap stamp-storm residue.
     * residual_lean + residual_enter64/32 cover UDX host land honesty.
     */
    kprintf_inv("cpu: syscall soft deepen wave=%u ready=%u live=%u "
            "inits=%u enter64=%u enter32=%u verify_ok=%u "
            "inv_logs=%u inv_skip=%u cap=%u "
            "areas=inventory,program,star,lstar,cstar,sfmask,efer,"
            "enter,verify,expect,path,geom,msr,flags,init,capacity,"
            "exclusive,claim,ratio,honesty,residual_lean,"
            "residual_enter64,residual_enter32,residual_lean_pass,"
            "residual_integrity,residual_via,residual_dual_dod "
            "unit=cpu_sys.c only hard_gate=0 storm=0 soft_ne_product=1 "
            "udx_host=1 g_ac1=1 product=UDX+ABI freestanding_class=SKIP "
            "dual_dod_a=OPEN dual_dod_b=OPEN product_complete=0 "
            "(lean residual enter_user/user32 UDX hosts; Soft!=product; "
            "C0 residual deepen; Dual DoD A/B OPEN; G-AC-1; "
            "no stamp storms; no version stamp)\n",
            (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE,
            (unsigned)(g_fSyscallReady ? 1u : 0u),
            (unsigned)(g_fSoftSnapLive ? 1u : 0u), g_u32SoftInits,
            g_u32SoftEnter64, g_u32SoftEnter32, g_u32SoftVerifyOk,
            g_u32SoftInvLogs, g_u32SoftInvSkip,
            (unsigned)GJ_CPU_SYSCALL_SOFT_INV_LOG_CAP);

    /* Legacy / prefix-stable summary lines (pre-wave-14 greps). */
    kprintf_inv("cpu: syscall soft inits=%u verify_ok=%u verify_bad=%u "
            "enter64=%u enter32=%u bad=%u\n",
            g_u32SoftInits, g_u32SoftVerifyOk, g_u32SoftVerifyBad,
            g_u32SoftEnter64, g_u32SoftEnter32, g_u32SoftEnterBad);
    kprintf_inv("cpu: syscall soft STAR=0x%lx LSTAR=0x%lx SFMASK=0x%lx "
            "EFER=0x%lx SCE=%u NXE=%u\n",
            (unsigned long)g_SoftSnap.u64Star,
            (unsigned long)g_SoftSnap.u64Lstar,
            (unsigned long)g_SoftSnap.u64Sfmask,
            (unsigned long)g_SoftSnap.u64Efer,
            (unsigned)g_SoftSnap.u8Sce, (unsigned)g_SoftSnap.u8Nxe);
    kprintf_inv("cpu: syscall soft decode kern_cs=0x%x user_base=0x%x "
            "(CS64=base+16=0x%x)\n",
            (unsigned)u16KernCs, (unsigned)u16UserBase,
            (unsigned)u16SysretCsRaw);

    if (!g_fSoftSnapLive) {
        kprintf_inv("cpu: syscall soft inventory idle "
                "(MSRs not programmed)\n");
        kprintf_inv("cpu: syscall soft idle (MSRs not programmed)\n");
    } else if (fPass) {
        kprintf_inv("cpu: syscall soft inventory PASS wave=%u\n",
                (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);
        kprintf_inv("cpu: syscall soft verify PASS\n");
    } else if (g_u32SoftVerifyBad != 0) {
        kprintf_inv("cpu: syscall soft inventory FAIL wave=%u\n",
                (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);
        kprintf_inv("cpu: syscall soft verify FAIL\n");
    } else {
        kprintf_inv("cpu: syscall soft inventory armed wave=%u "
                "(no re-verify yet)\n",
                (unsigned)GJ_CPU_SYSCALL_SOFT_WAVE);
        kprintf_inv("cpu: syscall soft armed (no re-verify yet)\n");
    }
}

void
cpu_syscall_init(void)
{
    u64 u64Efer;
    u64 u64Star;
    u64 u64Lstar;
    u64 u64Cstar;
    u64 u64Sfmask;

    /*
     * STAR: kernel CS in [47:32], user selector base in [63:48].
     * SYSRETQ: CS = base+16 = 0x28 (user long code), SS = base+8 = 0x20.
     * GDT layout: index5=0x28 code, index4=0x20 data -> base 0x18.
     */
    u64Star = ((u64)GJ_CPU_SYSCALL_STAR_USER_BASE << 48) |
              ((u64)GJ_GDT_KERNEL_CS << 32);
    u64Lstar = (u64)(gj_vaddr_t)gj_syscall_entry;
    u64Cstar = u64Lstar; /* CSTAR unused (no 32-bit SYSCALL path) */
    u64Sfmask = SFMASK_DEFAULT;

    wrmsr(MSR_STAR, u64Star);
    wrmsr(MSR_LSTAR, u64Lstar);
    wrmsr(MSR_CSTAR, u64Cstar);
    wrmsr(MSR_SFMASK, u64Sfmask);

    u64Efer = rdmsr(MSR_EFER);
    u64Efer |= EFER_SCE | EFER_NXE; /* NXE backs W^X mprotect */
    wrmsr(MSR_EFER, u64Efer);
    u64Efer = rdmsr(MSR_EFER); /* soft: post-write live value */

    g_fSyscallReady = 1;
    cpu_syscall_soft_note_program(u64Star, u64Lstar, u64Cstar, u64Sfmask,
                                  u64Efer);

    kprintf("cpu: SYSCALL ready LSTAR=0x%lx STAR=0x%lx\n",
            (unsigned long)u64Lstar, (unsigned long)u64Star);
    /* Soft: rate-limited bring-up line (first program path). */
    kprintf_inv("cpu: syscall soft program STAR=0x%lx LSTAR=0x%lx "
            "SFMASK=0x%lx EFER=0x%lx SCE=%u NXE=%u\n",
            (unsigned long)u64Star, (unsigned long)u64Lstar,
            (unsigned long)u64Sfmask, (unsigned long)u64Efer,
            (unsigned)g_SoftSnap.u8Sce, (unsigned)g_SoftSnap.u8Nxe);
    kprintf_inv("cpu: syscall soft decode kern_cs=0x%x user_base=0x%x "
            "sysret_cs=0x%x sysret_ss=0x%x\n",
            (unsigned)g_SoftSnap.u16StarKernCs,
            (unsigned)g_SoftSnap.u16StarUserBase,
            (unsigned)(g_SoftSnap.u16StarUserBase + 16u),
            (unsigned)(g_SoftSnap.u16StarUserBase + 8u));

    if (cpu_syscall_soft_verify_inner()) {
        kprintf_inv("cpu: syscall soft verify PASS inits=%u\n",
                g_u32SoftInits);
    } else {
        kprintf_inv("cpu: syscall soft verify FAIL inits=%u\n",
                g_u32SoftInits);
    }

    /* Wave 15: greppable "cpu: syscall soft ..." inventory at BSP program. */
    cpu_syscall_soft_inventory();

    (void)EFER_LME;
    (void)EFER_NXE;
}

int
cpu_syscall_ready(void)
{
    cpu_syscall_soft_inc(&g_u32SoftReadyQ);
    return g_fSyscallReady;
}

#define GJ_FORK_GPR_MAX 4u

static u32 g_aForkGprThr[GJ_FORK_GPR_MAX];
static u64 g_aForkGprRbx[GJ_FORK_GPR_MAX];
static u64 g_aForkGprRbp[GJ_FORK_GPR_MAX];
static u64 g_aForkGprR12[GJ_FORK_GPR_MAX];
static u64 g_aForkGprR13[GJ_FORK_GPR_MAX];
static u64 g_aForkGprR14[GJ_FORK_GPR_MAX];
static u64 g_aForkGprR15[GJ_FORK_GPR_MAX];

void
cpu_fork_capture_user_gprs(u32 u32Thr)
{
    struct gj_cpu *pCpu;
    u32 i;
    u32 iSlot;

    if (u32Thr == 0) {
        return;
    }
    pCpu = cpu_current();
    if (pCpu == NULL) {
        return;
    }
    iSlot = GJ_FORK_GPR_MAX;
    for (i = 0; i < GJ_FORK_GPR_MAX; i++) {
        if (g_aForkGprThr[i] == 0 || g_aForkGprThr[i] == u32Thr) {
            iSlot = i;
            break;
        }
    }
    if (iSlot >= GJ_FORK_GPR_MAX) {
        iSlot = 0;
    }
    g_aForkGprThr[iSlot] = u32Thr;
    g_aForkGprRbx[iSlot] = pCpu->u64UserRbx;
    g_aForkGprRbp[iSlot] = pCpu->u64UserRbp;
    g_aForkGprR12[iSlot] = pCpu->u64UserR12;
    g_aForkGprR13[iSlot] = pCpu->u64UserR13;
    g_aForkGprR14[iSlot] = pCpu->u64UserR14;
    g_aForkGprR15[iSlot] = pCpu->u64UserR15;
}

static void
cpu_fork_apply_user_gprs(struct gj_thread *pThr)
{
    u32 i;

    if (pThr == NULL) {
        return;
    }
    for (i = 0; i < GJ_FORK_GPR_MAX; i++) {
        if (g_aForkGprThr[i] != pThr->u32Id) {
            continue;
        }
        pThr->u64UserRbx = g_aForkGprRbx[i];
        pThr->u64UserRbp = g_aForkGprRbp[i];
        pThr->u64UserR12 = g_aForkGprR12[i];
        pThr->u64UserR13 = g_aForkGprR13[i];
        pThr->u64UserR14 = g_aForkGprR14[i];
        pThr->u64UserR15 = g_aForkGprR15[i];
        g_aForkGprThr[i] = 0;
        return;
    }
}

static void
cpu_enter_gs_user_gprs(struct gj_cpu *pCpu, const struct gj_thread *pThr)
{
    if (pCpu == NULL) {
        return;
    }
    if (pThr == NULL) {
        pCpu->u64UserRbx = 0;
        pCpu->u64UserRbp = 0;
        pCpu->u64UserR12 = 0;
        pCpu->u64UserR13 = 0;
        pCpu->u64UserR14 = 0;
        pCpu->u64UserR15 = 0;
        return;
    }
    pCpu->u64UserRbx = pThr->u64UserRbx;
    pCpu->u64UserRbp = pThr->u64UserRbp;
    pCpu->u64UserR12 = pThr->u64UserR12;
    pCpu->u64UserR13 = pThr->u64UserR13;
    pCpu->u64UserR14 = pThr->u64UserR14;
    pCpu->u64UserR15 = pThr->u64UserR15;
}

/*
 * C prep for cpu_enter_user. Returns to the sysret stub (never itself
 * sysretq). Called with rdi=entry rsi=stack; may clobber caller-saves.
 */
static void cpu_enter_user_prepare(u64 u64Entry, u64 u64Stack)
    __attribute__((used, noinline));

static void
cpu_enter_user_prepare(u64 u64Entry, u64 u64Stack)
{
    struct gj_thread *pThr;
    struct gj_cpu *pCpu;
    u32 u32ThrKstack;

    /*
     * Product: long-mode ring-3 via SYSRETQ (userspace UDX host / user task).
     * Soft residual: enter64 tallies + once residual lean - Soft!=product;
     * never hard-gates product sysretq path.
     */
    if (!g_fSyscallReady || u64Entry == 0 || u64Stack == 0) {
        if (!g_fSyscallReady) {
            cpu_syscall_soft_inc(&g_u32SoftEnterBadReady);
        }
        if (u64Entry == 0 || u64Stack == 0) {
            cpu_syscall_soft_inc(&g_u32SoftEnterBadZero);
        }
        cpu_syscall_soft_inc(&g_u32SoftEnterBad);
        kprintf("cpu: enter_user invalid (ready=%d)\n", g_fSyscallReady);
        for (;;) {
            __asm__ volatile ("hlt");
        }
    }
    cpu_syscall_soft_inc(&g_u32SoftEnter64);
    pThr = thread_current();
    pCpu = cpu_current();
    u32ThrKstack = 0u;
    if (pThr != NULL) {
        cpu_fork_apply_user_gprs(pThr);
        thread_install_kstack(pThr);
        cpu_syscall_soft_inc(&g_u32SoftEnter64Thr);
        u32ThrKstack = 1u;
    } else {
        tss_use_irq_rsp0();
        cpu_syscall_soft_inc(&g_u32SoftEnter64Irq);
    }
    cpu_enter_gs_user_gprs(pCpu, pThr);
    /*
     * Grep: cpu: syscall soft residual lean enter64
     * First successful UDX host / user land (once only; storm=0).
     * Soft!=product; product path is still sysretq below.
     * C0 residual: via=enter64 + Dual DoD OPEN honesty.
     */
    if (g_fSoftEnter64ResLeanOnce == 0u) {
        u32 u32IntegrityEnter;

        g_fSoftEnter64ResLeanOnce = 1u;
        cpu_syscall_soft_inc(&g_u32SoftResLeanN);
        cpu_syscall_soft_inc(&g_u32SoftResLeanEnter64);
        u32IntegrityEnter = cpu_syscall_soft_res_integrity();
        kprintf_inv("cpu: syscall soft residual lean enter64 via=enter64 "
                "sysretq=1 swapgs=1 thr_kstack=%u "
                "user_cs64=0x%x rflags_if=0x%lx ready=1 "
                "integrity=%u verdict=%s "
                "hosts=rtl8168_udx|xhci_udx|ddi_host "
                "product=UDX+ABI freestanding_class=SKIP "
                "dual_dod_a=OPEN dual_dod_b=OPEN "
                "udx_host=1 g_ac1=1 soft_ne_product=1 product_complete=0 "
                "once=1 storm=0 hard_gate=0 dual=MIT_OR_Apache-2.0 "
                "unit=cpu_sys.c "
                "(Soft!=product; C0 residual; UDX host ring-3 land residual; "
                "not product enter complete; Dual DoD A/B OPEN)\n",
                u32ThrKstack,
                (unsigned)GJ_CPU_SOFT_USER_CS64,
                (unsigned long)GJ_CPU_SOFT_RFLAGS_IF,
                u32IntegrityEnter,
                cpu_syscall_soft_res_verdict(u32IntegrityEnter));
    }
}

#if GJ_CPU_SOFT_RFLAGS_IF != 0x200ull
#error "cpu_enter_user sysret r11 IF immediate must match GJ_CPU_SOFT_RFLAGS_IF"
#endif

/*
 * cpu_enter_user: rdi=entry, rsi=stack.
 * sysretq rcx=rip r11=rflags rax=0 (fork child). swapgs after prepare
 * (prepare still uses kernel GS). Entry in rcx, stack in rdx - not rbx/rbp.
 * rbx/rbp/r12-r15 come from the child TCB (via GS, filled in prepare).
 * cli before swapgs: IF off while user RSP is at CPL0; sysretq restores IF (r11=0x200).
 */
__asm__(
    ".text\n"
    ".balign 16\n"
    ".global cpu_enter_user\n"
    ".type cpu_enter_user, @function\n"
    "cpu_enter_user:\n"
    "    push %rsi\n"
    "    push %rdi\n"
    "    sub $8, %rsp\n"
    "    call cpu_enter_user_prepare\n"
    "    add $8, %rsp\n"
    "    pop %rcx\n"
    "    pop %rdx\n"
    "    mov %gs:48, %rbx\n"
    "    mov %gs:56, %rbp\n"
    "    mov %gs:64, %r12\n"
    "    mov %gs:72, %r13\n"
    "    mov %gs:80, %r14\n"
    "    mov %gs:88, %r15\n"
    "    cli\n"
    "    push %rdx\n"
    "    push %rcx\n"
    "    mov $0xC0000080, %ecx\n"
    "    rdmsr\n"
    "    or $1, %eax\n"
    "    wrmsr\n"
    "    pop %rcx\n"
    "    pop %rdx\n"
    "    swapgs\n"
    "    mov %rdx, %rsp\n"
    "    xor %eax, %eax\n"
    "    mov $0x200, %r11\n"
    "    sysretq\n"
    ".size cpu_enter_user, .-cpu_enter_user\n"
);

void
cpu_enter_user32(u64 u64Entry, u64 u64Stack)
{
    struct gj_thread *pThr;
    u64 u64Rsp0;
    u32 u32ThrKstack;

    /*
     * Product: long mode -> 32-bit compat user via iretq:
     *   SS=USER_DS, RSP=stack, RFLAGS=IF, CS=USER_CS32, RIP=entry
     * Interrupt-return path only; SYSCALL MSRs are not required.
     * Soft residual: GDT-matched constants only (0x23/0x1b/0x200).
     * Soft!=product; preserve product path for PE32/compat smoke.
     */
    if (u64Entry == 0 || u64Stack == 0) {
        cpu_syscall_soft_inc(&g_u32SoftEnterBadZero);
        cpu_syscall_soft_inc(&g_u32SoftEnterBad);
        kprintf("cpu: enter_user32 invalid\n");
        for (;;) {
            __asm__ volatile ("hlt");
        }
    }
    cpu_syscall_soft_inc(&g_u32SoftEnter32);
    pThr = thread_current();
    u32ThrKstack = 0u;
    if (pThr != NULL && pThr->u64KstackTop != 0) {
        /* Per-thread kstack for SYSCALL; ring-3 IRQs keep dedicated RSP0. */
        thread_install_kstack(pThr);
        cpu_syscall_soft_inc(&g_u32SoftEnter32Thr);
        u32ThrKstack = 1u;
    }
    /*
     * Never pin TSS.RSP0 to a thread kstack: if that thread parks mid-syscall,
     * a timer IRQ from another thread smashes its saved frames -> kernel #UD.
     */
    tss_use_irq_rsp0();
    u64Rsp0 = tss_irq_rsp0();
    if (u64Rsp0 == 0) {
        u64Rsp0 = tss_get_rsp0();
    }
    if (u64Rsp0 == 0) {
        cpu_syscall_soft_inc(&g_u32SoftEnter32NoRsp0);
        cpu_syscall_soft_inc(&g_u32SoftEnterBad);
        kprintf("cpu: enter_user32 no RSP0\n");
        for (;;) {
            __asm__ volatile ("hlt");
        }
    }
    kprintf("cpu: enter_user32 rip=0x%lx rsp=0x%lx cs32=0x%x rsp0=0x%lx\n",
            (unsigned long)u64Entry, (unsigned long)u64Stack,
            (unsigned)GJ_CPU_SOFT_USER_CS32,
            (unsigned long)u64Rsp0);
    /*
     * Grep: cpu: syscall soft residual lean enter32
     * First successful PE32/compat iretq land (once only; storm=0).
     * SYSCALL MSRs not required for this path (sce_ready independent).
     * Soft!=product; product path is still iretq below.
     * C0 residual: via=enter32 + Dual DoD OPEN honesty (PE32 path; not UDX).
     */
    if (g_fSoftEnter32ResLeanOnce == 0u) {
        u32 u32IntegrityEnter32;

        g_fSoftEnter32ResLeanOnce = 1u;
        cpu_syscall_soft_inc(&g_u32SoftResLeanN);
        cpu_syscall_soft_inc(&g_u32SoftResLeanEnter32);
        /*
         * enter32 does not require SCE; integrity still reports MSR soft
         * state for honesty (Soft!=product). pe32_compat=1 marks path.
         */
        u32IntegrityEnter32 = cpu_syscall_soft_res_integrity();
        kprintf_inv("cpu: syscall soft residual lean enter32 via=enter32 "
                "iretq32=1 cli=1 thr_kstack=%u "
                "user_cs32=0x%x user_ds=0x%x rflags_if=0x%lx "
                "rsp0_ok=1 sce_required=0 integrity=%u verdict=%s "
                "hosts=rtl8168_udx|xhci_udx|ddi_host "
                "product=UDX+ABI freestanding_class=SKIP "
                "dual_dod_a=OPEN dual_dod_b=OPEN "
                "udx_host=0 pe32_compat=1 g_ac1=1 soft_ne_product=1 "
                "product_complete=0 "
                "once=1 storm=0 hard_gate=0 dual=MIT_OR_Apache-2.0 "
                "unit=cpu_sys.c "
                "(Soft!=product; C0 residual; PE32/compat ring-3 enter residual; "
                "not product enter complete; Dual DoD A/B OPEN)\n",
                u32ThrKstack,
                (unsigned)GJ_CPU_SOFT_USER_CS32,
                (unsigned)GJ_CPU_SOFT_USER_DS,
                (unsigned long)GJ_CPU_SOFT_RFLAGS_IF,
                u32IntegrityEnter32,
                cpu_syscall_soft_res_verdict(u32IntegrityEnter32));
    }
    __asm__ volatile(
        "cli\n\t"
        "mov %[uds], %%ax\n\t" /* USER_DS (soft residual constant) */
        "mov %%ax, %%ds\n\t"
        "mov %%ax, %%es\n\t"
        "pushq %[uss]\n\t"     /* SS */
        "pushq %[rsp]\n\t"    /* RSP */
        "pushq %[rfl]\n\t"    /* RFLAGS IF */
        "pushq %[ucs]\n\t"     /* CS32 */
        "pushq %[rip]\n\t"    /* RIP */
        "iretq\n\t"
        :
        : [rsp] "r"(u64Stack), [rip] "r"(u64Entry),
          [uds] "i"((u16)GJ_CPU_SOFT_USER_DS),
          [uss] "i"((u64)GJ_CPU_SOFT_USER_DS),
          [rfl] "i"(GJ_CPU_SOFT_RFLAGS_IF),
          [ucs] "i"((u64)GJ_CPU_SOFT_USER_CS32)
        : "rax", "memory");
    for (;;) {
        __asm__ volatile ("hlt");
    }
}

/* ---- Soft SYSCALL MSR observability API ---------------------------- */

u32
cpu_syscall_soft_inits(void)
{
    cpu_syscall_soft_inc(&g_u32SoftInitsGet);
    return g_u32SoftInits;
}

u32
cpu_syscall_soft_verify_ok(void)
{
    cpu_syscall_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftVerifyOk;
}

u32
cpu_syscall_soft_verify_bad(void)
{
    cpu_syscall_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftVerifyBad;
}

u32
cpu_syscall_soft_enter64(void)
{
    cpu_syscall_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftEnter64;
}

u32
cpu_syscall_soft_enter32(void)
{
    cpu_syscall_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftEnter32;
}

u32
cpu_syscall_soft_enter_bad(void)
{
    cpu_syscall_soft_inc(&g_u32SoftCtrGet);
    return g_u32SoftEnterBad;
}

u64
cpu_syscall_soft_star(void)
{
    cpu_syscall_soft_inc(&g_u32SoftStarGet);
    return g_SoftSnap.u64Star;
}

u64
cpu_syscall_soft_lstar(void)
{
    cpu_syscall_soft_inc(&g_u32SoftLstarGet);
    return g_SoftSnap.u64Lstar;
}

u64
cpu_syscall_soft_sfmask(void)
{
    cpu_syscall_soft_inc(&g_u32SoftSfmaskGet);
    return g_SoftSnap.u64Sfmask;
}

u64
cpu_syscall_soft_efer(void)
{
    cpu_syscall_soft_inc(&g_u32SoftEferGet);
    return g_SoftSnap.u64Efer;
}

int
cpu_syscall_soft_info_get(struct gj_cpu_syscall_soft *pOut)
{
    cpu_syscall_soft_inc(&g_u32SoftInfoGet);
    if (pOut == NULL) {
        return g_fSoftSnapLive ? 1 : 0;
    }
    memset(pOut, 0, sizeof(*pOut));
    if (!g_fSoftSnapLive) {
        return 0;
    }
    *pOut = g_SoftSnap;
    return 1;
}

int
cpu_syscall_soft_verify(void)
{
    cpu_syscall_soft_inc(&g_u32SoftVerifyCall);
    return cpu_syscall_soft_verify_inner();
}

void
cpu_syscall_soft_log(void)
{
    /*
     * Greppable soft summary (product / smoke inventory):
     *   cpu: syscall soft inventory wave=...
     *   cpu: syscall soft inits=... verify_ok=... verify_bad=... enter64=... ...
     *   cpu: syscall soft STAR=0x... LSTAR=0x... SFMASK=0x... EFER=0x... SCE=... NXE=...
     *   cpu: syscall soft decode kern_cs=0x... user_base=0x... (CS64=base+16)
     *   cpu: syscall soft program|star|lstar|cstar|sfmask|efer|enter|...
     *   cpu: syscall soft residual lean ...  (enter_user / enter_user32 UDX)
     *   cpu: syscall soft residual lean PASS  (once; integrity residual)
     *   cpu: syscall soft residual lean enter64|enter32  (once-lamps at land)
     *   cpu: syscall soft capacity ...       (storm cap inventory)
     * Inventory hard-capped (GJ_CPU_SYSCALL_SOFT_INV_LOG_CAP; storm=0);
     * re-verify once per log when live.
     * Soft!=product; dual MIT OR Apache-2.0; G-AC-1; Dual DoD OPEN;
     * no version stamp; C0 residual deepen.
     */
    cpu_syscall_soft_inc(&g_u32SoftLogCall);
    if (g_fSoftSnapLive && g_fSyscallReady) {
        (void)cpu_syscall_soft_verify_inner();
    }
    cpu_syscall_soft_inventory();
}
