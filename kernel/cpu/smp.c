/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * MADT (APIC) discovery + AP bring-up + one-shot AP work.
 * Online inventory: g_Smp + g_aSlotApicId; soft helpers for telemetry/affinity.
 * Bring-up is capped by static percpu/stack pools; PMM percpu growth is ready
 * in cpu_init_ap for higher ids once park stacks / idle arrays scale.
 *
 * Dual-licensed MIT OR Apache-2.0 (product source license - not a soft claim).
 *
 * Soft residual (boot telemetry only - not hot-path locks; Soft!=product):
 *   Per-slot status / phase / ready-wait spins; cumulative ap_run ok/fail.
 *   Path tallies: init / MADT / start_aps / skip / AP entry / ap_run.
 *   smp_bringup_soft_log greps PASS|PARTIAL|UP + lean residual rollups.
 *   Multi-line dumps capped (SMP_SOFT_LOG_CAP) - no stamp storms.
 *   No image version stamp. Soft inventory != multi-CPU product complete.
 *   Dual MIT OR Apache-2.0; G-AC-1 (no GPL / no .ko product gate here).
 *   Dual DoD A/B remain OPEN (agent residual != product close).
 *
 * W4 exclusive residual (this unit only; Soft!=product; stamp-free):
 *   Integrity-derived residual lamps (handshake / phase / skip / sipi).
 *   Companion residual lean rollup; Dual DoD OPEN residual_ne_close.
 *   Never hard-gates product; wrap-OK counters + kprintf only.
 *
 * Greppable lean surface (prefix-stable primary lines):
 *   smp: soft PASS|PARTIAL|UP|NONE ...
 *   smp: soft inventory|madt|phases|ap_run|slot|init|start|skip|...
 *   smp: soft deepen|verdict|handshake|online|sipi|fail|ratio|...
 *   smp: soft headroom|x2|return|path|residual|residual lean ...
 *   smp: bringup soft ...  (legacy smoke greps)
 * greppable: smp: soft
 * greppable: smp: soft residual
 * greppable: smp: soft residual lean
 * greppable: smp: bringup soft
 * greppable: Soft!=product
 */
#include <gj/arch.h>
#include <gj/apic.h>
#include <gj/config.h>
#include <gj/cpu.h>
#include <gj/cpu_sys.h>
#include <gj/gdt.h>
#include <gj/idt.h>
#include <gj/klog.h>
#include <gj/smep.h>
#include <gj/smp.h>
#include <gj/string.h>
#include <gj/thread.h>
#include <gj/types.h>
#include <gj/x2apic.h>

/* Physical pages for AP boot (identity-mapped low RAM). */
#define AP_TRAMPOLINE_PA  0x8000u
#define AP_BOOT_INFO_PA   0x7000u
#define AP_SIPI_VECTOR    0x08u /* 0x8000 >> 12 */

extern char ap_trampoline_start[];
extern char ap_trampoline_end[];

struct gj_ap_boot_info {
    u16 u16GdtrLimit; /* unused when trampoline embeds GDT; pad for alignment */
    u16 u16Pad;
    u32 u32Pad;
    u64 u64GdtrBase;  /* reserved */
    u64 u64Cr3;
    u64 u64Entry;
    u64 u64Stack;
    u32 u32CpuIndex;
    u32 u32Pad2;
} __attribute__((packed));

/*
 * Bound static park stacks so BSS stays below user maps @ 0x1000000.
 * Bring-up cap = min(GJ_CPU_STATIC_MAX, GJ_AP_STACK_SLOTS); see smp_bringup_cap.
 * PMM percpu growth (cpu_init_ap) is ready for higher ids once these scale.
 */
#define GJ_AP_STACK_SLOTS 8
#define GJ_AP_STACK_SIZE  4096
static u8 g_aApStacks[GJ_AP_STACK_SLOTS][GJ_AP_STACK_SIZE]
    __attribute__((aligned(16)));
static volatile u32 g_u32ApReady;
/* Slot -> APIC id for online inventory (indices < smp_bringup_cap only). */
static u32 g_aSlotApicId[GJ_CPU_STATIC_MAX];
static volatile u8 g_aApSchedReady[GJ_CPU_STATIC_MAX];
/* Proved sibling waits here until the core count is known. */
static volatile u8 g_aSiblingHold[GJ_CPU_STATIC_MAX];
static volatile u8 g_aSiblingGo[GJ_CPU_STATIC_MAX];
/* MADT + online inventory (published before AP helpers run). */
static struct gj_smp_info g_Smp;

/* Soft bring-up observability (sticky after smp_start_aps / ap_run). */
static u32 g_u32SoftTried;
static u32 g_u32SoftOk;
static u32 g_u32SoftTimeout;
static u32 g_u32SoftSkipped;
static u32 g_u32SoftApRunOk;
static u32 g_u32SoftApRunFail;
static u32 g_u32SoftApRunTimeout;
static u32 g_u32SoftLastSpins;
static u32 g_u32SoftLastApicId;
static u32 g_u32SoftLastSlot;
static u8  g_aSoftSlotStatus[GJ_CPU_STATIC_MAX]; /* GJ_SMP_SOFT_SLOT_* */
static volatile u8 g_aSoftApPhase[GJ_CPU_STATIC_MAX]; /* GJ_SMP_AP_PHASE_* */
static u32 g_aSoftSpins[GJ_CPU_STATIC_MAX];

/*
 * Soft path tallies (file-local residual; greppable "smp: soft ...").
 * Cumulative unless noted HWM; wrap-OK; never hard-gates bring-up.
 * Soft!=product multi-CPU; dual-license honesty on deepen/path lines.
 */
/*
 * Cap full multi-line soft inventory dumps (Soft!=product; no stamp storms).
 * First few start_aps / early-out logs stay greppable; further calls silent.
 */
#define SMP_SOFT_LOG_CAP 4u
/*
 * Fixed greppable residual area count (not an image version stamp).
 * Counts lean residual surface families emitted by smp_bringup_soft_log:
 *   primary(6): PASS,inventory,madt,phases,ap_run,slot
 *   path(8):    init,madt_path,start,skip,ap_entry,ap_run_path,spins,caps
 *   deepen(13): deepen,verdict,handshake,online,sipi,fail,ratio,headroom,
 *               x2,return,path,residual,residual lean
 * Total 27. Soft!=product; stamp-free (no wave= / ret* catalog).
 * W4 C0 residual: + residual lean integrity companion (Dual DoD OPEN).
 */
#define SMP_SOFT_AREAS   27u

static u32 g_u32SoftInitRsdp;       /* smp_init_from_rsdp entries */
static u32 g_u32SoftInitMb2;        /* smp_init_from_mb2 entries */
static u32 g_u32SoftInitRsdpHit;    /* UEFI/RSDP path yielded MADT */
static u32 g_u32SoftInitBiosScan;   /* scan_bios_rsdp invoked */
static u32 g_u32SoftInitBiosHit;    /* BIOS scan yielded MADT */
static u32 g_u32SoftInitUpFallback; /* MADT missing; UP fallback */
static u32 g_u32SoftMadtParse;      /* parse_madt accepted */
static u32 g_u32SoftMadtCsumBad;    /* parse_madt checksum reject */
static u32 g_u32SoftMadtLocal;      /* LOCAL_APIC entries accepted */
static u32 g_u32SoftMadtX2;         /* LOCAL_X2APIC entries accepted */
static u32 g_u32SoftMadtDedup;      /* smp_add_apic de-dup drops */
static u32 g_u32SoftMadtFull;       /* smp_add_apic at GJ_SMP_MAX_APICS */
static u32 g_u32SoftMadtDisabled;   /* add with fEnabled=0 */
static u32 g_u32SoftStartEnter;     /* smp_start_aps entries */
static u32 g_u32SoftStartNoApic;    /* start_aps early: !apic_ready */
static u32 g_u32SoftStartUp;        /* start_aps early: NLocalApic <= 1 */
static u32 g_u32SoftStartBadTramp;  /* start_aps early: tramp size */
static u32 g_u32SoftStartX2Arm;     /* x2APIC armed in start_aps */
static u32 g_u32SoftStartSipi;      /* INIT-SIPI issued */
static u32 g_u32SoftSkipDis;        /* skip class: MADT disabled */
static u32 g_u32SoftSkipBsp;        /* skip class: MADT entry is BSP */
static u32 g_u32SoftSkipCap;        /* skip class: over bring-up/stack cap */
static u32 g_u32SoftApEntry;        /* smp_ap_c_entry entries */
static u32 g_u32SoftApPercpuFail;   /* AP percpu missing -> park */
static u32 g_u32SoftApIdleFail;     /* AP idle create fail -> park */
static u32 g_u32SoftApSchedReady;   /* AP reached schedule ready */
static u32 g_u32SoftApTimerSpinHwm; /* max AP local-timer wait spins */
static u32 g_u32SoftApRunEnter;     /* smp_ap_run entries */
static u32 g_u32SoftApRunInval;     /* ap_run bad args / OOB */
static u32 g_u32SoftApRunBusy;      /* ap_run busy (outstanding work) */
static u32 g_u32SoftApRunIpi;       /* ap_run IPI posted */
static u32 g_u32SoftApPoll;         /* smp_ap_poll_work entries */
static u32 g_u32SoftApPollDrain;    /* one-shot work drained on AP */
static u32 g_u32SoftSpinsHwm;       /* max ready-wait spins (any slot) */
static u32 g_u32SoftLogN;           /* smp_bringup_soft_log emissions */

/* One-shot AP work for smp_ap_run (drained on AP schedule path). */
static void (*volatile g_pfnApWork)(void *);
static void *volatile g_pApWorkArg;
static volatile u32 g_u32ApWorkSlot;
static volatile u32 g_u32ApWorkDone;

/** Soft: saturate-increment sticky u32 (wrap-OK diagnostics). */
static void
smp_soft_inc(u32 *pCtr)
{
    if (pCtr == NULL) {
        return;
    }
    if (*pCtr < 0xffffffffu) {
        (*pCtr)++;
    }
}

/** Soft: raise sticky max phase for slot (never regresses). */
static void
smp_soft_phase_set(u32 u32CpuSlot, u8 u8Phase)
{
    if (u32CpuSlot == 0 || u32CpuSlot >= GJ_CPU_STATIC_MAX) {
        return;
    }
    if (g_aSoftApPhase[u32CpuSlot] < u8Phase) {
        g_aSoftApPhase[u32CpuSlot] = u8Phase;
    }
}

/** Soft: note ready-wait spin HWM (bring-up only). */
static void
smp_soft_note_spins(u32 u32Spins)
{
    if (u32Spins > g_u32SoftSpinsHwm) {
        g_u32SoftSpinsHwm = u32Spins;
    }
}

void
smp_ap_poll_work(void)
{
    void (*pfn)(void *) = g_pfnApWork;
    u32 u32Cpu = cpu_id();

    smp_soft_inc(&g_u32SoftApPoll);
    if (pfn != NULL && g_u32ApWorkSlot == u32Cpu) {
        void *pArg = g_pApWorkArg;

        g_pfnApWork = NULL;
        __asm__ volatile ("" ::: "memory");
        pfn(pArg);
        g_u32ApWorkDone = 1;
        smp_soft_inc(&g_u32SoftApPollDrain);
    }
}

int
smp_ap_sched_ready(u32 u32CpuSlot)
{
    if (u32CpuSlot == 0) {
        return 1; /* BSP always sched-ready after boot */
    }
    if (u32CpuSlot >= GJ_CPU_STATIC_MAX) {
        return 0;
    }
    return g_aApSchedReady[u32CpuSlot] != 0;
}

u32
smp_bringup_cap(void)
{
    u32 u32Cap = GJ_CPU_STATIC_MAX;

    if (u32Cap > GJ_AP_STACK_SLOTS) {
        u32Cap = GJ_AP_STACK_SLOTS;
    }
    if (u32Cap == 0) {
        u32Cap = 1; /* defensive: always room for BSP */
    }
    return u32Cap;
}

int
smp_cpu_online(u32 u32CpuSlot)
{
    if (u32CpuSlot == 0) {
        return 1;
    }
    if (smp_topo_parked(u32CpuSlot) != 0) {
        return 0;
    }
    if (u32CpuSlot >= g_Smp.u32NOnline || u32CpuSlot >= smp_bringup_cap()) {
        return 0;
    }
    return 1;
}

/* Package / core / SMT from CPUID leaf 0xB, sampled on that CPU. */
struct gj_smp_cpu_topo {
    u32 u32Apic;
    u32 u32Pkg;
    u32 u32Core;
    u32 u32Smt;
    u8 u8Proved;
    volatile u8 u8Parked;
};

static struct gj_smp_cpu_topo g_aTopo[GJ_CPU_STATIC_MAX];

static void
smp_cpuid(u32 u32Leaf, u32 u32Sub, u32 *pEax, u32 *pEbx, u32 *pEcx, u32 *pEdx)
{
    u32 u32Eax;
    u32 u32Ebx;
    u32 u32Ecx;
    u32 u32Edx;

    __asm__ volatile ("cpuid"
                      : "=a"(u32Eax), "=b"(u32Ebx), "=c"(u32Ecx), "=d"(u32Edx)
                      : "a"(u32Leaf), "c"(u32Sub));
    if (pEax != NULL) {
        *pEax = u32Eax;
    }
    if (pEbx != NULL) {
        *pEbx = u32Ebx;
    }
    if (pEcx != NULL) {
        *pEcx = u32Ecx;
    }
    if (pEdx != NULL) {
        *pEdx = u32Edx;
    }
}

/* 1 if leaf 0xB named an SMT level and a core level with a sane shift. */
static int
smp_topo_leaf_b(u32 *pApic, u32 *pPkg, u32 *pCore, u32 *pSmt)
{
    u32 u32Max;
    u32 u32Level;
    u32 u32Eax;
    u32 u32Ebx;
    u32 u32Ecx;
    u32 u32Edx;
    u32 u32SmtShift;
    u32 u32CoreShift;
    u32 u32Apic;
    int fSmt;
    int fCore;

    smp_cpuid(0, 0, &u32Max, NULL, NULL, NULL);
    if (u32Max < 0xBu) {
        return 0;
    }
    u32SmtShift = 0;
    u32CoreShift = 0;
    u32Apic = 0;
    fSmt = 0;
    fCore = 0;
    for (u32Level = 0; u32Level < 8u; u32Level++) {
        u32 u32Type;
        u32 u32Shift;

        smp_cpuid(0xBu, u32Level, &u32Eax, &u32Ebx, &u32Ecx, &u32Edx);
        u32Type = (u32Ecx >> 8) & 0xffu;
        if (u32Type == 0u) {
            break;
        }
        u32Shift = u32Eax & 0x1fu;
        u32Apic = u32Edx;
        if (u32Type == 1u) {
            u32SmtShift = u32Shift;
            fSmt = 1;
        } else if (u32Type == 2u) {
            u32CoreShift = u32Shift;
            fCore = 1;
        }
    }
    if (fCore == 0 || u32CoreShift < u32SmtShift || u32CoreShift >= 32u) {
        return 0;
    }
    *pApic = u32Apic;
    *pSmt = u32Apic & ((u32SmtShift == 0u) ? 0u : ((1u << u32SmtShift) - 1u));
    *pCore = (u32Apic >> u32SmtShift) &
             ((1u << (u32CoreShift - u32SmtShift)) - 1u);
    *pPkg = u32Apic >> u32CoreShift;
    (void)fSmt;
    return 1;
}

static void
smp_topo_sample(u32 u32Slot)
{
    struct gj_smp_cpu_topo *pTopo;
    u32 u32Apic;
    u32 u32Pkg;
    u32 u32Core;
    u32 u32Smt;

    if (u32Slot >= GJ_CPU_STATIC_MAX) {
        return;
    }
    pTopo = &g_aTopo[u32Slot];
    pTopo->u8Proved = 0;
    pTopo->u8Parked = 0;
    if (smp_topo_leaf_b(&u32Apic, &u32Pkg, &u32Core, &u32Smt) == 0) {
        return;
    }
    pTopo->u32Apic = u32Apic;
    pTopo->u32Pkg = u32Pkg;
    pTopo->u32Core = u32Core;
    pTopo->u32Smt = u32Smt;
    pTopo->u8Proved = 1;
}

/*
 * Park when the sibling map is not proved, or two slots claim the same
 * SMT id on one core. A proved sibling stays up. It inherits the core's
 * trust domain in smp_core_rank. The boot slot never parks.
 */
static void
smp_topo_decide(u32 u32Slot)
{
    struct gj_smp_cpu_topo *pTopo;
    u32 i;

    if (u32Slot == 0 || u32Slot >= GJ_CPU_STATIC_MAX) {
        return;
    }
    pTopo = &g_aTopo[u32Slot];
    if (pTopo->u8Proved == 0 || g_aTopo[0].u8Proved == 0) {
        pTopo->u8Parked = 1;
        return;
    }
    for (i = 0; i < u32Slot; i++) {
        if (g_aTopo[i].u8Proved == 0) {
            continue;
        }
        if (g_aTopo[i].u32Pkg != pTopo->u32Pkg ||
            g_aTopo[i].u32Core != pTopo->u32Core) {
            continue;
        }
        /* Same SMT id on one core is not a map. Do not guess the index. */
        if (g_aTopo[i].u32Smt == pTopo->u32Smt) {
            pTopo->u8Parked = 1;
        }
        return;
    }
}

static void
smp_topo_log(void)
{
    u32 i;
    u32 u32Cores;
    u32 u32Parked;
    u32 u32Live;

    u32Cores = 0;
    u32Parked = 0;
    u32Live = 0;
    for (i = 0; i < GJ_CPU_STATIC_MAX && i < g_Smp.u32NOnline; i++) {
        u32 j;
        int fSeen;

        if (g_aTopo[i].u8Parked != 0) {
            u32Parked++;
            continue;
        }
        if (g_aTopo[i].u8Proved == 0) {
            continue;
        }
        fSeen = 0;
        for (j = 0; j < i; j++) {
            if (g_aTopo[j].u8Proved == 0 || g_aTopo[j].u8Parked != 0) {
                continue;
            }
            if (g_aTopo[j].u32Pkg == g_aTopo[i].u32Pkg &&
                g_aTopo[j].u32Core == g_aTopo[i].u32Core) {
                fSeen = 1;
                break;
            }
        }
        if (fSeen == 0) {
            u32Cores++;
        } else {
            u32Live++;
            kprintf("smp: sibling slot=%u pkg=%u core=%u smt=%u domain=%s\n",
                    i, g_aTopo[i].u32Pkg, g_aTopo[i].u32Core,
                    g_aTopo[i].u32Smt,
                    smp_slot_is_kernel(i) != 0 ? "kernel" : "user");
        }
    }
    kprintf("smp: topo proved=%u cores=%u siblings_parked=%u "
            "siblings_live=%u bsp_pkg=%u bsp_core=%u bsp_smt=%u\n",
            (unsigned)g_aTopo[0].u8Proved, u32Cores, u32Parked, u32Live,
            g_aTopo[0].u32Pkg, g_aTopo[0].u32Core, g_aTopo[0].u32Smt);
}

/* 1 when a lower slot already proved this package and core. */
static int
smp_topo_is_sibling(u32 u32Slot)
{
    u32 i;

    if (u32Slot == 0 || u32Slot >= GJ_CPU_STATIC_MAX) {
        return 0;
    }
    if (g_aTopo[u32Slot].u8Proved == 0 || g_aTopo[u32Slot].u8Parked != 0) {
        return 0;
    }
    for (i = 0; i < u32Slot; i++) {
        if (g_aTopo[i].u8Proved == 0) {
            continue;
        }
        if (g_aTopo[i].u32Pkg == g_aTopo[u32Slot].u32Pkg &&
            g_aTopo[i].u32Core == g_aTopo[u32Slot].u32Core &&
            g_aTopo[i].u32Smt != g_aTopo[u32Slot].u32Smt) {
            return 1;
        }
    }
    return 0;
}

int
smp_topo_parked(u32 u32CpuSlot)
{
    if (u32CpuSlot == 0 || u32CpuSlot >= GJ_CPU_STATIC_MAX) {
        return 0;
    }
    return g_aTopo[u32CpuSlot].u8Parked != 0 ? 1 : 0;
}

u32
smp_topo_core_count(void)
{
    u32 i;
    u32 u32Cores;

    u32Cores = 0;
    for (i = 0; i < GJ_CPU_STATIC_MAX && i < g_Smp.u32NOnline; i++) {
        u32 j;
        int fSeen;

        if (g_aTopo[i].u8Proved == 0 || g_aTopo[i].u8Parked != 0) {
            continue;
        }
        fSeen = 0;
        for (j = 0; j < i; j++) {
            if (g_aTopo[j].u8Proved == 0 || g_aTopo[j].u8Parked != 0) {
                continue;
            }
            if (g_aTopo[j].u32Pkg == g_aTopo[i].u32Pkg &&
                g_aTopo[j].u32Core == g_aTopo[i].u32Core) {
                fSeen = 1;
                break;
            }
        }
        if (fSeen == 0) {
            u32Cores++;
        }
    }
    return u32Cores;
}

static u32 g_u32KernelActive = 1;

u32
smp_kernel_min_hold(void)
{
    u32 u32Cores;

    u32Cores = smp_topo_core_count();
    if (u32Cores <= 5u) {
        return 1u;
    }
    if (u32Cores <= 15u) {
        return 3u;
    }
    if (u32Cores <= 23u) {
        return 4u;
    }
    if (u32Cores <= 31u) {
        return 6u;
    }
    return 8u + ((u32Cores - 32u) / 8u) * 2u;
}

u32
smp_kernel_ceiling(void)
{
    u32 u32Cores;

    u32Cores = smp_topo_core_count();
    if (u32Cores <= 1u) {
        return 1u;
    }
    return u32Cores - 1u;
}

void
smp_kernel_set_active(u32 u32Active)
{
    u32 u32Min;
    u32 u32Cap;

    u32Min = smp_kernel_min_hold();
    u32Cap = smp_kernel_ceiling();
    if (u32Active < u32Min) {
        u32Active = u32Min;
    }
    if (u32Active > u32Cap) {
        u32Active = u32Cap;
    }
    if (u32Active == g_u32KernelActive) {
        return;
    }
    g_u32KernelActive = u32Active;
    kprintf("smp: hold min=%u active=%u ceiling=%u cores=%u\n",
            u32Min, u32Active, u32Cap, smp_topo_core_count());
}

/* Order of this slot's core among proved cores. 0xffffffff if not a core.
 * A proved sibling returns the boot thread's rank, so both stay one domain. */
static u32
smp_core_rank(u32 u32Slot)
{
    u32 i;
    u32 u32Rank;

    if (u32Slot >= GJ_CPU_STATIC_MAX || g_aTopo[u32Slot].u8Proved == 0 ||
        g_aTopo[u32Slot].u8Parked != 0) {
        return 0xffffffffu;
    }
    for (i = 0; i < u32Slot; i++) {
        if (g_aTopo[i].u8Proved == 0 || g_aTopo[i].u8Parked != 0) {
            continue;
        }
        if (g_aTopo[i].u32Pkg == g_aTopo[u32Slot].u32Pkg &&
            g_aTopo[i].u32Core == g_aTopo[u32Slot].u32Core) {
            return smp_core_rank(i);
        }
    }
    u32Rank = 0;
    for (i = 0; i < u32Slot; i++) {
        u32 j;
        int fNew;

        if (g_aTopo[i].u8Proved == 0 || g_aTopo[i].u8Parked != 0) {
            continue;
        }
        fNew = 1;
        for (j = 0; j < i; j++) {
            if (g_aTopo[j].u8Proved == 0 || g_aTopo[j].u8Parked != 0) {
                continue;
            }
            if (g_aTopo[j].u32Pkg == g_aTopo[i].u32Pkg &&
                g_aTopo[j].u32Core == g_aTopo[i].u32Core) {
                fNew = 0;
                break;
            }
        }
        if (fNew != 0) {
            u32Rank++;
        }
    }
    return u32Rank;
}

int
smp_slot_is_kernel(u32 u32CpuSlot)
{
    u32 u32Rank;

    if (u32CpuSlot == 0) {
        return 1;
    }
    u32Rank = smp_core_rank(u32CpuSlot);
    if (u32Rank == 0xffffffffu) {
        return 0;
    }
    return u32Rank < g_u32KernelActive ? 1 : 0;
}

u32
smp_user_slot(void)
{
    u32 i;
    u32 u32N;

    u32N = g_Smp.u32NOnline;
    if (u32N > GJ_CPU_STATIC_MAX) {
        u32N = GJ_CPU_STATIC_MAX;
    }
    for (i = 0; i < u32N; i++) {
        if (g_aTopo[i].u8Proved == 0 || g_aTopo[i].u8Parked != 0) {
            continue;
        }
        if (smp_slot_is_kernel(i) == 0) {
            return i;
        }
    }
    return 0;
}

u32
smp_topo_sibling(u32 u32CpuSlot)
{
    u32 i;

    if (u32CpuSlot >= GJ_CPU_STATIC_MAX || g_aTopo[u32CpuSlot].u8Proved == 0) {
        return 0xffffffffu;
    }
    for (i = 0; i < GJ_CPU_STATIC_MAX && i < g_Smp.u32NOnline; i++) {
        if (i == u32CpuSlot || g_aTopo[i].u8Proved == 0) {
            continue;
        }
        if (g_aTopo[i].u32Pkg == g_aTopo[u32CpuSlot].u32Pkg &&
            g_aTopo[i].u32Core == g_aTopo[u32CpuSlot].u32Core &&
            g_aTopo[i].u32Smt != g_aTopo[u32CpuSlot].u32Smt) {
            return i;
        }
    }
    return 0xffffffffu;
}

void
smp_ap_c_entry(u32 u32CpuIndex)
{
    u64 u64Ticks0;
    u64 u64Ticks1;
    u32 u32Spins;

    smp_soft_inc(&g_u32SoftApEntry);
    /* Soft: trampoline reached C entry (before GDT/IDT). */
    smp_soft_phase_set(u32CpuIndex, (u8)GJ_SMP_AP_PHASE_ENTRY);

    /* Kernel GDT+IDT before IRQs (trampoline used a private GDT). */
    gdt_load_ap(u32CpuIndex);
    idt_load_ap();
    /* STAR/LSTAR/SFMASK/SCE are per CPU. BSP programmed them earlier. */
    cpu_syscall_init();
    /* CR4.SMEP/SMAP are per CPU too. User threads run on APs. */
    if (cpu_enable_smep_smap_ap(u32CpuIndex) != 0) {
        if (u32CpuIndex < GJ_CPU_STATIC_MAX) {
            g_aSoftSlotStatus[u32CpuIndex] = (u8)GJ_SMP_SOFT_SLOT_FAIL;
        }
        kprintf("smp: AP cr4 mismatch cpu=%u - HLT park\n", u32CpuIndex);
        g_u32ApReady = 1;
        for (;;) {
            __asm__ volatile ("cli; hlt" ::: "memory");
        }
    }
    /*
     * Unproved leaf, or a repeated SMT id, HLT parks. A proved sibling
     * continues and keeps this core's trust domain.
     */
    smp_topo_sample(u32CpuIndex);
    smp_topo_decide(u32CpuIndex);
    if (smp_topo_parked(u32CpuIndex) != 0) {
        if (u32CpuIndex < GJ_CPU_STATIC_MAX) {
            g_aSoftSlotStatus[u32CpuIndex] = (u8)GJ_SMP_SOFT_SLOT_FAIL;
        }
        kprintf("smp: topo park slot=%u apic=%u pkg=%u core=%u smt=%u "
                "proved=%u reason=%s\n",
                u32CpuIndex, g_aTopo[u32CpuIndex].u32Apic,
                g_aTopo[u32CpuIndex].u32Pkg, g_aTopo[u32CpuIndex].u32Core,
                g_aTopo[u32CpuIndex].u32Smt,
                (unsigned)g_aTopo[u32CpuIndex].u8Proved,
                g_aTopo[u32CpuIndex].u8Proved == 0 ? "unproved" : "smt");
        g_u32ApReady = 1;
        for (;;) {
            __asm__ volatile ("hlt");
        }
    }
    /*
     * A proved sibling stays out of the scheduler until the BSP has
     * sampled every core. One core parks it. Two or more release it
     * into that core's trust domain.
     */
    if (smp_topo_is_sibling(u32CpuIndex) != 0) {
        g_aSiblingHold[u32CpuIndex] = 1;
        g_u32ApReady = 1;
        while (g_aSiblingGo[u32CpuIndex] == 0 &&
               g_aTopo[u32CpuIndex].u8Parked == 0) {
            __asm__ volatile ("pause");
        }
        if (g_aTopo[u32CpuIndex].u8Parked != 0) {
            for (;;) {
                __asm__ volatile ("cli; hlt" ::: "memory");
            }
        }
    }
    /*
     * Percpu + GS_BASE. Static slots always succeed; dyn slots (id >=
     * GJ_CPU_STATIC_MAX) may return early on PMM OOM - do not trust GS then.
     * Bound sched-ready / idle paths to the static bring-up inventory.
     */
    if (u32CpuIndex == 0 || u32CpuIndex >= GJ_MAX_CPUS) {
        for (;;) {
            __asm__ volatile ("hlt");
        }
    }
    cpu_init_ap(u32CpuIndex);
    if (!cpu_slot_online(u32CpuIndex)) {
        /* Greppable: smp: AP percpu missing */
        smp_soft_inc(&g_u32SoftApPercpuFail);
        kprintf("smp: AP percpu missing cpu=%u - HLT park\n", u32CpuIndex);
        if (u32CpuIndex < GJ_CPU_STATIC_MAX) {
            g_aSoftSlotStatus[u32CpuIndex] = (u8)GJ_SMP_SOFT_SLOT_FAIL;
        }
        g_u32ApReady = 1;
        for (;;) {
            __asm__ volatile ("hlt");
        }
    }
    smp_soft_phase_set(u32CpuIndex, (u8)GJ_SMP_AP_PHASE_PERCPU);
    /* Match BSP: enable x2APIC on this CPU before MSR-based LAPIC access. */
    if (x2apic_supported()) {
        (void)x2apic_enable();
    }
    smp_soft_phase_set(u32CpuIndex, (u8)GJ_SMP_AP_PHASE_X2APIC);
    /* Local APIC timer so HLT wakes; does not drive global mono (BSP only). */
    apic_timer_start_local();
    smp_soft_phase_set(u32CpuIndex, (u8)GJ_SMP_AP_PHASE_TIMER);
    __asm__ volatile ("sti");
    u64Ticks0 = apic_timer_ticks_cpu(u32CpuIndex);
    for (u32Spins = 0; u32Spins < 50000000u; u32Spins++) {
        u64Ticks1 = apic_timer_ticks_cpu(u32CpuIndex);
        if (u64Ticks1 > u64Ticks0) {
            break;
        }
        __asm__ volatile ("pause");
    }
    if (u32Spins > g_u32SoftApTimerSpinHwm) {
        g_u32SoftApTimerSpinHwm = u32Spins;
    }
    kprintf_inv("cpu: AP id=%u timer_ticks=%lu\n", u32CpuIndex,
            (unsigned long)apic_timer_ticks_cpu(u32CpuIndex));

    /* Per-CPU idle before signalling ready (serialize vs next SIPI). */
    if (u32CpuIndex >= GJ_CPU_STATIC_MAX ||
        thread_init_ap_idle(u32CpuIndex) != 0) {
        smp_soft_inc(&g_u32SoftApIdleFail);
        kprintf("smp: AP idle create failed cpu=%u - HLT park\n", u32CpuIndex);
        if (u32CpuIndex < GJ_CPU_STATIC_MAX) {
            g_aSoftSlotStatus[u32CpuIndex] = (u8)GJ_SMP_SOFT_SLOT_FAIL;
        }
        g_u32ApReady = 1;
        for (;;) {
            smp_ap_poll_work();
            __asm__ volatile ("hlt");
        }
    }
    smp_soft_phase_set(u32CpuIndex, (u8)GJ_SMP_AP_PHASE_IDLE);
    if (u32CpuIndex < GJ_CPU_STATIC_MAX) {
        g_aApSchedReady[u32CpuIndex] = 1;
    }
    smp_soft_phase_set(u32CpuIndex, (u8)GJ_SMP_AP_PHASE_SCHED);
    g_u32ApReady = 1;
    smp_soft_inc(&g_u32SoftApSchedReady);
    /* Greppable: smp: AP schedule ready */
    kprintf_inv("smp: AP schedule ready cpu=%u phase=%u\n", u32CpuIndex,
            (unsigned)smp_bringup_soft_phase(u32CpuIndex));
    scheduler_run_ap();
}

#define MB2_TAG_END        0
#define MB2_TAG_ACPI_OLD   14
#define MB2_TAG_ACPI_NEW   15

#define ACPI_SIG_RSDT 0x54445352u /* 'RSDT' */
#define ACPI_SIG_XSDT 0x54445358u /* 'XSDT' */
#define ACPI_SIG_APIC 0x43495041u /* 'APIC' */

struct mb2_tag {
    u32 u32Type;
    u32 u32Size;
};

struct acpi_rsdp_v1 {
    char  aSig[8];
    u8    u8Checksum;
    char  aOem[6];
    u8    u8Revision;
    u32   u32Rsdt;
} __attribute__((packed));

struct acpi_rsdp_v2 {
    struct acpi_rsdp_v1 v1;
    u32 u32Length;
    u64 u64Xsdt;
    u8  u8ExtChecksum;
    u8  aReserved[3];
} __attribute__((packed));

struct acpi_sdt_hdr {
    u32 u32Sig;
    u32 u32Length;
    u8  u8Revision;
    u8  u8Checksum;
    char aOemId[6];
    char aOemTableId[8];
    u32 u32OemRev;
    u32 u32CreatorId;
    u32 u32CreatorRev;
} __attribute__((packed));

struct acpi_madt {
    struct acpi_sdt_hdr hdr;
    u32 u32LocalApicAddr;
    u32 u32Flags;
} __attribute__((packed));

/* MADT entry types */
#define MADT_LOCAL_APIC     0
#define MADT_IO_APIC        1
#define MADT_LOCAL_X2APIC   9

struct madt_local_apic {
    u8  u8Type;
    u8  u8Length;
    u8  u8AcpiId;
    u8  u8ApicId;
    u32 u32Flags;
} __attribute__((packed));

struct madt_local_x2apic {
    u8  u8Type;
    u8  u8Length;
    u16 u16Reserved;
    u32 u32X2ApicId;
    u32 u32Flags;
    u32 u32AcpiId;
} __attribute__((packed));

static void
smp_add_apic(u32 u32ApicId, int fEnabled, int fX2)
{
    u32 i;

    if (g_Smp.u32NLocalApic >= GJ_SMP_MAX_APICS) {
        smp_soft_inc(&g_u32SoftMadtFull);
        return;
    }
    /* de-dup */
    for (i = 0; i < g_Smp.u32NLocalApic; i++) {
        if (g_Smp.aApicId[i] == u32ApicId) {
            smp_soft_inc(&g_u32SoftMadtDedup);
            return;
        }
    }
    i = g_Smp.u32NLocalApic++;
    g_Smp.aApicId[i] = u32ApicId;
    g_Smp.aEnabled[i] = fEnabled ? 1 : 0;
    if (!fEnabled) {
        smp_soft_inc(&g_u32SoftMadtDisabled);
    }
    if (fX2) {
        g_Smp.fX2ApicIds = 1;
        smp_soft_inc(&g_u32SoftMadtX2);
    } else {
        smp_soft_inc(&g_u32SoftMadtLocal);
    }
}

static int
acpi_checksum(const void *p, u32 cb)
{
    const u8 *pB = (const u8 *)p;
    u8 u8Sum = 0;
    u32 i;

    /* Guard against corrupt/huge lengths hanging the boot CPU */
    if (p == NULL || cb == 0 || cb > (1u * 1024u * 1024u)) {
        return 0;
    }
    for (i = 0; i < cb; i++) {
        u8Sum = (u8)(u8Sum + pB[i]);
    }
    return u8Sum == 0;
}

static void
parse_madt(const struct acpi_madt *pMadt)
{
    const u8 *p;
    const u8 *pEnd;

    if (pMadt == NULL || pMadt->hdr.u32Length < sizeof(*pMadt)) {
        return;
    }
    if (!acpi_checksum(pMadt, pMadt->hdr.u32Length)) {
        smp_soft_inc(&g_u32SoftMadtCsumBad);
        kprintf_inv("smp: MADT checksum bad\n");
        return;
    }
    g_Smp.fHasMadt = 1;
    smp_soft_inc(&g_u32SoftMadtParse);
    p = (const u8 *)pMadt + sizeof(*pMadt);
    pEnd = (const u8 *)pMadt + pMadt->hdr.u32Length;
    while (p + 2 <= pEnd) {
        u8 u8Type = p[0];
        u8 u8Len = p[1];

        if (u8Len < 2 || p + u8Len > pEnd) {
            break;
        }
        if (u8Type == MADT_LOCAL_APIC && u8Len >= sizeof(struct madt_local_apic)) {
            const struct madt_local_apic *pE = (const struct madt_local_apic *)p;
            int fEn = (pE->u32Flags & 1u) != 0;

            smp_add_apic(pE->u8ApicId, fEn, 0);
        } else if (u8Type == MADT_LOCAL_X2APIC &&
                   u8Len >= sizeof(struct madt_local_x2apic)) {
            const struct madt_local_x2apic *pE =
                (const struct madt_local_x2apic *)p;
            int fEn = (pE->u32Flags & 1u) != 0;

            smp_add_apic(pE->u32X2ApicId, fEn, 1);
        }
        p += u8Len;
    }
}

static void
walk_rsdt(u32 u32RsdtPa)
{
    const struct acpi_sdt_hdr *pRsdt =
        (const struct acpi_sdt_hdr *)(gj_vaddr_t)u32RsdtPa;
    u32 cEntries;
    u32 i;
    const u32 *pEnt;

    if (pRsdt == NULL || pRsdt->u32Sig != ACPI_SIG_RSDT) {
        return;
    }
    if (pRsdt->u32Length < sizeof(*pRsdt) ||
        !acpi_checksum(pRsdt, pRsdt->u32Length)) {
        return;
    }
    cEntries = (pRsdt->u32Length - (u32)sizeof(*pRsdt)) / 4u;
    if (cEntries > 256u) {
        cEntries = 256u;
    }
    pEnt = (const u32 *)(const void *)(pRsdt + 1);
    for (i = 0; i < cEntries; i++) {
        const struct acpi_sdt_hdr *pHdr =
            (const struct acpi_sdt_hdr *)(gj_vaddr_t)pEnt[i];

        if (pHdr != NULL && pHdr->u32Sig == ACPI_SIG_APIC) {
            parse_madt((const struct acpi_madt *)pHdr);
            return;
        }
    }
}

static void
walk_xsdt(u64 u64XsdtPa)
{
    const struct acpi_sdt_hdr *pXsdt =
        (const struct acpi_sdt_hdr *)(gj_vaddr_t)u64XsdtPa;
    u32 cEntries;
    u32 i;
    const u64 *pEnt;

    if (pXsdt == NULL || pXsdt->u32Sig != ACPI_SIG_XSDT) {
        return;
    }
    if (pXsdt->u32Length < sizeof(*pXsdt) ||
        !acpi_checksum(pXsdt, pXsdt->u32Length)) {
        return;
    }
    cEntries = (pXsdt->u32Length - (u32)sizeof(*pXsdt)) / 8u;
    if (cEntries > 256u) {
        cEntries = 256u;
    }
    pEnt = (const u64 *)(const void *)(pXsdt + 1);
    for (i = 0; i < cEntries; i++) {
        const struct acpi_sdt_hdr *pHdr =
            (const struct acpi_sdt_hdr *)(gj_vaddr_t)pEnt[i];

        if (pHdr != NULL && pHdr->u32Sig == ACPI_SIG_APIC) {
            parse_madt((const struct acpi_madt *)pHdr);
            return;
        }
    }
}

static void
from_rsdp(const void *pRsdp, u32 cbTagPayload)
{
    const struct acpi_rsdp_v1 *pV1 = (const struct acpi_rsdp_v1 *)pRsdp;
    const struct acpi_rsdp_v2 *pV2;

    if (pV1 == NULL || cbTagPayload < sizeof(*pV1)) {
        return;
    }
    if (pV1->aSig[0] != 'R' || pV1->aSig[1] != 'S' || pV1->aSig[2] != 'D' ||
        pV1->aSig[3] != ' ' || pV1->aSig[4] != 'P' || pV1->aSig[5] != 'T' ||
        pV1->aSig[6] != 'R' || pV1->aSig[7] != ' ') {
        return;
    }
    if (pV1->u8Revision >= 2 && cbTagPayload >= sizeof(*pV2)) {
        pV2 = (const struct acpi_rsdp_v2 *)pRsdp;
        if (pV2->u64Xsdt != 0) {
            walk_xsdt(pV2->u64Xsdt);
            if (g_Smp.fHasMadt) {
                return;
            }
        }
    }
    if (pV1->u32Rsdt != 0) {
        walk_rsdt(pV1->u32Rsdt);
    }
}

/** Scan EBDA + 0xE0000..0xFFFFF for RSDP signature (legacy ACPI discovery). */
static void
scan_bios_rsdp(void)
{
    u16 u16EbdaSeg;
    u32 u32Base;
    u32 u32Off;
    const u8 *p;

    smp_soft_inc(&g_u32SoftInitBiosScan);
    /* EBDA segment pointer at BDA 0x40E */
    u16EbdaSeg = *(volatile u16 *)(gj_vaddr_t)0x40E;
    if (u16EbdaSeg != 0) {
        u32Base = (u32)u16EbdaSeg << 4;
        for (u32Off = 0; u32Off < 0x400u; u32Off += 16u) {
            p = (const u8 *)(gj_vaddr_t)(u32Base + u32Off);
            if (p[0] == 'R' && p[1] == 'S' && p[2] == 'D' && p[3] == ' ' &&
                p[4] == 'P' && p[5] == 'T' && p[6] == 'R' && p[7] == ' ') {
                from_rsdp(p, 36);
                if (g_Smp.fHasMadt) {
                    smp_soft_inc(&g_u32SoftInitBiosHit);
                    return;
                }
            }
        }
    }
    for (u32Base = 0xE0000u; u32Base < 0x100000u; u32Base += 16u) {
        p = (const u8 *)(gj_vaddr_t)u32Base;
        if (p[0] == 'R' && p[1] == 'S' && p[2] == 'D' && p[3] == ' ' &&
            p[4] == 'P' && p[5] == 'T' && p[6] == 'R' && p[7] == ' ') {
            from_rsdp(p, 36);
            if (g_Smp.fHasMadt) {
                smp_soft_inc(&g_u32SoftInitBiosHit);
                return;
            }
        }
    }
}

static void
smp_finish_madt_log(void)
{
    if (g_Smp.u32NLocalApic == 0) {
        smp_soft_inc(&g_u32SoftInitUpFallback);
        smp_add_apic(0, 1, 0);
        kprintf_inv("smp: MADT missing; UP fallback\n");
    } else {
        u32 i;
        u32 u32En = 0;

        for (i = 0; i < g_Smp.u32NLocalApic; i++) {
            if (g_Smp.aEnabled[i]) {
                u32En++;
            }
        }
        g_Smp.u32BspApicId = g_Smp.aApicId[0];
        kprintf_inv("smp: MADT local_apics=%u enabled=%u online=%u x2=%d bsp_id=%u\n",
                g_Smp.u32NLocalApic, u32En, g_Smp.u32NOnline, g_Smp.fX2ApicIds,
                g_Smp.u32BspApicId);
        for (i = 0; i < g_Smp.u32NLocalApic && i < 8u; i++) {
            kprintf_inv("smp:  apic[%u]=%u enabled=%u\n", i, g_Smp.aApicId[i],
                    g_Smp.aEnabled[i]);
        }
    }
}

void
smp_init_from_rsdp(u64 u64Rsdp)
{
    smp_soft_inc(&g_u32SoftInitRsdp);
    kprintf_inv("smp: init_from_rsdp pa=0x%lx\n", (unsigned long)u64Rsdp);
    memset(&g_Smp, 0, sizeof(g_Smp));
    g_Smp.u32NOnline = 1;
    g_Smp.u32BspApicId = 0;

    if (u64Rsdp != 0) {
        from_rsdp((const void *)(gj_vaddr_t)u64Rsdp, 36);
        if (g_Smp.fHasMadt) {
            smp_soft_inc(&g_u32SoftInitRsdpHit);
        }
    }
    if (!g_Smp.fHasMadt) {
        scan_bios_rsdp();
    }
    smp_finish_madt_log();
}

void
smp_init_from_mb2(u32 paMb2Info)
{
    struct mb2_tag *pTag;
    u8 *pInfo;
    u32 u32Tags;
    u32 u32Total;

    smp_soft_inc(&g_u32SoftInitMb2);
    kprintf_inv("smp: init_from_mb2 pa=0x%x\n", paMb2Info);
    memset(&g_Smp, 0, sizeof(g_Smp));
    g_Smp.u32NOnline = 1;
    g_Smp.u32BspApicId = 0;

    if (paMb2Info != 0) {
        pInfo = (u8 *)(gj_vaddr_t)paMb2Info;
        /* Multiboot2 total_size is first u32 of info struct */
        u32Total = *(const u32 *)(const void *)pInfo;
        if (u32Total < 16u || u32Total > (4u * 1024u * 1024u)) {
            kprintf_inv("smp: mb2 total_size bad %u - skip tags\n", u32Total);
            u32Total = 0;
        }
        pTag = (struct mb2_tag *)(pInfo + 8);
        u32Tags = 0;
        while (u32Total != 0 && pTag->u32Type != MB2_TAG_END &&
               u32Tags < 256u) {
            u32 cbTag;
            u8 *pNext;
            u8 *pEnd = pInfo + u32Total;

            if ((u8 *)pTag + 8 > pEnd) {
                kprintf_inv("smp: mb2 tag overrun\n");
                break;
            }
            if (pTag->u32Type == MB2_TAG_ACPI_OLD ||
                pTag->u32Type == MB2_TAG_ACPI_NEW) {
                const u8 *pPayload = (const u8 *)pTag + 8;
                u32 cb = pTag->u32Size > 8 ? pTag->u32Size - 8 : 0;

                kprintf_inv("smp: mb2 ACPI tag type=%u size=%u\n", pTag->u32Type,
                        pTag->u32Size);
                from_rsdp(pPayload, cb);
                if (g_Smp.fHasMadt) {
                    break;
                }
            }
            cbTag = (pTag->u32Size + 7u) & ~7u;
            if (cbTag < 8u) {
                kprintf_inv("smp: mb2 tag size %u - stop\n", pTag->u32Size);
                break;
            }
            pNext = (u8 *)pTag + cbTag;
            if (pNext <= (u8 *)pTag || pNext > pEnd) {
                kprintf_inv("smp: mb2 tag walk stop next=%p\n", (void *)pNext);
                break;
            }
            pTag = (struct mb2_tag *)pNext;
            u32Tags++;
        }
        kprintf_inv("smp: mb2 tags walked=%u madt=%u\n", u32Tags, g_Smp.fHasMadt);
    }

    if (!g_Smp.fHasMadt) {
        kprintf_inv("smp: scan BIOS RSDP\n");
        scan_bios_rsdp();
    }
    smp_finish_madt_log();
}

const struct gj_smp_info *
smp_info(void)
{
    return &g_Smp;
}

u32
smp_cpu_count_detected(void)
{
    return g_Smp.u32NLocalApic ? g_Smp.u32NLocalApic : 1;
}

u32
smp_cpu_count_online(void)
{
    return g_Smp.u32NOnline ? g_Smp.u32NOnline : 1;
}

u32
smp_apic_id_for_cpu(u32 u32CpuSlot)
{
    if (u32CpuSlot == 0) {
        return g_Smp.u32BspApicId;
    }
    /* Soft: unpublished / OOB slots report 0 (not a valid probe alone). */
    if (u32CpuSlot >= GJ_CPU_STATIC_MAX || u32CpuSlot >= g_Smp.u32NOnline ||
        u32CpuSlot >= smp_bringup_cap()) {
        return 0;
    }
    return g_aSlotApicId[u32CpuSlot];
}

int
smp_ap_run(u32 u32CpuSlot, void (*pfn)(void *), void *pArg)
{
    u32 u32Spins;
    u32 u32ApicId;
    u32 u32Cap = smp_bringup_cap();

    smp_soft_inc(&g_u32SoftApRunEnter);
    if (pfn == NULL || u32CpuSlot == 0 || u32CpuSlot >= g_Smp.u32NOnline ||
        u32CpuSlot >= u32Cap || u32CpuSlot >= GJ_CPU_STATIC_MAX) {
        g_u32SoftApRunFail++;
        smp_soft_inc(&g_u32SoftApRunInval);
        return -1;
    }
    if (g_pfnApWork != NULL) {
        g_u32SoftApRunFail++;
        smp_soft_inc(&g_u32SoftApRunBusy);
        return -1; /* busy */
    }
    u32ApicId = g_aSlotApicId[u32CpuSlot];
    g_u32ApWorkDone = 0;
    g_pApWorkArg = pArg;
    g_u32ApWorkSlot = u32CpuSlot;
    __asm__ volatile ("" ::: "memory");
    g_pfnApWork = pfn;
    __asm__ volatile ("" ::: "memory");
    /* Wake AP from HLT via fixed IPI */
    apic_send_ipi(u32ApicId, (u8)GJ_APIC_IPI_RESCHED_VEC);
    smp_soft_inc(&g_u32SoftApRunIpi);

    for (u32Spins = 0; u32Spins < 100000000u && !g_u32ApWorkDone; u32Spins++) {
        __asm__ volatile ("pause");
    }
    if (!g_u32ApWorkDone) {
        g_pfnApWork = NULL;
        g_u32SoftApRunTimeout++;
        kprintf("smp: ap_run slot=%u timeout soft_to=%u\n", u32CpuSlot,
                g_u32SoftApRunTimeout);
        return -1;
    }
    g_u32SoftApRunOk++;
    return 0;
}

/*
 * One physical core runs kernel and user on its boot thread. The extra
 * SMT thread cannot stay in one trust domain, so it parks. Two or more
 * proved cores keep their siblings.
 */
static void
smp_sibling_release(void)
{
    u32 i;

    for (i = 1; i < GJ_CPU_STATIC_MAX && i < g_Smp.u32NOnline; i++) {
        u32 u32Spins;

        if (g_aSiblingHold[i] == 0 || g_aTopo[i].u8Parked != 0) {
            continue;
        }
        g_aSiblingGo[i] = 1;
        for (u32Spins = 0; u32Spins < 50000000u &&
             g_aApSchedReady[i] == 0; u32Spins++) {
            __asm__ volatile ("pause");
        }
        if (g_aApSchedReady[i] == 0) {
            kprintf("smp: sibling slot=%u sched timeout\n", i);
        }
    }
}

/*
 * One proved physical core is not the product floor. An unread
 * topology leaf is not two cores either. SMT siblings of one
 * core stay parked and do not add to the count. Dual DoD A/B OPEN.
 */
static void
smp_floor_enforce(void)
{
    u32 u32Cores;

    u32Cores = smp_topo_core_count();
    if (u32Cores >= 2u) {
        return;
    }
    kprintf("smp: floor reject cores=%u need=2\n", u32Cores);
    gj_arch_halt_forever();
}

static void
smp_topo_finalize(void)
{
    u32 i;

    if (smp_topo_core_count() >= 2u) {
        smp_sibling_release();
        return;
    }
    for (i = 1; i < GJ_CPU_STATIC_MAX && i < g_Smp.u32NOnline; i++) {
        if (smp_topo_is_sibling(i) == 0) {
            continue;
        }
        g_aTopo[i].u8Parked = 1;
        kprintf("smp: topo park slot=%u apic=%u pkg=%u core=%u smt=%u "
                "proved=%u reason=mixed\n",
                i, g_aTopo[i].u32Apic, g_aTopo[i].u32Pkg,
                g_aTopo[i].u32Core, g_aTopo[i].u32Smt,
                (unsigned)g_aTopo[i].u8Proved);
    }
}

void
smp_start_aps(void)
{
    u32 i;
    u32 u32Bsp = g_Smp.u32BspApicId;
    u32 u32Tried = 0;
    u32 u32Ok = 0;
    u32 u32CpuSlot = 1;
    u32 u32Cap;
    u32 cbTramp;
    struct gj_ap_boot_info *pInfo;
    u8 *pTramp;
    u64 u64Cr3;

    smp_soft_inc(&g_u32SoftStartEnter);
    smp_topo_sample(0);
    g_aSlotApicId[0] = u32Bsp;
    g_aSoftSlotStatus[0] = (u8)GJ_SMP_SOFT_SLOT_ONLINE;
    g_aSoftApPhase[0] = (u8)GJ_SMP_AP_PHASE_SCHED;
    g_pfnApWork = NULL;
    g_u32ApWorkDone = 1;
    /* Soft: reset bring-up counters for this start_aps pass. */
    g_u32SoftTried = 0;
    g_u32SoftOk = 0;
    g_u32SoftTimeout = 0;
    g_u32SoftSkipped = 0;
    g_u32SoftSkipDis = 0;
    g_u32SoftSkipBsp = 0;
    g_u32SoftSkipCap = 0;
    g_u32SoftLastSpins = 0;
    g_u32SoftLastApicId = 0;
    g_u32SoftLastSlot = 0;
    g_u32SoftSpinsHwm = 0;

    if (!apic_ready()) {
        smp_soft_inc(&g_u32SoftStartNoApic);
        kprintf_inv("smp: start_aps skipped (no APIC)\n");
        smp_bringup_soft_log();
        smp_floor_enforce();
        return;
    }
    if (g_Smp.u32NLocalApic <= 1) {
        smp_soft_inc(&g_u32SoftStartUp);
        kprintf_inv("smp: start_aps UP (no APs in MADT)\n");
        smp_bringup_soft_log();
        smp_floor_enforce();
        return;
    }

    cbTramp = (u32)(ap_trampoline_end - ap_trampoline_start);
    if (cbTramp == 0 || cbTramp > 0x1000u) {
        smp_soft_inc(&g_u32SoftStartBadTramp);
        kprintf("smp: bad trampoline size %u\n", cbTramp);
        smp_bringup_soft_log();
        smp_floor_enforce();
        return;
    }

    pTramp = (u8 *)(gj_vaddr_t)AP_TRAMPOLINE_PA;
    pInfo = (struct gj_ap_boot_info *)(gj_vaddr_t)AP_BOOT_INFO_PA;
    memset(pTramp, 0, 0x1000);
    memcpy(pTramp, ap_trampoline_start, cbTramp);

    __asm__ volatile ("mov %%cr3, %0" : "=r"(u64Cr3));

    u32Cap = smp_bringup_cap();
    /*
     * Soft deepen: arm x2APIC ICR on BSP before INIT-SIPI when supported so
     * soft ICR counters observe bring-up (INIT/SIPI via MSR 0x830). Timer
     * cal already ran in main; post-SMP enable in main is idempotent.
     */
    if (x2apic_supported() && !x2apic_enabled()) {
        if (x2apic_enable() == 0) {
            smp_soft_inc(&g_u32SoftStartX2Arm);
            kprintf_inv("smp: bringup soft x2APIC ICR path armed\n");
        }
    }
    kprintf_inv("smp: bringup soft begin cap=%u madt=%u x2ids=%d x2apic=%d\n",
            u32Cap, g_Smp.u32NLocalApic, g_Smp.fX2ApicIds,
            x2apic_enabled());

    /*
     * Boot only into the static percpu/stack pools (smp_bringup_cap).
     * PMM-backed percpu growth in cpu_init_ap covers higher slots once
     * AP park stacks / idle arrays scale past GJ_CPU_STATIC_MAX.
     */
    for (i = 0; i < g_Smp.u32NLocalApic && u32CpuSlot < u32Cap; i++) {
        u32 u32ApicId;
        u32 u32Spins;

        if (!g_Smp.aEnabled[i]) {
            g_u32SoftSkipped++;
            smp_soft_inc(&g_u32SoftSkipDis);
            continue;
        }
        if (g_Smp.aApicId[i] == u32Bsp) {
            g_u32SoftSkipped++;
            smp_soft_inc(&g_u32SoftSkipBsp);
            continue;
        }
        /* Park-stack array is the tightest static bound after bringup_cap. */
        if (u32CpuSlot >= GJ_AP_STACK_SLOTS ||
            u32CpuSlot >= GJ_CPU_STATIC_MAX) {
            g_u32SoftSkipped++;
            smp_soft_inc(&g_u32SoftSkipCap);
            break;
        }
        u32ApicId = g_Smp.aApicId[i];
        u32Tried++;
        g_u32SoftTried = u32Tried;
        g_u32SoftLastApicId = u32ApicId;
        g_u32SoftLastSlot = u32CpuSlot;

        memset(pInfo, 0, sizeof(*pInfo));
        pInfo->u64Cr3 = u64Cr3;
        pInfo->u64Entry = (u64)(gj_vaddr_t)smp_ap_c_entry;
        pInfo->u64Stack =
            ((u64)(gj_vaddr_t)(g_aApStacks[u32CpuSlot] + GJ_AP_STACK_SIZE)) &
            ~0xfull;
        pInfo->u32CpuIndex = u32CpuSlot;
        g_aSlotApicId[u32CpuSlot] = u32ApicId;
        g_aSoftSlotStatus[u32CpuSlot] = (u8)GJ_SMP_SOFT_SLOT_NONE;
        g_aSoftApPhase[u32CpuSlot] = (u8)GJ_SMP_AP_PHASE_NONE;
        g_aSoftSpins[u32CpuSlot] = 0;
        g_u32ApReady = 0;

        kprintf_inv("smp: starting AP apic_id=%u slot=%u stack=0x%lx "
                "icr_writes=%lu\n",
                u32ApicId, u32CpuSlot, (unsigned long)pInfo->u64Stack,
                (unsigned long)x2apic_icr_soft_writes());
        /*
         * INIT-SIPI via apic layer (x2APIC ICR MSR when mode enabled).
         * Soft ICR counters bump inside x2apic_send_ipi_raw.
         */
        apic_send_init_sipi(u32ApicId, AP_SIPI_VECTOR);
        smp_soft_inc(&g_u32SoftStartSipi);

        for (u32Spins = 0; u32Spins < 50000000u && !g_u32ApReady; u32Spins++) {
            __asm__ volatile ("pause");
        }
        g_aSoftSpins[u32CpuSlot] = u32Spins;
        g_u32SoftLastSpins = u32Spins;
        smp_soft_note_spins(u32Spins);

        if (g_u32ApReady) {
            u32Ok++;
            g_u32SoftOk = u32Ok;
            /* Preserve FAIL if AP parked after partial bring-up. */
            if (g_aSoftSlotStatus[u32CpuSlot] !=
                (u8)GJ_SMP_SOFT_SLOT_FAIL) {
                g_aSoftSlotStatus[u32CpuSlot] =
                    (u8)GJ_SMP_SOFT_SLOT_ONLINE;
            }
            if (g_Smp.u32NOnline < GJ_SMP_MAX_APICS) {
                g_Smp.u32NOnline++;
            }
            kprintf_inv("smp: AP apic_id=%u online ok spins=%u phase=%u "
                    "status=%u\n",
                    u32ApicId, u32Spins,
                    (unsigned)g_aSoftApPhase[u32CpuSlot],
                    (unsigned)g_aSoftSlotStatus[u32CpuSlot]);
            u32CpuSlot++;
        } else {
            g_u32SoftTimeout++;
            g_aSoftSlotStatus[u32CpuSlot] = (u8)GJ_SMP_SOFT_SLOT_TIMEOUT;
            kprintf("smp: AP apic_id=%u timeout spins=%u phase=%u "
                    "icr_last_mode=%u\n",
                    u32ApicId, u32Spins,
                    (unsigned)g_aSoftApPhase[u32CpuSlot],
                    (unsigned)x2apic_icr_soft_last_mode());
            /*
             * Do not advance slot - next MADT AP reuses this inventory
             * index (same as pre-soft path). Soft status sticky on slot
             * until a later success overwrites.
             */
        }
    }
    /* Count MADT leftovers past cap as soft-skipped (cap class). */
    for (; i < g_Smp.u32NLocalApic; i++) {
        if (g_Smp.aEnabled[i] && g_Smp.aApicId[i] != u32Bsp) {
            g_u32SoftSkipped++;
            smp_soft_inc(&g_u32SoftSkipCap);
        }
    }
    /*
     * Greppable inventory summary (soft):
     *   smp: start_aps tried=... ok=... online=... cpu_online=...
     *   smp: inventory ...
     *   smp: soft ...          (lean soft residual inventory)
     *   smp: bringup soft ...  (legacy soft bring-up lines)
     */
    smp_topo_finalize();
    smp_floor_enforce();
    kprintf_inv("smp: start_aps tried=%u ok=%u online=%u cpu_online=%u\n",
            u32Tried, u32Ok, g_Smp.u32NOnline, cpu_online_count());
    smp_topo_log();
    kprintf_inv("smp: inventory detected=%u online=%u bringup_cap=%u "
            "cpu_online=%u dyn_percpu=%u\n",
            smp_cpu_count_detected(), g_Smp.u32NOnline, smp_bringup_cap(),
            cpu_online_count(), cpu_dyn_percpu_count());
    smp_bringup_soft_log();
}

/* ---- Soft AP bring-up observability API ---------------------------- */

void
smp_bringup_soft_snapshot(struct gj_smp_bringup_soft *pOut)
{
    u32 i;
    u32 u32Sched = 0;

    if (pOut == NULL) {
        return;
    }
    for (i = 1; i < GJ_CPU_STATIC_MAX && i < smp_bringup_cap(); i++) {
        if (g_aApSchedReady[i] != 0) {
            u32Sched++;
        }
    }
    pOut->u32Tried = g_u32SoftTried;
    pOut->u32Ok = g_u32SoftOk;
    pOut->u32Timeout = g_u32SoftTimeout;
    pOut->u32Skipped = g_u32SoftSkipped;
    pOut->u32Online = g_Smp.u32NOnline ? g_Smp.u32NOnline : 1u;
    pOut->u32Cap = smp_bringup_cap();
    pOut->u32SchedReady = u32Sched;
    pOut->u32ApRunOk = g_u32SoftApRunOk;
    pOut->u32ApRunFail = g_u32SoftApRunFail;
    pOut->u32ApRunTimeout = g_u32SoftApRunTimeout;
    pOut->u32LastSpins = g_u32SoftLastSpins;
    pOut->u32LastApicId = g_u32SoftLastApicId;
    pOut->u32LastSlot = g_u32SoftLastSlot;
}

u32
smp_bringup_soft_slot(u32 u32CpuSlot)
{
    if (u32CpuSlot == 0) {
        return GJ_SMP_SOFT_SLOT_ONLINE;
    }
    if (u32CpuSlot >= GJ_CPU_STATIC_MAX) {
        return GJ_SMP_SOFT_SLOT_NONE;
    }
    return (u32)g_aSoftSlotStatus[u32CpuSlot];
}

u32
smp_bringup_soft_phase(u32 u32CpuSlot)
{
    if (u32CpuSlot == 0) {
        return GJ_SMP_AP_PHASE_SCHED;
    }
    if (u32CpuSlot >= GJ_CPU_STATIC_MAX) {
        return GJ_SMP_AP_PHASE_NONE;
    }
    return (u32)g_aSoftApPhase[u32CpuSlot];
}

u32
smp_bringup_soft_spins(u32 u32CpuSlot)
{
    if (u32CpuSlot == 0 || u32CpuSlot >= GJ_CPU_STATIC_MAX) {
        return 0;
    }
    return g_aSoftSpins[u32CpuSlot];
}

void
smp_bringup_soft_log(void)
{
    struct gj_smp_bringup_soft stSoft;
    u32 i;
    u32 u32Cap;
    u32 u32MadtEn;
    u32 u32StOnline;
    u32 u32StTimeout;
    u32 u32StFail;
    u32 u32StNone;
    u32 u32PhMax;
    u32 u32PhSched;
    u32 u32Headroom;
    u32 aPhHist[7];
    const char *szVerdict;

    /*
     * Cap multi-line inventory dumps. Past SMP_SOFT_LOG_CAP: silent.
     * Soft!=product; no stamp storms; no image version stamp.
     */
    if (g_u32SoftLogN >= SMP_SOFT_LOG_CAP) {
        return;
    }
    smp_soft_inc(&g_u32SoftLogN);
    smp_bringup_soft_snapshot(&stSoft);
    u32Cap = stSoft.u32Cap;

    if (stSoft.u32Tried == 0) {
        szVerdict = (stSoft.u32Online <= 1u) ? "UP" : "NONE";
    } else if (stSoft.u32Ok == stSoft.u32Tried && stSoft.u32Timeout == 0) {
        szVerdict = "PASS";
    } else if (stSoft.u32Ok > 0) {
        szVerdict = "PARTIAL";
    } else {
        szVerdict = "NONE";
    }

    /* MADT enabled count + per-slot status/phase tallies (cap-bounded). */
    u32MadtEn = 0;
    for (i = 0; i < g_Smp.u32NLocalApic && i < GJ_SMP_MAX_APICS; i++) {
        if (g_Smp.aEnabled[i]) {
            u32MadtEn++;
        }
    }
    u32StOnline = 0;
    u32StTimeout = 0;
    u32StFail = 0;
    u32StNone = 0;
    u32PhMax = 0;
    u32PhSched = 0;
    for (i = 0; i < 7u; i++) {
        aPhHist[i] = 0;
    }
    for (i = 0; i < u32Cap && i < GJ_CPU_STATIC_MAX; i++) {
        u32 u32St = smp_bringup_soft_slot(i);
        u32 u32Ph = smp_bringup_soft_phase(i);

        if (u32St == GJ_SMP_SOFT_SLOT_ONLINE) {
            u32StOnline++;
        } else if (u32St == GJ_SMP_SOFT_SLOT_TIMEOUT) {
            u32StTimeout++;
        } else if (u32St == GJ_SMP_SOFT_SLOT_FAIL) {
            u32StFail++;
        } else {
            u32StNone++;
        }
        if (u32Ph > u32PhMax) {
            u32PhMax = u32Ph;
        }
        if (u32Ph == GJ_SMP_AP_PHASE_SCHED) {
            u32PhSched++;
        }
        if (u32Ph < 7u) {
            aPhHist[u32Ph]++;
        }
    }
    if (u32Cap > stSoft.u32Online) {
        u32Headroom = u32Cap - stSoft.u32Online;
    } else {
        u32Headroom = 0;
    }

    /*
     * Primary greppable soft SMP inventory - field-stable:
     *   smp: soft PASS|PARTIAL|UP|NONE ...
     *   smp: soft inventory|madt|phases|ap_run|slot=...
     */
    kprintf_inv("smp: soft %s tried=%u ok=%u timeout=%u skipped=%u "
            "online=%u cap=%u sched_ready=%u headroom=%u "
            "last_spins=%u last_apic=%u last_slot=%u\n",
            szVerdict, stSoft.u32Tried, stSoft.u32Ok, stSoft.u32Timeout,
            stSoft.u32Skipped, stSoft.u32Online, stSoft.u32Cap,
            stSoft.u32SchedReady, u32Headroom, stSoft.u32LastSpins,
            stSoft.u32LastApicId, stSoft.u32LastSlot);
    kprintf_inv("smp: soft inventory detected=%u online=%u bringup_cap=%u "
            "cpu_online=%u dyn_percpu=%u status_online=%u status_to=%u "
            "status_fail=%u status_none=%u ph_max=%u ph_sched=%u\n",
            smp_cpu_count_detected(), stSoft.u32Online, stSoft.u32Cap,
            cpu_online_count(), cpu_dyn_percpu_count(), u32StOnline,
            u32StTimeout, u32StFail, u32StNone, u32PhMax, u32PhSched);
    kprintf_inv("smp: soft madt has=%u local=%u enabled=%u bsp_id=%u x2ids=%d "
            "x2apic=%d stack_slots=%u static_max=%u\n",
            g_Smp.fHasMadt ? 1u : 0u, g_Smp.u32NLocalApic, u32MadtEn,
            g_Smp.u32BspApicId, g_Smp.fX2ApicIds, x2apic_enabled(),
            (u32)GJ_AP_STACK_SLOTS, (u32)GJ_CPU_STATIC_MAX);
    kprintf_inv("smp: soft phases none=%u entry=%u percpu=%u x2apic=%u "
            "timer=%u idle=%u sched=%u\n",
            aPhHist[0], aPhHist[1], aPhHist[2], aPhHist[3], aPhHist[4],
            aPhHist[5], aPhHist[6]);
    kprintf_inv("smp: soft ap_run ok=%u fail=%u timeout=%u\n",
            stSoft.u32ApRunOk, stSoft.u32ApRunFail, stSoft.u32ApRunTimeout);

    /* Per-slot soft detail (cap-bounded; skip pure NONE beyond BSP). */
    for (i = 0; i < u32Cap && i < GJ_CPU_STATIC_MAX; i++) {
        u32 u32St = smp_bringup_soft_slot(i);
        u32 u32Ph = smp_bringup_soft_phase(i);

        if (i > 0 && u32St == GJ_SMP_SOFT_SLOT_NONE && u32Ph == 0) {
            continue;
        }
        kprintf_inv("smp: soft slot=%u status=%u phase=%u spins=%u "
                "apic=%u sched=%u online=%u\n",
                i, u32St, u32Ph, smp_bringup_soft_spins(i),
                smp_apic_id_for_cpu(i),
                (i == 0 || g_aApSchedReady[i] != 0) ? 1u : 0u,
                smp_cpu_online(i) ? 1u : 0u);
    }

    /*
     * Lean residual path tallies (complementary; primary lines stable).
     * greppable: smp: soft init|madt_path|start|skip|ap_entry|ap_run_path
     */
    kprintf_inv("smp: soft init rsdp=%u mb2=%u rsdp_hit=%u bios_scan=%u "
            "bios_hit=%u up_fallback=%u logs=%u\n",
            g_u32SoftInitRsdp, g_u32SoftInitMb2, g_u32SoftInitRsdpHit,
            g_u32SoftInitBiosScan, g_u32SoftInitBiosHit,
            g_u32SoftInitUpFallback, g_u32SoftLogN);
    kprintf_inv("smp: soft madt_path parse=%u csum_bad=%u local=%u x2=%u "
            "dedup=%u full=%u disabled=%u\n",
            g_u32SoftMadtParse, g_u32SoftMadtCsumBad, g_u32SoftMadtLocal,
            g_u32SoftMadtX2, g_u32SoftMadtDedup, g_u32SoftMadtFull,
            g_u32SoftMadtDisabled);
    kprintf_inv("smp: soft start enter=%u no_apic=%u up=%u bad_tramp=%u "
            "x2_arm=%u sipi=%u\n",
            g_u32SoftStartEnter, g_u32SoftStartNoApic, g_u32SoftStartUp,
            g_u32SoftStartBadTramp, g_u32SoftStartX2Arm, g_u32SoftStartSipi);
    kprintf_inv("smp: soft skip total=%u dis=%u bsp=%u cap=%u\n",
            stSoft.u32Skipped, g_u32SoftSkipDis, g_u32SoftSkipBsp,
            g_u32SoftSkipCap);
    kprintf_inv("smp: soft ap_entry n=%u percpu_fail=%u idle_fail=%u "
            "sched_ready=%u timer_spin_hwm=%u\n",
            g_u32SoftApEntry, g_u32SoftApPercpuFail, g_u32SoftApIdleFail,
            g_u32SoftApSchedReady, g_u32SoftApTimerSpinHwm);
    kprintf_inv("smp: soft ap_run_path enter=%u inval=%u busy=%u ipi=%u "
            "ok=%u fail=%u timeout=%u poll=%u drain=%u\n",
            g_u32SoftApRunEnter, g_u32SoftApRunInval, g_u32SoftApRunBusy,
            g_u32SoftApRunIpi, stSoft.u32ApRunOk, stSoft.u32ApRunFail,
            stSoft.u32ApRunTimeout, g_u32SoftApPoll, g_u32SoftApPollDrain);
    kprintf_inv("smp: soft spins last=%u hwm=%u timer_hwm=%u last_slot=%u "
            "last_apic=%u\n",
            stSoft.u32LastSpins, g_u32SoftSpinsHwm, g_u32SoftApTimerSpinHwm,
            stSoft.u32LastSlot, stSoft.u32LastApicId);
    kprintf_inv("smp: soft caps bringup=%u stack_slots=%u static_max=%u "
            "madt_max=%u headroom=%u online=%u\n",
            stSoft.u32Cap, (u32)GJ_AP_STACK_SLOTS, (u32)GJ_CPU_STATIC_MAX,
            (u32)GJ_SMP_MAX_APICS, u32Headroom, stSoft.u32Online);

    {
        u32 u32OkBp;
        u32 u32ToBp;
        u32 u32SkipBp;
        u32 u32SchedBp;
        u32 u32TriedDenom;
        u32 u32ApFail;
        u32 u32MadtHead;
        u32 u32CapHead;
        u32 u32HsOk;       /* handshake integrity: ok + timeout == tried */
        u32 u32SkipOk;     /* skip class split sums to skipped */
        u32 u32SipiOk;     /* SIPI count matches tried (one SIPI/try) */
        u32 u32PhaseOk;    /* every ONLINE AP slot reached SCHED phase */
        u32 u32OnlineOk;   /* online == 1 + ok (BSP + successful APs) */
        u32 u32Integrity;  /* all residual integrity lamps clean */
        u32 u32OccBp;      /* online / cap * 10000 (pool occupancy bp) */
        u32 u32I;

        u32TriedDenom = stSoft.u32Tried;
        if (u32TriedDenom == 0) {
            u32OkBp = 0;
            u32ToBp = 0;
        } else {
            u32OkBp = (stSoft.u32Ok * 10000u) / u32TriedDenom;
            u32ToBp = (stSoft.u32Timeout * 10000u) / u32TriedDenom;
        }
        if ((stSoft.u32Tried + stSoft.u32Skipped) != 0) {
            u32SkipBp = (stSoft.u32Skipped * 10000u) /
                        (stSoft.u32Tried + stSoft.u32Skipped);
        } else {
            u32SkipBp = 0;
        }
        if (stSoft.u32Online != 0) {
            u32SchedBp =
                (stSoft.u32SchedReady * 10000u) / stSoft.u32Online;
        } else {
            u32SchedBp = 0;
        }
        u32ApFail = g_u32SoftApPercpuFail + g_u32SoftApIdleFail;
        if (g_Smp.u32NLocalApic > stSoft.u32Online) {
            u32MadtHead = g_Smp.u32NLocalApic - stSoft.u32Online;
        } else {
            u32MadtHead = 0;
        }
        if (stSoft.u32Cap > stSoft.u32Online) {
            u32CapHead = stSoft.u32Cap - stSoft.u32Online;
        } else {
            u32CapHead = 0;
        }

        /*
         * W4 residual integrity (derived Soft lamps only; never gates).
         * hs_ok:     ok + timeout == tried
         * skip_ok:   dis + bsp + cap == skipped
         * sipi_ok:   sipi == tried (INIT-SIPI per attempt)
         * phase_ok:  ONLINE AP slots reached SCHED (FAIL may be partial)
         * online_ok: NOnline == 1 + ok (BSP + handshake successes)
         * integrity: all five clean
         */
        u32HsOk = ((stSoft.u32Ok + stSoft.u32Timeout) == stSoft.u32Tried)
                      ? 1u
                      : 0u;
        u32SkipOk = ((g_u32SoftSkipDis + g_u32SoftSkipBsp +
                      g_u32SoftSkipCap) == stSoft.u32Skipped)
                        ? 1u
                        : 0u;
        u32SipiOk =
            (g_u32SoftStartSipi == stSoft.u32Tried) ? 1u : 0u;
        u32PhaseOk = 1u;
        for (u32I = 1; u32I < u32Cap && u32I < GJ_CPU_STATIC_MAX; u32I++) {
            if (g_aSoftSlotStatus[u32I] == (u8)GJ_SMP_SOFT_SLOT_ONLINE &&
                g_aSoftApPhase[u32I] != (u8)GJ_SMP_AP_PHASE_SCHED) {
                u32PhaseOk = 0u;
                break;
            }
        }
        u32OnlineOk =
            (stSoft.u32Online == (1u + stSoft.u32Ok)) ? 1u : 0u;
        u32Integrity = (u32HsOk != 0 && u32SkipOk != 0 && u32SipiOk != 0 &&
                        u32PhaseOk != 0 && u32OnlineOk != 0)
                           ? 1u
                           : 0u;
        if (stSoft.u32Cap != 0) {
            u32OccBp = (stSoft.u32Online * 10000u) / stSoft.u32Cap;
        } else {
            u32OccBp = 0;
        }

        /*
         * Lean deepen residual - Soft!=product multi-CPU; dual MIT/Apache.
         * No image version stamp; no stamp-storm surface catalog; no wave=.
         * greppable: smp: soft deepen|verdict|handshake|online|sipi|
         *            fail|ratio|headroom|x2|return|path|residual|
         *            residual lean
         */
        /* Grep: smp: soft deepen */
        kprintf_inv("smp: soft deepen areas=%u verdict=%s tried=%u ok=%u "
                "timeout=%u skipped=%u online=%u cap=%u logs=%u "
                "log_cap=%u soft_ne_product=1 product_gate=0\n",
                (u32)SMP_SOFT_AREAS, szVerdict, stSoft.u32Tried,
                stSoft.u32Ok, stSoft.u32Timeout, stSoft.u32Skipped,
                stSoft.u32Online, stSoft.u32Cap, g_u32SoftLogN,
                (u32)SMP_SOFT_LOG_CAP);
        /* Grep: smp: soft verdict */
        kprintf_inv("smp: soft verdict %s ok_bp=%u to_bp=%u skip_bp=%u "
                "sched_bp=%u ph_max=%u ph_sched=%u status_on=%u "
                "status_to=%u status_fail=%u\n",
                szVerdict, u32OkBp, u32ToBp, u32SkipBp, u32SchedBp,
                u32PhMax, u32PhSched, u32StOnline, u32StTimeout,
                u32StFail);
        /* Grep: smp: soft handshake */
        kprintf_inv("smp: soft handshake tried=%u ok=%u timeout=%u "
                "last_spins=%u spins_hwm=%u timer_spin_hwm=%u "
                "last_slot=%u last_apic=%u sipi=%u\n",
                stSoft.u32Tried, stSoft.u32Ok, stSoft.u32Timeout,
                stSoft.u32LastSpins, g_u32SoftSpinsHwm,
                g_u32SoftApTimerSpinHwm, stSoft.u32LastSlot,
                stSoft.u32LastApicId, g_u32SoftStartSipi);
        /* Grep: smp: soft online */
        kprintf_inv("smp: soft online smp=%u cpu=%u dyn_percpu=%u "
                "sched_ready=%u cap=%u madt_en=%u madt_head=%u "
                "cap_head=%u headroom=%u\n",
                stSoft.u32Online, cpu_online_count(),
                cpu_dyn_percpu_count(), stSoft.u32SchedReady,
                stSoft.u32Cap, u32MadtEn, u32MadtHead, u32CapHead,
                u32Headroom);
        /* Grep: smp: soft sipi */
        kprintf_inv("smp: soft sipi enter=%u no_apic=%u up=%u bad_tramp=%u "
                "x2_arm=%u sipi=%u skip_dis=%u skip_bsp=%u skip_cap=%u\n",
                g_u32SoftStartEnter, g_u32SoftStartNoApic,
                g_u32SoftStartUp, g_u32SoftStartBadTramp,
                g_u32SoftStartX2Arm, g_u32SoftStartSipi, g_u32SoftSkipDis,
                g_u32SoftSkipBsp, g_u32SoftSkipCap);
        /* Grep: smp: soft fail */
        kprintf_inv("smp: soft fail timeout=%u status_fail=%u percpu=%u "
                "idle=%u ap_fail=%u ap_run_fail=%u ap_run_to=%u "
                "ap_run_inval=%u ap_run_busy=%u\n",
                stSoft.u32Timeout, u32StFail, g_u32SoftApPercpuFail,
                g_u32SoftApIdleFail, u32ApFail, stSoft.u32ApRunFail,
                stSoft.u32ApRunTimeout, g_u32SoftApRunInval,
                g_u32SoftApRunBusy);
        /* Grep: smp: soft ratio */
        kprintf_inv("smp: soft ratio ok_bp=%u to_bp=%u skip_bp=%u "
                "sched_bp=%u ph_max=%u ph_sched=%u status_on=%u "
                "status_to=%u status_fail=%u\n",
                u32OkBp, u32ToBp, u32SkipBp, u32SchedBp, u32PhMax,
                u32PhSched, u32StOnline, u32StTimeout, u32StFail);
        /* Grep: smp: soft headroom */
        kprintf_inv("smp: soft headroom cap=%u madt=%u stack_slots=%u "
                "static_max=%u online=%u cap_head=%u madt_head=%u "
                "cpu_online=%u dyn_percpu=%u\n",
                stSoft.u32Cap, g_Smp.u32NLocalApic, (u32)GJ_AP_STACK_SLOTS,
                (u32)GJ_CPU_STATIC_MAX, stSoft.u32Online, u32CapHead,
                u32MadtHead, cpu_online_count(), cpu_dyn_percpu_count());
        /* Grep: smp: soft x2 */
        kprintf_inv("smp: soft x2 enabled=%d supported_ids=%d icr_writes=%lu "
                "icr_init=%lu icr_sipi=%lu icr_fixed=%lu last_mode=%u "
                "arm=%u\n",
                x2apic_enabled(), g_Smp.fX2ApicIds,
                (unsigned long)x2apic_icr_soft_writes(),
                (unsigned long)x2apic_icr_soft_init(),
                (unsigned long)x2apic_icr_soft_sipi(),
                (unsigned long)x2apic_icr_soft_fixed(),
                (unsigned)x2apic_icr_soft_last_mode(),
                g_u32SoftStartX2Arm);
        /*
         * Grep: smp: soft return
         * Return-path catalog (bring-up / AP park / ap_run / start early-out).
         * Soft!=product multi-CPU; product_kernel=OPEN; stamp-free.
         */
        kprintf_inv("smp: soft return ok=%u timeout=%u skipped=%u status_fail=%u "
                "ap_percpu_fail=%u ap_idle_fail=%u ap_run_ok=%u "
                "ap_run_fail=%u ap_run_to=%u ap_run_inval=%u ap_run_busy=%u "
                "start_no_apic=%u start_up=%u start_bad_tramp=%u "
                "madt_csum_bad=%u skip_dis=%u skip_bsp=%u skip_cap=%u "
                "product_kernel=OPEN soft_ne_product=1\n",
                stSoft.u32Ok, stSoft.u32Timeout, stSoft.u32Skipped,
                u32StFail, g_u32SoftApPercpuFail, g_u32SoftApIdleFail,
                stSoft.u32ApRunOk, stSoft.u32ApRunFail, stSoft.u32ApRunTimeout,
                g_u32SoftApRunInval, g_u32SoftApRunBusy, g_u32SoftStartNoApic,
                g_u32SoftStartUp, g_u32SoftStartBadTramp, g_u32SoftMadtCsumBad,
                g_u32SoftSkipDis, g_u32SoftSkipBsp, g_u32SoftSkipCap);
        /* Grep: smp: soft path */
        kprintf_inv("smp: soft path claim=MADT+INIT-SIPI+ap_run "
                "phases=ENTRY..SCHED soft_ne_product=1 product_gate=0 "
                "(soft inventory; Soft!=product multi-CPU)\n");
        /*
         * Grep: smp: soft residual
         * One-line residual honesty lamp (peer style: boot/cpu).
         * Soft!=product; dual MIT OR Apache-2.0; G-AC-1; no version stamp.
         * W4 densify: integrity lamps + Dual DoD A/B OPEN residual_ne_close.
         */
        kprintf_inv("smp: soft residual verdict=%s areas=%u online=%u cap=%u "
                "tried=%u ok=%u timeout=%u skipped=%u sched_ready=%u "
                "headroom=%u madt_en=%u ph_max=%u ap_fail=%u "
                "ap_run_ok=%u ap_run_fail=%u logs=%u log_cap=%u "
                "hs_ok=%u skip_ok=%u sipi_ok=%u phase_ok=%u online_ok=%u "
                "integrity=%u occ_bp=%u "
                "soft=1 product=0 soft_ne_product=1 product_gate=0 "
                "dual_dod_a=OPEN dual_dod_b=OPEN residual_ne_close=1 "
                "dual=MIT_OR_Apache-2.0 G-AC-1 Soft!=product "
                "storm=0 stamp_free=1 no_version_stamp=1 "
                "(MADT+INIT-SIPI residual; not multi-CPU product complete)\n",
                szVerdict, (u32)SMP_SOFT_AREAS, stSoft.u32Online,
                stSoft.u32Cap, stSoft.u32Tried, stSoft.u32Ok,
                stSoft.u32Timeout, stSoft.u32Skipped, stSoft.u32SchedReady,
                u32Headroom, u32MadtEn, u32PhMax, u32ApFail,
                stSoft.u32ApRunOk, stSoft.u32ApRunFail, g_u32SoftLogN,
                (u32)SMP_SOFT_LOG_CAP, u32HsOk, u32SkipOk, u32SipiOk,
                u32PhaseOk, u32OnlineOk, u32Integrity, u32OccBp);
        /*
         * Grep: smp: soft residual lean
         * C0 residual deepen: integrity-first rollup (not a stamp storm).
         * One companion line; Soft!=product; Dual DoD A/B OPEN; never gates.
         */
        kprintf_inv("smp: soft residual lean verdict=%s integrity=%u "
                "hs_ok=%u skip_ok=%u sipi_ok=%u phase_ok=%u online_ok=%u "
                "ok_bp=%u to_bp=%u skip_bp=%u sched_bp=%u occ_bp=%u "
                "online=%u cap=%u tried=%u ok=%u timeout=%u skipped=%u "
                "ph_max=%u ph_sched=%u status_on=%u status_to=%u "
                "status_fail=%u ap_fail=%u headroom=%u madt_head=%u "
                "cap_head=%u sipi=%u x2_arm=%u ap_run_ok=%u ap_run_fail=%u "
                "logs=%u areas=%u soft=1 product=0 soft_ne_product=1 "
                "product_gate=0 dual_dod_a=OPEN dual_dod_b=OPEN "
                "residual_ne_close=1 residual!=product storm=0 "
                "G-AC-1 no_version_stamp=1 stamp_free=1 "
                "dual=MIT_OR_Apache-2.0 "
                "(Soft!=product; MADT+INIT-SIPI residual; "
                "not multi-CPU product complete)\n",
                szVerdict, u32Integrity, u32HsOk, u32SkipOk, u32SipiOk,
                u32PhaseOk, u32OnlineOk, u32OkBp, u32ToBp, u32SkipBp,
                u32SchedBp, u32OccBp, stSoft.u32Online, stSoft.u32Cap,
                stSoft.u32Tried, stSoft.u32Ok, stSoft.u32Timeout,
                stSoft.u32Skipped, u32PhMax, u32PhSched, u32StOnline,
                u32StTimeout, u32StFail, u32ApFail, u32Headroom,
                u32MadtHead, u32CapHead, g_u32SoftStartSipi,
                g_u32SoftStartX2Arm, stSoft.u32ApRunOk,
                stSoft.u32ApRunFail, g_u32SoftLogN, (u32)SMP_SOFT_AREAS);
    }

    /*
     * Legacy greppable soft bring-up rollup (smoke greps).
     * Slot detail lives on smp: soft slot=... only (no duplicate storm).
     */
    kprintf_inv("smp: bringup soft %s tried=%u ok=%u timeout=%u skipped=%u "
            "online=%u cap=%u sched_ready=%u last_spins=%u last_apic=%u "
            "last_slot=%u\n",
            szVerdict, stSoft.u32Tried, stSoft.u32Ok, stSoft.u32Timeout,
            stSoft.u32Skipped, stSoft.u32Online, stSoft.u32Cap,
            stSoft.u32SchedReady, stSoft.u32LastSpins, stSoft.u32LastApicId,
            stSoft.u32LastSlot);
    kprintf_inv("smp: bringup soft ap_run ok=%u fail=%u timeout=%u\n",
            stSoft.u32ApRunOk, stSoft.u32ApRunFail, stSoft.u32ApRunTimeout);

    /* Couple AP bring-up soft to x2APIC ICR soft (same boot window). */
    x2apic_icr_soft_log();
}

/*
 * Lean soft residual SMP: Soft!=product multi-CPU; dual MIT OR Apache-2.0.
 * No image version stamp; no stamp storms (SMP_SOFT_LOG_CAP); stamp-free.
 * W4 C0 residual: integrity lamps + residual lean; Dual DoD A/B OPEN.
 * greppable: smp: soft residual | smp: soft residual lean | Soft!=product | G-AC-1
 */
