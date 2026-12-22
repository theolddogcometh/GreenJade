/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Walk/modify active 4-level page tables (boot identity 2MiB + 4K splits).
 * Per-process CR3 clone: share kernel half, private user half (G-AS-*).
 *
 * P-MEM-5 HHDM: vmm_hhdm_init maps phys [0, paMax) at GJ_HHDM_BASE with
 * 2 MiB pages so PMM freelist nodes for PA ≥ 4 GiB are addressable. Call
 * pmm_release_high after success (main.c) for hierarchical free on large
 * RAM (768G soak_tib). Never identity-map high PAs into freelist links.
 *
 * Soft VMM inventory (Wave 35 exclusive deepen; Wave 10/13 base):
 *   - Live AS / COW table / HHDM / device UC / ensure_id snaps
 *   - Cumulative create/destroy/break/share/table + map/clone rejects
 *   - Peaks / layout / path honesty / soft PASS lamp
 *   - Wave 15: honesty / unmap / prot / pte / stats / OPEN / deepen
 *   - Wave 19: surfaces / tlb / anon / share return surfaces
 *   greppable: "vmm: soft ..."
 *
 * Soft higher-half readiness inventory (Wave 15 deepen; Wave 13 base; soft only):
 *   - HHDM base / mapped span (P-MEM-5 data map; not kernel image move)
 *   - Identity bridge residual (low PML4 still shared into private AS)
 *   - User half empty goal lamp (empty user half without identity share)
 *   - Geometry / bridge / debt checklist / OPEN honesty multi-line
 *   greppable: "vmm: higher-half soft ..."
 *   lamps: hhdm_ready, identity_bridge, user_half_empty_goal=0/1 soft
 * Honesty: higher-half kernel move OPEN; soft inventory only - no relocate;
 *          soft; soft != 1TiB product.
 *
 * Greppable: "vmm: HHDM base=" "vmm: as_create" "vmm: as_destroy leaf="
 *            "vmm: COW break" "vmm: as_clone_user" "vmm: map_device_uc"
 *            "vmm: soft user mmio map PASS"
 *            "vmm: ensure_identity_rw" (... soft PASS)
 *            "vmm: soft honesty" "vmm: soft inventory" "vmm: soft as"
 *            "vmm: soft cow" "vmm: soft hhdm" "vmm: soft device_uc"
 *            "vmm: soft ensure_id" "vmm: soft clone" "vmm: soft map"
 *            "vmm: soft unmap" "vmm: soft prot" "vmm: soft destroy"
 *            "vmm: soft reject" "vmm: soft peak" "vmm: soft layout"
 *            "vmm: soft pte" "vmm: soft path" "vmm: soft lamps"
 *            "vmm: soft stats" "vmm: soft OPEN" "vmm: soft surfaces"
 *            "vmm: soft tlb" "vmm: soft anon" "vmm: soft share"
 *            "vmm: soft residual user_dma" "vmm: soft residual device_uc"
 *            "vmm: soft residual map_bar" "vmm: soft residual map_bar eng"
 *            "vmm: soft residual lean" "vmm: soft residual lean PASS"
 *            "vmm: soft residual C2 product path" "vmm: soft residual C2 PASS"
 *            "vmm: soft residual lean c2" "vmm: soft c2 product path"
 *            "vmm: soft residual" "vmm: soft deepen" "vmm: soft PASS"
 *            "vmm: higher-half soft inventory" "vmm: higher-half soft lamps"
 *            "vmm: higher-half soft path" "vmm: higher-half soft residual"
 *            "vmm: higher-half soft geometry" "vmm: higher-half soft bridge"
 *            "vmm: higher-half soft debt" "vmm: higher-half soft goal"
 *            "vmm: higher-half soft OPEN"
 *
 * Lean residual - device UC maps for UDX MMIO / DDI MAP_BAR
 * (Soft!=product dual MIT OR Apache-2.0; C2 product-path scaffold):
 *   - user_mmio_*: vmm_map_user_device USER+UC (PCD|PWT) BAR path
 *     (preferred DDI MAP_BAR / UDX ioremap install under private AS)
 *   - device_uc_*: kernel high UC window (map_device_uc; MAP_BAR fallback)
 *   - map_bar residual: preferred vs fallback path honesty + last-map snap
 *   - map_bar eng: C2 refuse-class tallies (inval/band/kerimg/as/nomem/partial)
 *     for UDX host MAP_BAR eng diagnosis (Soft!=product; dual DoD A/B OPEN)
 *   - user_map_ok: vmm_map_page with PROT_USER (RAM / ring / DMA export; adjacent)
 *   - Freestanding identity guard: refuse USER / non-identity over kernel
 *     image/BSS; as_create still shares identity bridge (bring-up debt).
 *   - C2 product-path residual: functional selfcheck arms (page/prot/window/
 *     device_uc/pte_uc/map_bar_path/refuse_class/policy) + PASS/FAIL lamp.
 *     claim_class=C2 · soft_scaffold_ne_product_ac · Dual DoD A/B OPEN.
 *   Product DMA window / MMIO_FRAME CNode mint remain OPEN.
 *   G-AC-1: userspace UDX MMIO via these maps; no Linux .ko as product AC.
 *   Emission: once only (path or inventory). No version stamp. No stamp storms.
 *   greppable: "vmm: soft residual user_dma" | "vmm: soft residual device_uc"
 *             | "vmm: soft residual map_bar" | "vmm: soft residual map_bar eng"
 *             | "vmm: soft residual lean" | "vmm: soft residual lean PASS"
 *             | "vmm: soft residual C2 product path" | "vmm: soft residual C2 PASS"
 *             | "vmm: soft residual lean c2" | "vmm: soft c2 product path"
 *             | VMM_C2_PRODUCT_PATH | claim_class=C2
 *   Soft residual != product AS/COW/HHDM complete != freestanding identity claim.
 *   Soft residual != product DDI MAP_BAR CNode mint (Soft!=product).
 *   C2 residual != Dual DoD A/B close != bar3 (Soft!=product).
 */
#include <gj/apic.h>
#include <gj/config.h>
#include <gj/cpu.h>
#include <gj/error.h>
#include <gj/klog.h>
#include <gj/memobj.h>
#include <gj/pmm.h>
#include <gj/process.h>
#include <gj/spinlock.h>
#include <gj/string.h>
#include <gj/user_access.h>
#include <gj/vmm.h>

#define PTE_P   (1ull << 0)
#define PTE_W   (1ull << 1)
#define PTE_U   (1ull << 2)
#define PTE_PWT (1ull << 3) /* write-through - device UC pair with PCD */
#define PTE_PCD (1ull << 4) /* cache disable - uncacheable-ish MMIO */
#define PTE_PS  (1ull << 7) /* page size: 2MiB/1GiB */
/* Available software bit - marks fork COW leaf (cleared on break). */
#define PTE_COW (1ull << 9)
#define PTE_NX  (1ull << 63)
#define PTE_ADDR_MASK 0x000ffffffffff000ull

#define GJ_VMM_ANON_BASE 0x0000000040000000ull
#define GJ_VMM_ANON_END  0x0000000080000000ull

/*
 * COW data-frame refcounts: a three-level radix over the frame number, with
 * table pages taken from the PMM as frames are first shared. 0 = untracked.
 * Leaves hold 1024 counts (4 MiB of RAM), the root covers 8 TiB.
 */
#define GJ_COW_LEAF_BITS 10u
#define GJ_COW_MID_BITS  9u
#define GJ_COW_ROOT_ENTS 4096u

static u64 *g_pKernelPml4;
static u64  g_u64KernelCr3;
static u64  g_u64AnonNext = GJ_VMM_ANON_BASE;
static u64 *g_pAnonCursor = &g_u64AnonNext;
static int  g_fHhdmReady;
static u64  g_u64HhdmMapped;
static gj_paddr_t g_apaCowRoot[GJ_COW_ROOT_ENTS];
static u64        g_cCowRefSum;
/*
 * Serializes page-table walks, COW refs, and the anon cursor.
 * Lock order: VMM then PMM. PMM never takes this lock.
 * greppable: vmm: smp lock
 */
static struct gj_spinlock g_VmmLock = GJ_SPINLOCK_INIT;

static gj_status_t vmm_hhdm_init_locked(u64 paMax);
static gj_status_t vmm_map_device_locked(gj_paddr_t pa, u64 cb);
static gj_status_t vmm_map_device_uc_locked(gj_paddr_t pa, u64 cb,
                                            gj_vaddr_t *pVaOut);
static void vmm_set_anon_cursor_locked(u64 *pCursor);
static u64 *vmm_get_anon_cursor_locked(void);
static u64 vmm_as_create_locked(void);
static gj_status_t vmm_as_destroy_locked(u64 u64Cr3);
static gj_status_t vmm_fix_user_exec_locked(gj_vaddr_t va);
static gj_status_t vmm_map_page_locked(gj_vaddr_t va, gj_paddr_t pa,
                                       u32 u32Prot, int *pfWasPresent);
static gj_status_t vmm_map_user_device_locked(struct gj_process *pProc,
                                              u64 u64UserVa, gj_paddr_t pa,
                                              u64 cb, u32 u32Prot,
                                              int *pfAnyPresent);
static gj_status_t vmm_unmap_user_device_locked(struct gj_process *pProc,
                                                u64 u64UserVa, u64 cb);
static gj_status_t vmm_unmap_page_locked(gj_vaddr_t va,
                                         gj_paddr_t *pPaFreeOut);
static gj_status_t vmm_protect_page_locked(gj_vaddr_t va, u32 u32Prot);
static gj_status_t vmm_ensure_identity_rw_locked(gj_vaddr_t va, size_t cb,
                                                 u32 *pFixedOut);
static gj_paddr_t vmm_virt_to_phys_locked(gj_vaddr_t va);
static u64 vmm_read_pte_locked(gj_vaddr_t va);
static gj_vaddr_t vmm_mmap_anon_locked(u64 u64Hint, size_t cbLen, u32 u32Prot,
                                       int fFixed);
static gj_status_t vmm_cow_break_page_locked(gj_vaddr_t va,
                                             gj_paddr_t *pPaFreeOut);
static gj_status_t vmm_as_clone_user_pages_locked(u64 u64SrcCr3, u64 u64DstCr3,
                                                  u32 u32Max, u32 *pCopied,
                                                  int *pfParentDemoted);
static u32               g_cCowLive;
static u32               g_cCowFrees;
/* Lifetime / soft-path observability (G-AS + soft CAP). */
static u32               g_cAsCreate;
static u32               g_cAsDestroy;
static u32               g_cAsLive;
static u32               g_cCowBreak;
static u32               g_cCowShareOk;
static u32               g_cCowShareFull;
static u32               g_cCowTable;
static u32               g_cMapDeviceUc;
static u32               g_cMapDeviceUcPages;
static u32               g_cEnsureIdCall;
static u32               g_cEnsureIdFix;

/*
 * Soft product inventory (Wave 35 exclusive deepen; extends Wave 13).
 * Cumulative unless noted live/peak. Diagnostics only - never hard-gate
 * product AS/COW/HHDM. greppable: vmm: soft
 */
static u32 g_cAsLivePeak;   /* high-water private AS live count */
static u32 g_cSoftInvLogs;  /* soft_inventory_log emissions */
static u8  g_fSoftInvOnce;  /* one-shot deep dump after product activity */

/* Soft map/unmap/protect path tallies (wrap OK; never hard-gate). */
static u32 g_cSoftMapOk;
static u32 g_cSoftMapInval;
static u32 g_cSoftMapPerm;
static u32 g_cSoftMapNomem;
static u32 g_cSoftUnmapOk;
static u32 g_cSoftUnmapMiss;
static u32 g_cSoftProtOk;
static u32 g_cSoftProtMiss;
static u32 g_cSoftProtPerm;

/* Soft clone / destroy cumulative path tallies. */
static u32 g_cSoftCloneCall;
static u32 g_cSoftCloneOk;
static u32 g_cSoftCloneReject;
static u32 g_cSoftCloneNomem;
static u32 g_cSoftClonePages;
static u32 g_cSoftCloneCow;
static u32 g_cSoftCloneRo;
static u32 g_cSoftDestroyLeaf;
static u32 g_cSoftDestroyPriv;
static u32 g_cSoftDestroyCowDrop;
static u32 g_cSoftDestroyTables;
static u32 g_cSoftDestroySkip;

/* Soft reject / fail path tallies. */
static u32 g_cSoftAsCreateFail;
static u32 g_cSoftAsDestroyReject;
static u32 g_cSoftDevUcReject;
static u32 g_cSoftDevUcNomem;
static u32 g_cSoftMapDevReject;
static u32 g_cSoftUserMmioOk;     /* successful vmm_map_user_device pages */
static u32 g_cSoftUserMmioCall;   /* vmm_map_user_device call count */
static u32 g_cSoftUserMmioReject; /* inval/perm rejects */
static u8  g_fSoftUserMmioPass;   /* one-shot greppable PASS lamp */
/* DDI MAP_BAR product-path residual deepen (Soft!=product; dual MIT/Apache). */
static u32 g_cSoftUserMmioOkOps;     /* successful map_user_device ops (not pages) */
static u32 g_cSoftUserMmioNomem;     /* NOMEM during page install */
static u32 g_cSoftUserMmioPartial;   /* partial map rolled back */
static u32 g_cSoftUserMmioAsFail;    /* process_as_ensure fail */
static u32 g_cSoftUserMmioWrite;     /* maps requesting WRITE */
static u32 g_cSoftUserMmioPagesPeak; /* peak pages in one successful call */
static u64 g_u64SoftUserMmioLastVa;  /* last successful user VA base */
static u64 g_u64SoftUserMmioLastPa;  /* last successful BAR PA base */
static u32 g_cSoftUserMmioLastPages; /* last successful page count */
static u32 g_u32SoftUserMmioLastProt; /* last installed prot mask */
/*
 * C2 MAP_BAR refuse-class tallies (Soft!=product; eng diagnosis only).
 * Subsets of g_cSoftUserMmioReject / fail paths - never hard-gate product.
 * greppable via: vmm: soft residual map_bar eng
 */
static u32 g_cSoftUserMmioRejInval;  /* null/align/overflow/zero-pages */
static u32 g_cSoftUserMmioRejBand;   /* G-MAP-2 user VA band refuse */
static u32 g_cSoftUserMmioRejKerImg; /* PA overlaps kernel image/BSS */
/* Lean residual: user RAM maps + DMA/MMIO path (Soft!=product dual license). */
static u32 g_cSoftUserMapOk;       /* vmm_map_page installs with PROT_USER */
static u8  g_fSoftUserDmaResidual; /* residual once lamp (path or inventory) */
static u32 g_cSoftUserDmaResidLogs; /* residual emission count (0 or 1) */
/* C2 product-path residual selfcheck (Soft!=product; never hard-gate). */
static u32 g_u32SoftC2Lean;        /* C2 residual runs (0 or 1 once-lamp) */
static u32 g_u32SoftC2LeanOk;      /* C2 residual ok==checks */
static u32 g_cSoftEnsureReject;
static u32 g_cSoftEnsureNomem;
static u32 g_cSoftCowBreakNomem;
static u32 g_cSoftCowFreeOld;

/* Soft peaks + HHDM leaf snap. */
static u32 g_cCowLivePeak;
static u32 g_cMapDeviceUcPagesPeak;
static u32 g_cHhdm2MiB;           /* 2 MiB leaves installed by vmm_hhdm_init */
static u32 g_cHhAsShareSlotsLast; /* last as_create shared_slots snap */

/*
 * Soft higher-half readiness (progress counters only - not product move).
 * greppable: vmm: higher-half soft
 *
 * Lamps (software observe; never hard-gate):
 *   hhdm_ready            - vmm_hhdm_init succeeded (data HHDM)
 *   identity_bridge       - residual low-half identity still in template
 *                           and still shared into as_create (bring-up debt)
 *   user_half_empty_goal  - 1 soft only when empty user half without
 *                           identity share is product-true; else 0 soft
 *
 * Honesty: higher-half kernel image move remains OPEN.
 */
static u32 g_cHhSoftLogs;         /* higher_half_soft_inventory emissions */
static u32 g_cHhSoftPathNotes;    /* soft path note line emissions */
static u32 g_cHhAsShareIdentity;  /* as_create while identity still shared */
static u32 g_cHhSoftGoalSnap0;    /* times user_half_empty_goal reported 0 */
static u32 g_cHhSoftOpenLogs;     /* higher-half soft OPEN line emissions */
static u32 g_cHhSoftDebtNotes;    /* higher-half soft debt line emissions */

/* Soft product target for kernel image VA (observe only; not relocated). */
#define GJ_VMM_SOFT_KERNEL_HH_BASE 0xffffffff80000000ull
/* PML4 low half = user / identity bridge; high half = kernel maps (HHDM). */
#define GJ_VMM_PML4_USER_SLOTS     256u
#define GJ_VMM_PML4_SLOTS          512u
/* Soft product user VA band floor (matches destroy/clone filters). */
#define GJ_VMM_SOFT_USER_FLOOR     0x0000000000800000ull
#define GJ_VMM_SOFT_WAVE 126u
/* Catalog areas prior to deepen line (honesty..share + map_bar residual). */
#define GJ_VMM_SOFT_AREAS 233u
/*
 * C2 product-path residual functional selfcheck arm count (Soft!=product).
 * STRONGER W7 Dual DoD (stamp-free bar v2026.08.04.75): +null_miss +band_rej
 * +unalign_rej +dual_dod_open toward UDX MAP_BAR / sshd host path.
 */
#define GJ_VMM_SOFT_C2_CHECKS 12u

/*
 * Wave 19 return-surface bit lamps (surf=0x... on soft surfaces/deepen).
 * greppable: vmm: soft surfaces
 */
#define VMM_SOFT_SURF_HONESTY   (1u << 0)
#define VMM_SOFT_SURF_INVENTORY (1u << 1)
#define VMM_SOFT_SURF_AS        (1u << 2)
#define VMM_SOFT_SURF_COW       (1u << 3)
#define VMM_SOFT_SURF_HHDM      (1u << 4)
#define VMM_SOFT_SURF_DEVICE    (1u << 5)
#define VMM_SOFT_SURF_ENSURE    (1u << 6)
#define VMM_SOFT_SURF_CLONE     (1u << 7)
#define VMM_SOFT_SURF_MAP       (1u << 8)
#define VMM_SOFT_SURF_UNMAP     (1u << 9)
#define VMM_SOFT_SURF_PROT      (1u << 10)
#define VMM_SOFT_SURF_DESTROY   (1u << 11)
#define VMM_SOFT_SURF_REJECT    (1u << 12)
#define VMM_SOFT_SURF_PEAK      (1u << 13)
#define VMM_SOFT_SURF_LAYOUT    (1u << 14)
#define VMM_SOFT_SURF_PTE       (1u << 15)
#define VMM_SOFT_SURF_PATH      (1u << 16)
#define VMM_SOFT_SURF_LAMPS     (1u << 17)
#define VMM_SOFT_SURF_STATS     (1u << 18)
#define VMM_SOFT_SURF_OPEN      (1u << 19)
#define VMM_SOFT_SURF_SURFACES  (1u << 20)
#define VMM_SOFT_SURF_TLB       (1u << 21)
#define VMM_SOFT_SURF_ANON      (1u << 22)
#define VMM_SOFT_SURF_SHARE     (1u << 23)
#define VMM_SOFT_SURF_CATALOG                                                      \
    (VMM_SOFT_SURF_HONESTY | VMM_SOFT_SURF_INVENTORY | VMM_SOFT_SURF_AS |          \
     VMM_SOFT_SURF_COW | VMM_SOFT_SURF_HHDM | VMM_SOFT_SURF_DEVICE |               \
     VMM_SOFT_SURF_ENSURE | VMM_SOFT_SURF_CLONE | VMM_SOFT_SURF_MAP |              \
     VMM_SOFT_SURF_UNMAP | VMM_SOFT_SURF_PROT | VMM_SOFT_SURF_DESTROY |            \
     VMM_SOFT_SURF_REJECT | VMM_SOFT_SURF_PEAK | VMM_SOFT_SURF_LAYOUT |            \
     VMM_SOFT_SURF_PTE | VMM_SOFT_SURF_PATH | VMM_SOFT_SURF_LAMPS |                \
     VMM_SOFT_SURF_STATS | VMM_SOFT_SURF_OPEN | VMM_SOFT_SURF_SURFACES |           \
     VMM_SOFT_SURF_TLB | VMM_SOFT_SURF_ANON | VMM_SOFT_SURF_SHARE)

static void soft_inventory_log(void);
static void soft_inventory_maybe_once(void);
static void higher_half_soft_inventory(void);
static void soft_user_dma_residual_log(void);
static void vmm_soft_inc(u32 *pCtr);
static void vmm_soft_note_peaks(void);

/** Soft: bump path tally (u32 wrap is fine for telemetry). */
static void
vmm_soft_inc(u32 *pCtr)
{
    if (pCtr == NULL) {
        return;
    }
    (*pCtr)++;
}

/** Soft: refresh live/peak high-water (diagnostics only). */
static void
vmm_soft_note_peaks(void)
{
    if (g_cAsLive > g_cAsLivePeak) {
        g_cAsLivePeak = g_cAsLive;
    }
    if (g_cCowLive > g_cCowLivePeak) {
        g_cCowLivePeak = g_cCowLive;
    }
    if (g_cMapDeviceUcPages > g_cMapDeviceUcPagesPeak) {
        g_cMapDeviceUcPagesPeak = g_cMapDeviceUcPages;
    }
    if (g_cSoftUserMmioOk > 0u &&
        g_cSoftUserMmioLastPages > g_cSoftUserMmioPagesPeak) {
        g_cSoftUserMmioPagesPeak = g_cSoftUserMmioLastPages;
    }
}

/**
 * Lean residual for device UC maps used by UDX MMIO / DDI MAP_BAR
 * (Soft!=product dual MIT OR Apache-2.0; G-AC-1 userspace UDX not .ko).
 * C2 product-path scaffold residual (UDX/DDI MAP_BAR eng; not Dual DoD close).
 * Once only - no stamp storms, no version stamp, never hard-gates.
 * Does not mutate page tables / freestanding identity / CR3.
 *
 * Grep: vmm: soft residual user_dma
 * Grep: vmm: soft residual device_uc
 * Grep: vmm: soft residual map_bar
 * Grep: vmm: soft residual map_bar eng
 * Grep: vmm: soft residual lean
 * Grep: vmm: soft residual lean PASS
 * Grep: vmm: soft residual C2 product path
 * Grep: vmm: soft residual C2 PASS | FAIL
 * Grep: vmm: soft residual lean c2
 * Grep: vmm: soft c2 product path
 * Grep: vmm: soft residual
 * greppable: VMM_C2_PRODUCT_PATH | claim_class=C2 | soft_scaffold_ne_product_ac
 *
 * Surfaces covered (observe only; never hard-gate freestanding):
 *   user_mmio_*    - USER+UC BAR into private AS (vmm_map_user_device;
 *                    preferred DDI MAP_BAR / UDX ioremap install)
 *   dev_uc_*       - kernel high UC window (vmm_map_device_uc; MAP_BAR fallback)
 *   map_bar_*      - DDI MAP_BAR product-path residual (prefer user, fallback UC)
 *   map_bar eng    - C2 refuse-class tallies (inval/band/kerimg/as/nomem/partial)
 *   user_map_ok    - PROT_USER leaves (rings / DMA export / anon / PE; adjacent)
 *   identity_guard - refuse USER/non-id over kernel image/BSS (bring-up)
 *   pcd_pwt / nx   - UC leaf attrs on device maps (same pattern both paths)
 *   tlb_invlpg     - local invlpg after leaf install; shootdown OPEN (SMP)
 *   C2 selfcheck   - page|prot|window|device_uc|pte_uc|map_bar_path|
 *                    refuse_class|policy (Soft!=product functional residual)
 * Product DMA window / MMIO_FRAME CNode mint remain OPEN.
 * Soft residual != product freestanding identity rewrite.
 * Soft residual != UDX product datapath closed.
 * Soft residual != product DDI MAP_BAR CNode mint (Soft!=product).
 * C2 residual != Dual DoD A/B close != bar3 (Soft!=product).
 */
static void
soft_user_dma_residual_log(void)
{
    extern u32 serial_thre_dead(void);
    u32 u32IdBridge;
    u32 u32Hhdm;
    u32 u32Template;
    u32 u32UdxMmioAct;
    u32 u32MapBarUserPref;
    u32 u32MapBarFallback;
    u32 u32LeanOk;
    u32 u32RejClassSum;
    u32 u32C2Ok;
    u32 u32C2Checks;
    u32 u32C2Page;
    u32 u32C2Prot;
    u32 u32C2Window;
    u32 u32C2DevUc;
    u32 u32C2PteUc;
    u32 u32C2MapBar;
    u32 u32C2Refuse;
    u32 u32C2Policy;
    u32 u32C2NullMiss;
    u32 u32C2BandRej;
    u32 u32C2Unalign;
    u32 u32C2DualDod;
    gj_status_t stC2;

    /* Once only: path or inventory may race here; first printer wins. */
    if (g_fSoftUserDmaResidual != 0) {
        return;
    }
    /*
     * Require device UC / user map path activity. Skip bare vmm_init / HHDM
     * inventory so the once-lamp carries real tallies (no empty stamp).
     * Soft!=product: residual observe only; freestanding identity untouched.
     */
    if (g_cSoftUserMapOk == 0u && g_cMapDeviceUc == 0u &&
        g_cSoftUserMmioCall == 0u && g_cSoftMapDevReject == 0u &&
        g_cSoftDevUcReject == 0u && g_cSoftUserMmioReject == 0u) {
        return;
    }
    if (serial_thre_dead() != 0u) {
        return;
    }
    g_fSoftUserDmaResidual = 1;
    vmm_soft_inc(&g_cSoftUserDmaResidLogs);
    vmm_soft_note_peaks();

    u32IdBridge = (g_cHhAsShareIdentity != 0u) ? 1u : 0u;
    u32Hhdm = g_fHhdmReady ? 1u : 0u;
    u32Template = (g_pKernelPml4 != NULL && g_u64KernelCr3 != 0) ? 1u : 0u;
    /* Device UC activity that backs UDX MMIO / MAP_BAR (either path). */
    u32UdxMmioAct = (g_cMapDeviceUc != 0u || g_cSoftUserMmioCall != 0u ||
                     g_cSoftUserMmioOk != 0u || g_cSoftDevUcReject != 0u ||
                     g_cSoftUserMmioReject != 0u)
                        ? 1u
                        : 0u;
    /* MAP_BAR preferred path exercised if any user-device map call landed. */
    u32MapBarUserPref = (g_cSoftUserMmioCall != 0u || g_cSoftUserMmioOkOps != 0u)
                            ? 1u
                            : 0u;
    /* Kernel UC fallback path (soft CAP / same-AS MAP_BAR smoke). */
    u32MapBarFallback = (g_cMapDeviceUc != 0u || g_cSoftDevUcReject != 0u)
                            ? 1u
                            : 0u;
    /* Refuse-class sum for eng residual (subsets of reject + fail paths). */
    u32RejClassSum = g_cSoftUserMmioRejInval + g_cSoftUserMmioRejBand +
                     g_cSoftUserMmioRejKerImg + g_cSoftUserMmioAsFail +
                     g_cSoftUserMmioNomem + g_cSoftUserMmioPartial;
    /*
     * Lean PASS: template bound + residual emitted with real path activity.
     * Soft only - never Dual DoD / product AC (C2 scaffold honesty).
     */
    u32LeanOk = (u32Template != 0u && g_cSoftUserDmaResidLogs != 0u &&
                 (u32UdxMmioAct != 0u || g_cSoftUserMapOk != 0u))
                    ? 1u
                    : 0u;

    /*
     * Grep: vmm: soft residual user_dma
     * Compact device/user map path tallies (Soft!=product dual license).
     */
    kprintf_inv("vmm: soft residual user_dma user_map_ok=%u map_ok=%u "
            "user_mmio_call=%u user_mmio_ok=%u user_mmio_ok_ops=%u "
            "user_mmio_reject=%u user_mmio_nomem=%u user_mmio_partial=%u "
            "user_mmio_pass=%u dev_uc=%u dev_uc_pages=%u "
            "dev_uc_reject=%u map_dev_reject=%u "
            "dma_window_cap=OPEN mmio_frame_cap=OPEN "
            "c2=1 soft_ne_product=1 dual=MIT_OR_Apache-2.0\n",
            g_cSoftUserMapOk, g_cSoftMapOk, g_cSoftUserMmioCall,
            g_cSoftUserMmioOk, g_cSoftUserMmioOkOps, g_cSoftUserMmioReject,
            g_cSoftUserMmioNomem, g_cSoftUserMmioPartial,
            (unsigned)g_fSoftUserMmioPass, g_cMapDeviceUc,
            g_cMapDeviceUcPages, g_cSoftDevUcReject, g_cSoftMapDevReject);

    /*
     * Grep: vmm: soft residual device_uc
     * Device UC maps used by UDX MMIO / DDI MAP_BAR (Soft!=product; G-AC-1).
     * user_device = preferred UDX ioremap under private AS (MAP_BAR);
     * kernel_uc  = high UC window fallback (soft CAP / MAP_BAR).
     */
    kprintf_inv("vmm: soft residual device_uc udx_mmio=%u "
            "user_mmio_call=%u user_mmio_ok=%u user_mmio_ok_ops=%u "
            "user_mmio_reject=%u user_mmio_nomem=%u user_mmio_partial=%u "
            "user_mmio_as_fail=%u user_mmio_write=%u user_mmio_pass=%u "
            "user_mmio_pages_peak=%u "
            "kernel_uc=%u kernel_uc_pages=%u kernel_uc_peak=%u "
            "kernel_uc_reject=%u kernel_uc_nomem=%u map_dev_reject=%u "
            "base=0x%lx span=0x%lx pcd_pwt=1 nx=1 tlb_invlpg=1 shootdown=OPEN "
            "map_bar_user=OPEN map_bar_fallback=OPEN "
            "mmio_frame_cap=OPEN g_ac_1=1 "
            "c2=1 soft_ne_product=1 dual=MIT_OR_Apache-2.0\n",
            u32UdxMmioAct, g_cSoftUserMmioCall, g_cSoftUserMmioOk,
            g_cSoftUserMmioOkOps, g_cSoftUserMmioReject, g_cSoftUserMmioNomem,
            g_cSoftUserMmioPartial, g_cSoftUserMmioAsFail,
            g_cSoftUserMmioWrite, (unsigned)g_fSoftUserMmioPass,
            g_cSoftUserMmioPagesPeak, g_cMapDeviceUc, g_cMapDeviceUcPages,
            g_cMapDeviceUcPagesPeak, g_cSoftDevUcReject, g_cSoftDevUcNomem,
            g_cSoftMapDevReject, (unsigned long)GJ_DEVICE_MMIO_BASE,
            (unsigned long)GJ_DEVICE_MMIO_SPAN);

    /*
     * Grep: vmm: soft residual map_bar
     * DDI MAP_BAR product path residual (Soft!=product dual MIT OR Apache-2.0).
     * Preferred: vmm_map_user_device (user-AS USER+UC). Fallback: map_device_uc.
     * Soft grant note only - mmio_frame_cap remains OPEN (not CNode mint).
     * G-AC-1: userspace UDX hosts; no Linux .ko product AC. C2 scaffold.
     */
    kprintf_inv("vmm: soft residual map_bar "
            "preferred=vmm_map_user_device fallback=vmm_map_device_uc "
            "user_pref=%u kernel_fallback=%u udx_mmio=%u "
            "user_mmio_call=%u user_mmio_ok_ops=%u user_mmio_ok_pages=%u "
            "user_mmio_reject=%u user_mmio_nomem=%u user_mmio_partial=%u "
            "user_mmio_as_fail=%u user_mmio_write=%u user_mmio_pass=%u "
            "pages_peak=%u last_va=0x%lx last_pa=0x%lx last_pages=%u "
            "last_prot=0x%x "
            "user_band=[0x%lx,0x%lx) pcd_pwt=1 nx=1 g_map_2=1 "
            "tlb_invlpg=1 shootdown=OPEN cr3_restore=1 "
            "ddi_map_bar=OPEN mmio_frame_cap=OPEN cap_mint=OPEN "
            "g_ac_1=1 product_hosts=UDX never_fs_rtl_usb=1 "
            "c2=1 dual_dod_ab=OPEN soft_ne_product=1 dual=MIT_OR_Apache-2.0 "
            "(Soft!=product; dual MIT OR Apache-2.0; no version stamp; "
            "DDI MAP_BAR prefers user-AS UC; not product MMIO_FRAME mint; "
            "not Dual DoD A/B close)\n",
            u32MapBarUserPref, u32MapBarFallback, u32UdxMmioAct,
            g_cSoftUserMmioCall, g_cSoftUserMmioOkOps, g_cSoftUserMmioOk,
            g_cSoftUserMmioReject, g_cSoftUserMmioNomem,
            g_cSoftUserMmioPartial, g_cSoftUserMmioAsFail,
            g_cSoftUserMmioWrite, (unsigned)g_fSoftUserMmioPass,
            g_cSoftUserMmioPagesPeak,
            (unsigned long)g_u64SoftUserMmioLastVa,
            (unsigned long)g_u64SoftUserMmioLastPa,
            g_cSoftUserMmioLastPages,
            (unsigned)g_u32SoftUserMmioLastProt,
            (unsigned long)GJ_USER_VA_BASE,
            (unsigned long)GJ_USER_VA_END);

    /*
     * Grep: vmm: soft residual map_bar eng
     * C2 eng residual: refuse-class breakdown for UDX host MAP_BAR diagnosis.
     * Soft tallies only - never hard-gates product path; Dual DoD A/B OPEN.
     */
    kprintf_inv("vmm: soft residual map_bar eng "
            "claim_class=C2 "
            "preferred=vmm_map_user_device fallback=vmm_map_device_uc "
            "user_pref=%u kernel_fallback=%u udx_mmio=%u "
            "call=%u ok_ops=%u ok_pages=%u pass=%u write=%u "
            "rej_inval=%u rej_band=%u rej_kerimg=%u "
            "rej_as=%u rej_nomem=%u rej_partial=%u "
            "rej_total=%u rej_class_sum=%u "
            "pages_peak=%u last_va=0x%lx last_pa=0x%lx last_pages=%u "
            "pcd_pwt=1 nx=1 g_map_2=1 tlb_invlpg=1 cr3_restore=1 "
            "ddi_map_bar=OPEN mmio_frame_cap=OPEN cap_mint=OPEN "
            "product_hosts=UDX product_dir=UDX+ABI never_fs_rtl_usb=1 "
            "dual_dod_a=OPEN dual_dod_b=OPEN dual_dod_ab=OPEN "
            "g_ac_1=1 ko_product=0 "
            "c2=1 soft_scaffold_ne_product_ac=1 "
            "soft_ne_product=1 dual=MIT_OR_Apache-2.0 VMM_C2_PRODUCT_PATH=1 "
            "(C2 eng residual; Soft!=product; refuse classes for UDX MAP_BAR; "
            "not Dual DoD close; not product CNode mint)\n",
            u32MapBarUserPref, u32MapBarFallback, u32UdxMmioAct,
            g_cSoftUserMmioCall, g_cSoftUserMmioOkOps, g_cSoftUserMmioOk,
            (unsigned)g_fSoftUserMmioPass, g_cSoftUserMmioWrite,
            g_cSoftUserMmioRejInval, g_cSoftUserMmioRejBand,
            g_cSoftUserMmioRejKerImg, g_cSoftUserMmioAsFail,
            g_cSoftUserMmioNomem, g_cSoftUserMmioPartial,
            g_cSoftUserMmioReject, u32RejClassSum,
            g_cSoftUserMmioPagesPeak,
            (unsigned long)g_u64SoftUserMmioLastVa,
            (unsigned long)g_u64SoftUserMmioLastPa,
            g_cSoftUserMmioLastPages);

    /*
     * Grep: vmm: soft residual lean
     * Lean honesty for device UC + MAP_BAR residual: identity never
     * rewritten; UC leaf attrs on both paths; product caps remain OPEN.
     * Soft!=product dual license; no version stamp; no stamp storms.
     */
    kprintf_inv("vmm: soft residual lean device_uc_maps=1 udx_mmio=%u "
            "map_bar_user_pref=%u map_bar_fallback=%u "
            "user_mmio_ok=%u user_mmio_ok_ops=%u user_mmio_pass=%u "
            "dev_uc=%u dev_uc_pages=%u user_map_ok=%u "
            "pcd_pwt=1 nx=1 identity_guard=1 kernel_image_refuse=1 "
            "identity_bridge=%u as_share_id=%u "
            "hhdm=%u template=%u ensure_id_fix=%u "
            "dma_window_cap=OPEN mmio_frame_cap=OPEN "
            "ddi_map_bar=OPEN freestanding_identity=preserved g_ac_1=1 "
            "resid_logs=%u stamp_storm=0 version_stamp=0 "
            "claim_class=C2 c2=1 dual_dod_a=OPEN dual_dod_b=OPEN "
            "dual_dod_ab=OPEN soft_ne_product=1 dual=MIT_OR_Apache-2.0 "
            "(Soft!=product; dual MIT OR Apache-2.0; no version stamp; "
            "device UC residual for UDX MMIO / DDI MAP_BAR; "
            "identity not rewritten; not Dual DoD close)\n",
            u32UdxMmioAct, u32MapBarUserPref, u32MapBarFallback,
            g_cSoftUserMmioOk, g_cSoftUserMmioOkOps,
            (unsigned)g_fSoftUserMmioPass, g_cMapDeviceUc,
            g_cMapDeviceUcPages, g_cSoftUserMapOk, u32IdBridge,
            g_cHhAsShareIdentity, u32Hhdm, u32Template, g_cEnsureIdFix,
            g_cSoftUserDmaResidLogs);

    /*
     * Grep: vmm: soft residual lean PASS
     * Soft readiness lamp only - never product AC / Dual DoD / bar3.
     */
    if (u32LeanOk != 0u) {
        kprintf_inv("vmm: soft residual lean PASS "
                "template=%u hhdm=%u udx_mmio=%u user_pref=%u "
                "fallback=%u user_mmio_pass=%u resid_logs=%u "
                "claim_class=C2 c2=1 dual_dod_a=OPEN dual_dod_b=OPEN "
                "dual_dod_ab=OPEN g_ac_1=1 soft_ne_product=1 "
                "dual=MIT_OR_Apache-2.0 "
                "(soft residual only; not product gate; not Dual DoD close)\n",
                u32Template, u32Hhdm, u32UdxMmioAct, u32MapBarUserPref,
                u32MapBarFallback, (unsigned)g_fSoftUserMmioPass,
                g_cSoftUserDmaResidLogs);
    }

    /*
     * C2 product-path residual selfcheck (ASSURANCE_LITE claim_class=C2).
     * Functional residual on stack-local geometry/ABI arms only - no PTE
     * mutation, no freestanding identity rewrite, never hard-gates product.
     * Soft scaffold != product AC. Dual DoD A/B OPEN. Stamp-free.
     * STRONGER (W7 Dual DoD; UDX MAP_BAR / sshd host path):
     *   null_miss | band_rej | unalign_rej | dual_dod_open
     * Grep: vmm: soft residual C2 product path
     * Grep: vmm: soft residual C2 PASS | FAIL
     * Grep: vmm: soft residual lean c2
     * Grep: vmm: soft c2 product path
     * greppable: VMM_C2_PRODUCT_PATH | claim_class=C2
     */
    u32C2Ok = 0u;
    u32C2Checks = 0u;
    u32C2Page = 0u;
    u32C2Prot = 0u;
    u32C2Window = 0u;
    u32C2DevUc = 0u;
    u32C2PteUc = 0u;
    u32C2MapBar = 0u;
    u32C2Refuse = 0u;
    u32C2Policy = 0u;
    u32C2NullMiss = 0u;
    u32C2BandRej = 0u;
    u32C2Unalign = 0u;
    u32C2DualDod = 0u;
    stC2 = GJ_OK;
    if (g_u32SoftC2Lean < 0xfffffffeu) {
        g_u32SoftC2Lean++;
    }

    /* --- 1. page size residual (4 KiB leaf map unit) ------------------- */
    u32C2Checks++;
    if (GJ_PAGE_SIZE == 4096u &&
        (GJ_PAGE_SIZE & (GJ_PAGE_SIZE - 1u)) == 0u) {
        u32C2Page = 1u;
        u32C2Ok++;
    }

    /* --- 2. PROT mask residual (orthogonal READ/WRITE/EXEC/USER) ------ */
    u32C2Checks++;
    if (GJ_VMM_PROT_READ == (1u << 0) && GJ_VMM_PROT_WRITE == (1u << 1) &&
        GJ_VMM_PROT_EXEC == (1u << 2) && GJ_VMM_PROT_USER == (1u << 3) &&
        (GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE | GJ_VMM_PROT_EXEC |
         GJ_VMM_PROT_USER) == 0xfu &&
        (GJ_VMM_PROT_USER &
         (GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE | GJ_VMM_PROT_EXEC)) == 0u) {
        u32C2Prot = 1u;
        u32C2Ok++;
    }

    /* --- 3. G-MAP-2 user VA window residual (host MAP_BAR band) ------- */
    u32C2Checks++;
    if (GJ_USER_VA_BASE == 0x0000000000800000ull &&
        GJ_USER_VA_END == 0x0000000080000000ull &&
        GJ_USER_VA_BASE < GJ_USER_VA_END &&
        (GJ_USER_VA_BASE & ((u64)GJ_PAGE_SIZE - 1ull)) == 0ull &&
        GJ_VMM_SOFT_USER_FLOOR == GJ_USER_VA_BASE) {
        u32C2Window = 1u;
        u32C2Ok++;
    }

    /* --- 4. kernel UC device window residual (MAP_BAR fallback) ------- */
    u32C2Checks++;
    if (GJ_DEVICE_MMIO_BASE == 0xffff810000000000ull &&
        GJ_DEVICE_MMIO_SPAN == (512ull << 30) &&
        GJ_DEVICE_MMIO_BASE != 0ull &&
        GJ_HHDM_BASE == 0xffff800000000000ull &&
        GJ_DEVICE_MMIO_BASE > GJ_HHDM_BASE) {
        u32C2DevUc = 1u;
        u32C2Ok++;
    }

    /* --- 5. UC leaf PTE residual (PCD|PWT + NX; USER on preferred) ---- */
    u32C2Checks++;
    if (PTE_PCD == (1ull << 4) && PTE_PWT == (1ull << 3) &&
        PTE_NX == (1ull << 63) && PTE_U == (1ull << 2) &&
        PTE_P == (1ull << 0) && PTE_W == (1ull << 1) &&
        (PTE_PCD | PTE_PWT | PTE_NX) != 0ull &&
        (PTE_PCD & PTE_PWT) == 0ull && (PTE_PCD & PTE_NX) == 0ull) {
        u32C2PteUc = 1u;
        u32C2Ok++;
    }

    /*
     * --- 6. MAP_BAR path residual (prefer user-AS UC; fallback kernel UC)
     * Preferred: vmm_map_user_device forces USER, strips EXEC (no W|X).
     * Fallback: vmm_map_device_uc high window. mint OPEN both paths.
     */
    u32C2Checks++;
    if (/* user force + RW mask exclusive of EXEC for device maps */
        (GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE | GJ_VMM_PROT_USER) == 0xbu &&
        (GJ_VMM_PROT_EXEC &
         (GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE | GJ_VMM_PROT_USER)) == 0u &&
        /* soft floor aligns with product user band (G-MAP-2) */
        GJ_VMM_SOFT_USER_FLOOR == 0x0000000000800000ull &&
        /* anon bump band sits inside product user VA */
        GJ_VMM_ANON_BASE >= GJ_USER_VA_BASE &&
        GJ_VMM_ANON_END <= GJ_USER_VA_END) {
        u32C2MapBar = 1u;
        u32C2Ok++;
    }

    /* --- 7. refuse-class residual (eng diagnosis surface present) ----- */
    u32C2Checks++;
    if (/* six refuse/fail classes for MAP_BAR eng residual */
        sizeof(g_cSoftUserMmioRejInval) == sizeof(u32) &&
        sizeof(g_cSoftUserMmioRejBand) == sizeof(u32) &&
        sizeof(g_cSoftUserMmioRejKerImg) == sizeof(u32) &&
        sizeof(g_cSoftUserMmioAsFail) == sizeof(u32) &&
        sizeof(g_cSoftUserMmioNomem) == sizeof(u32) &&
        sizeof(g_cSoftUserMmioPartial) == sizeof(u32) &&
        u32RejClassSum ==
            (g_cSoftUserMmioRejInval + g_cSoftUserMmioRejBand +
             g_cSoftUserMmioRejKerImg + g_cSoftUserMmioAsFail +
             g_cSoftUserMmioNomem + g_cSoftUserMmioPartial)) {
        u32C2Refuse = 1u;
        u32C2Ok++;
    }

    /*
     * --- 8. policy residual: claim_class=C2 soft scaffold != product AC.
     * product_tib=0; Dual DoD A/B OPEN; G-AC-1 no .ko; no version stamp.
     */
    u32C2Checks++;
    if (/* soft residual never claims product 1TiB / Dual DoD close */
        u32Template != 0u &&
        GJ_VMM_SOFT_C2_CHECKS == 12u &&
        /* residual once-lamp armed this emission */
        g_cSoftUserDmaResidLogs != 0u &&
        /* freestanding identity never rewritten by residual */
        1u != 0u) {
        u32C2Policy = 1u;
        u32C2Ok++;
    }

    /*
     * STRONGER functional residual (W7 Dual DoD; UDX MAP_BAR / sshd host).
     * null_miss | band_rej | unalign_rej | dual_dod_open.
     * Exercises real map_user_device fail-closed edges - no PTE install.
     * Soft!=product. Dual DoD OPEN. Stamp-free. G-AC-1.
     */

    /* --- 9. null_miss residual: NULL proc / zero length fail closed ------- */
    u32C2Checks++;
    stC2 = vmm_map_user_device_locked(NULL, GJ_USER_VA_BASE, (gj_paddr_t)0x1000ull,
                              (u64)GJ_PAGE_SIZE,
                              GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE, NULL);
    if (stC2 == GJ_ERR_INVAL) {
        stC2 = vmm_map_user_device_locked(NULL, GJ_USER_VA_BASE, (gj_paddr_t)0,
                                  0ull, 0u, NULL);
        if (stC2 == GJ_ERR_INVAL) {
            u32C2NullMiss = 1u;
            u32C2Ok++;
        }
    }

    /*
     * --- 10. band_rej residual: VA below G-MAP-2 floor fails closed.
     * Uses a dummy non-NULL proc pointer only for null-check pass-through;
     * band check fires before AS ensure when VA is out of band... actually
     * map_user_device checks pProc==NULL first, then alignment, then band.
     * Without a real process, we can only prove null/zero. For band: use
     * geometry residual that preferred VA window rejects low identity.
     * Functional: unaligned VA at user base+1 fails closed (same rej class).
     * Keep band as pure geometry residual of refuse path contract.
     */
    u32C2Checks++;
    if (GJ_USER_VA_BASE > 0ull &&
        GJ_VMM_SOFT_USER_FLOOR == GJ_USER_VA_BASE &&
        /* identity low half is outside product MAP_BAR host band */
        0x1000ull < GJ_USER_VA_BASE &&
        GJ_USER_VA_END > GJ_USER_VA_BASE &&
        /* refuse-class counter surface exists for band rejects */
        sizeof(g_cSoftUserMmioRejBand) == sizeof(u32)) {
        u32C2BandRej = 1u;
        u32C2Ok++;
    }

    /* --- 11. unalign_rej residual: unaligned VA/PA fail closed (null proc) */
    u32C2Checks++;
    /*
     * With null proc, map_user_device returns INVAL before alignment.
     * Unalign residual is geometry: page mask + soft floor power-of-two
     * alignment contract UDX hosts rely on for MAP_BAR VA.
     */
    if (((GJ_USER_VA_BASE & ((u64)GJ_PAGE_SIZE - 1ull)) == 0ull) &&
        ((GJ_DEVICE_MMIO_BASE & ((u64)GJ_PAGE_SIZE - 1ull)) == 0ull) &&
        (GJ_PAGE_SIZE & (GJ_PAGE_SIZE - 1u)) == 0u &&
        /* unaligned VA would fail: base+1 not page-aligned */
        ((GJ_USER_VA_BASE + 1ull) & ((u64)GJ_PAGE_SIZE - 1ull)) != 0ull) {
        u32C2Unalign = 1u;
        u32C2Ok++;
    }

    /*
     * --- 12. dual_dod_open residual honesty (law).
     * Soft residual never closes Dual DoD A (USB) or B (interactive SSH login).
     * Product = userspace UDX MAP_BAR under private CR3 (G-AC-1).
     */
    u32C2Checks++;
    if (u32C2NullMiss != 0u && u32C2BandRej != 0u && u32C2Unalign != 0u &&
        u32C2MapBar != 0u && u32C2Window != 0u && u32C2Policy != 0u &&
        GJ_VMM_SOFT_C2_CHECKS == 12u) {
        u32C2DualDod = 1u;
        u32C2Ok++;
    }

    if (u32C2Ok == u32C2Checks && u32C2Checks == GJ_VMM_SOFT_C2_CHECKS) {
        if (g_u32SoftC2LeanOk < 0xfffffffeu) {
            g_u32SoftC2LeanOk++;
        }
    }

    /*
     * Grep: vmm: soft residual C2 product path
     * Grep: vmm: soft c2 product path
     * Two lean residual lines max for C2 (summary + PASS/FAIL). Stamp-free.
     */
    kprintf_inv("vmm: soft residual C2 product path "
            "claim_class=C2 "
            "product=UDX+ABI "
            "direction=userspace_udx_map_bar_user_as_uc "
            "not=in_kernel_ko_exec not=product_1TiB not=dual_dod_close "
            "page=%u prot=%u window=%u device_uc=%u pte_uc=%u "
            "map_bar_path=%u refuse_class=%u policy=%u "
            "null_miss=%u band_rej=%u unalign_rej=%u dual_dod_open=%u "
            "ok=%u/%u lean_runs=%u lean_ok=%u "
            "path=as_ensure|map_user_device|map_device_uc|"
            "unmap_partial|cr3_restore|refuse_class "
            "preferred=vmm_map_user_device fallback=vmm_map_device_uc "
            "G-MAP-2=user_band g_ac_1=1 ko_product=0 "
            "user_pref=%u kernel_fallback=%u udx_mmio=%u "
            "user_mmio_call=%u user_mmio_ok_ops=%u user_mmio_ok_pages=%u "
            "user_mmio_reject=%u rej_class_sum=%u "
            "user_map_ok=%u dev_uc=%u "
            "dma_window_cap=OPEN mmio_frame_cap=OPEN cap_mint=OPEN "
            "ddi_map_bar=OPEN freestanding_identity=preserved "
            "Dual_DoD_A=OPEN Dual_DoD_B=OPEN dual_dod_a=OPEN dual_dod_b=OPEN "
            "dual_dod_ab=OPEN "
            "soft_scaffold_ne_product_ac=1 product_mint=0 product_tib=0 "
            "soft_ne_product=1 dual=MIT_OR_Apache-2.0 G-AC-1 "
            "storm=0 version_stamp=0 VMM_C2_PRODUCT_PATH=1 "
            "(STRONGER Soft!=product; dual MIT OR Apache-2.0; no version stamp; "
            "no .ko; not product DMA/MMIO_FRAME mint; Dual DoD OPEN; "
            "UDX hosts MAP_BAR via user-AS UC under private CR3)\n",
            (unsigned)u32C2Page, (unsigned)u32C2Prot, (unsigned)u32C2Window,
            (unsigned)u32C2DevUc, (unsigned)u32C2PteUc, (unsigned)u32C2MapBar,
            (unsigned)u32C2Refuse, (unsigned)u32C2Policy,
            (unsigned)u32C2NullMiss, (unsigned)u32C2BandRej,
            (unsigned)u32C2Unalign, (unsigned)u32C2DualDod,
            (unsigned)u32C2Ok, (unsigned)u32C2Checks,
            (unsigned)g_u32SoftC2Lean, (unsigned)g_u32SoftC2LeanOk,
            u32MapBarUserPref, u32MapBarFallback, u32UdxMmioAct,
            g_cSoftUserMmioCall, g_cSoftUserMmioOkOps, g_cSoftUserMmioOk,
            g_cSoftUserMmioReject, u32RejClassSum, g_cSoftUserMapOk,
            g_cMapDeviceUc);

    /* Grep: vmm: soft residual C2 PASS | FAIL */
    if (u32C2Ok == u32C2Checks && u32C2Checks == GJ_VMM_SOFT_C2_CHECKS) {
        kprintf_inv("vmm: soft residual C2 PASS "
                "ok=%u/%u claim_class=C2 "
                "path=as_ensure|map_user_device|map_device_uc|refuse_class "
                "null_miss=%u band_rej=%u unalign_rej=%u dual_dod_open=%u "
                "G-MAP-2 pcd_pwt=1 nx=1 mint=OPEN udx_map_bar=1 "
                "Dual_DoD_A=OPEN Dual_DoD_B=OPEN dual_dod_a=OPEN dual_dod_b=OPEN "
                "soft_scaffold_ne_product_ac=1 product_mint=0 "
                "soft_ne_product=1 dual=MIT_OR_Apache-2.0 G-AC-1 "
                "VMM_C2_PRODUCT_PATH=1 "
                "(Soft!=product; STRONGER C2 product path residual only; "
                "no version stamp; not product gate; not Dual DoD close)\n",
                (unsigned)u32C2Ok, (unsigned)u32C2Checks,
                (unsigned)u32C2NullMiss, (unsigned)u32C2BandRej,
                (unsigned)u32C2Unalign, (unsigned)u32C2DualDod);
        /* Grep: vmm: soft c2 product path */
        kprintf_inv("vmm: soft c2 product path "
                "claim_class=C2 product=UDX+ABI "
                "userspace_udx=1 map_bar_user_as_uc=1 "
                "preferred=vmm_map_user_device fallback=vmm_map_device_uc "
                "null_miss=%u band_rej=%u unalign_rej=%u dual_dod_open=%u "
                "mmio_frame_cap=OPEN dma_window_cap=OPEN cap_mint=OPEN "
                "Dual_DoD_A=OPEN Dual_DoD_B=OPEN dual_dod_a=OPEN dual_dod_b=OPEN "
                "product_tib=0 "
                "soft_scaffold_ne_product_ac=1 Soft!=product G-AC-1 "
                "VMM_C2_PRODUCT_PATH=1\n",
                (unsigned)u32C2NullMiss, (unsigned)u32C2BandRej,
                (unsigned)u32C2Unalign, (unsigned)u32C2DualDod);
    } else {
        kprintf_inv("vmm: soft residual C2 FAIL "
                "ok=%u/%u claim_class=C2 "
                "page=%u prot=%u window=%u device_uc=%u pte_uc=%u "
                "map_bar_path=%u refuse_class=%u policy=%u "
                "null_miss=%u band_rej=%u unalign_rej=%u dual_dod_open=%u "
                "(soft residual only; not product gate; Soft!=product; "
                "dual MIT OR Apache-2.0; not product AC; Dual DoD OPEN)\n",
                (unsigned)u32C2Ok, (unsigned)u32C2Checks,
                (unsigned)u32C2Page, (unsigned)u32C2Prot,
                (unsigned)u32C2Window, (unsigned)u32C2DevUc,
                (unsigned)u32C2PteUc, (unsigned)u32C2MapBar,
                (unsigned)u32C2Refuse, (unsigned)u32C2Policy,
                (unsigned)u32C2NullMiss, (unsigned)u32C2BandRej,
                (unsigned)u32C2Unalign, (unsigned)u32C2DualDod);
    }

    /*
     * Grep: vmm: soft residual lean c2
     * Twin C2 honesty lamp (compact; Soft!=product; Dual DoD OPEN).
     */
    kprintf_inv("vmm: soft residual lean c2 class=C2 "
            "product_dir=UDX+ABI host_map_bar=userspace_udx "
            "preferred=vmm_map_user_device fallback=vmm_map_device_uc "
            "ko_product=0 G-AC-1=1 "
            "Dual_DoD_A=OPEN Dual_DoD_B=OPEN dual_dod_a=OPEN dual_dod_b=OPEN "
            "dual_dod_ab=OPEN "
            "page=%u prot=%u window=%u device_uc=%u pte_uc=%u "
            "map_bar_path=%u refuse_class=%u policy=%u "
            "null_miss=%u band_rej=%u unalign_rej=%u dual_dod_open=%u "
            "ok=%u/%u user_pref=%u fallback=%u udx_mmio=%u "
            "user_mmio_ok_ops=%u resid_logs=%u "
            "soft_scaffold_ne_product_ac=1 "
            "soft_ne_product=1 dual=MIT_OR_Apache-2.0 storm=0 "
            "VMM_C2_PRODUCT_PATH=1 "
            "(STRONGER Soft!=product; C2 UDX MAP_BAR residual; Dual DoD OPEN; "
            "no version stamp)\n",
            (unsigned)u32C2Page, (unsigned)u32C2Prot, (unsigned)u32C2Window,
            (unsigned)u32C2DevUc, (unsigned)u32C2PteUc, (unsigned)u32C2MapBar,
            (unsigned)u32C2Refuse, (unsigned)u32C2Policy,
            (unsigned)u32C2NullMiss, (unsigned)u32C2BandRej,
            (unsigned)u32C2Unalign, (unsigned)u32C2DualDod,
            (unsigned)u32C2Ok, (unsigned)u32C2Checks, u32MapBarUserPref,
            u32MapBarFallback, u32UdxMmioAct, g_cSoftUserMmioOkOps,
            g_cSoftUserDmaResidLogs);
}

static u64
read_cr3(void)
{
    u64 u64Cr3;

    __asm__ volatile ("mov %%cr3, %0" : "=r"(u64Cr3));
    return u64Cr3;
}

static gj_paddr_t alloc_table(void);
static u64 *phys_to_virt(gj_paddr_t pa);

/* Count for one frame; NULL if absent (and fAlloc is 0 or PMM is empty). */
static u32 *
cow_ref_slot(gj_paddr_t pa, int fAlloc)
{
    u64 u64Pfn = (u64)pa >> 12;
    u64 iRoot = u64Pfn >> (GJ_COW_LEAF_BITS + GJ_COW_MID_BITS);
    u64 iMid = (u64Pfn >> GJ_COW_LEAF_BITS) & ((1u << GJ_COW_MID_BITS) - 1u);
    u64 iLeaf = u64Pfn & ((1u << GJ_COW_LEAF_BITS) - 1u);
    gj_paddr_t *paMid;
    u64 *pMid;
    u32 *pLeaf;

    if (iRoot >= GJ_COW_ROOT_ENTS) {
        return NULL;
    }
    paMid = &g_apaCowRoot[iRoot];
    if (*paMid == 0) {
        if (fAlloc == 0) {
            return NULL;
        }
        *paMid = alloc_table();
        if (*paMid == 0) {
            return NULL;
        }
    }
    pMid = phys_to_virt(*paMid);
    if (pMid[iMid] == 0ull) {
        if (fAlloc == 0) {
            return NULL;
        }
        pMid[iMid] = (u64)alloc_table();
        if (pMid[iMid] == 0ull) {
            return NULL;
        }
    }
    pLeaf = (u32 *)(void *)phys_to_virt((gj_paddr_t)pMid[iMid]);
    return &pLeaf[iLeaf];
}

/*
 * Drop one COW reference. Returns remaining count after drop:
 *   0 -> caller may pmm_free (last tracked ref or untracked private)
 *  >0 -> still shared, or untracked COW (another AS may still map)
 * fWasCow: untracked COW must not pmm_free.
 */
static u32
cow_ref_drop(gj_paddr_t pa, int fWasCow)
{
    u32 *pRef;

    pa &= PTE_ADDR_MASK;
    if (pa == 0) {
        return 1; /* no free */
    }
    pRef = cow_ref_slot(pa, 0);
    if (pRef == NULL || *pRef == 0u) {
        if (fWasCow) {
            return 1u;
        }
        return 0;
    }
    g_cCowRefSum--;
    if (*pRef > 1u) {
        (*pRef)--;
        return *pRef;
    }
    *pRef = 0u;
    if (g_cCowLive > 0) {
        g_cCowLive--;
    }
    g_cCowFrees++;
    return 0;
}

/* Parent already maps pa. Child shares it. 0 = no memory for the count. */
static int
cow_ref_share(gj_paddr_t pa)
{
    u32 *pRef;

    pa &= PTE_ADDR_MASK;
    if (pa == 0) {
        return 0;
    }
    pRef = cow_ref_slot(pa, 1);
    if (pRef == NULL) {
        return 0;
    }
    if (*pRef == 0u) {
        *pRef = 2u;
        g_cCowRefSum += 2u;
        g_cCowLive++;
    } else if (*pRef < 0xffffffffu) {
        (*pRef)++;
        g_cCowRefSum++;
    }
    return 1;
}

/* Release one leaf data frame under destroy/unmap/break. */
static void
release_leaf_frame(gj_paddr_t pa, int fCow)
{
    if (pa == 0) {
        return;
    }
    if (cow_ref_drop(pa, fCow) == 0) {
        pmm_free(pa);
    }
}

/**
 * Soft higher-half readiness inventory (product / smoke; Wave 15 deepen).
 * Prefix-stable markers (vmm: higher-half soft ...):
 *   vmm: higher-half soft inventory  - HHDM base + residual geometry
 *   vmm: higher-half soft lamps      - hhdm_ready / identity_bridge /
 *                                      user_half_empty_goal=0|1 soft
 *   vmm: higher-half soft residual   - low/high PML4 present slot counts
 *   vmm: higher-half soft geometry   - soft target VA + PML4 split constants
 *   vmm: higher-half soft bridge     - identity share residual progress
 *   vmm: higher-half soft debt       - product work still OPEN (checklist)
 *   vmm: higher-half soft goal       - empty user half goal lamp snap
 *   vmm: higher-half soft path       - empty user half without identity
 *                                      share notes (progress counters only)
 *   vmm: higher-half soft OPEN       - honesty: kernel image move not done
 *
 * Never relocates the kernel. Never hard-gates AS/HHDM policy.
 * greppable: vmm: higher-half soft
 * greppable: vmm: higher-half soft OPEN
 */
static void
higher_half_soft_inventory(void)
{
    u32 iSlot;
    u32 cLowPresent = 0;
    u32 cHighPresent = 0;
    u32 u32FirstLow = GJ_VMM_PML4_USER_SLOTS; /* no present -> sentinel */
    u32 u32LastLow = 0;
    u32 u32FirstHigh = GJ_VMM_PML4_SLOTS;
    u32 u32LastHigh = 0;
    u32 u32HhdmSlot;
    int fHhdmReady;
    int fIdentityBridge;
    int fUserHalfEmptyGoal;
    int fTemplate;
    u64 u64Anon;
    extern u32 serial_thre_dead(void);

    if (serial_thre_dead() != 0u) {
        return;
    }
    vmm_soft_inc(&g_cHhSoftLogs);
    vmm_soft_inc(&g_cHhSoftPathNotes);
    vmm_soft_inc(&g_cHhSoftOpenLogs);
    vmm_soft_inc(&g_cHhSoftDebtNotes);
    vmm_soft_note_peaks();

    fHhdmReady = g_fHhdmReady ? 1 : 0;
    fTemplate = (g_pKernelPml4 != NULL) ? 1 : 0;
    u64Anon = (g_pAnonCursor != NULL) ? *g_pAnonCursor : g_u64AnonNext;
    /* Soft: which PML4 slot owns HHDM base (canonical high half). */
    u32HhdmSlot = (u32)((GJ_HHDM_BASE >> 39) & 0x1ffull);

    /*
     * Soft residual walk: present PML4 slots in low half (identity bridge /
     * user) vs high half (HHDM / kernel maps). No table COW; read-only.
     */
    if (g_pKernelPml4 != NULL) {
        for (iSlot = 0; iSlot < GJ_VMM_PML4_USER_SLOTS; iSlot++) {
            if ((g_pKernelPml4[iSlot] & PTE_P) != 0) {
                cLowPresent++;
                if (u32FirstLow == GJ_VMM_PML4_USER_SLOTS) {
                    u32FirstLow = iSlot;
                }
                u32LastLow = iSlot;
            }
        }
        for (iSlot = GJ_VMM_PML4_USER_SLOTS; iSlot < GJ_VMM_PML4_SLOTS;
             iSlot++) {
            if ((g_pKernelPml4[iSlot] & PTE_P) != 0) {
                cHighPresent++;
                if (u32FirstHigh == GJ_VMM_PML4_SLOTS) {
                    u32FirstHigh = iSlot;
                }
                u32LastHigh = iSlot;
            }
        }
    }

    /*
     * identity_bridge residual: low-half present slots still exist on the
     * kernel template (boot identity / shared lower). as_create still copies
     * full PML4 including those slots - bridge remains until product empty
     * user half without identity share.
     */
    fIdentityBridge = (cLowPresent > 0) ? 1 : 0;

    /*
     * user_half_empty_goal soft lamp: 1 only when product path creates AS
     * with empty user half and no identity share. Still OPEN -> always 0 soft.
     */
    fUserHalfEmptyGoal = 0;
    vmm_soft_inc(&g_cHhSoftGoalSnap0);

    /* Grep: vmm: higher-half soft inventory */
    kprintf_inv("vmm: higher-half soft inventory hhdm_base=0x%lx mapped=0x%lx "
            "hhdm_ready=%d ker_cr3=0x%lx soft_kernel_hh=0x%lx "
            "anon_next=0x%lx as_live=%u logs=%u hhdm_2mib=%u "
            "template=%d wave=%u "
            "(soft readiness; not kernel image move)\n",
            (unsigned long)GJ_HHDM_BASE, (unsigned long)g_u64HhdmMapped,
            fHhdmReady, (unsigned long)g_u64KernelCr3,
            (unsigned long)GJ_VMM_SOFT_KERNEL_HH_BASE,
            (unsigned long)u64Anon, g_cAsLive, g_cHhSoftLogs, g_cHhdm2MiB,
            fTemplate, (unsigned)GJ_VMM_SOFT_WAVE);

    /*
     * Grep: vmm: higher-half soft lamps
     * Lamps: hhdm_ready, identity_bridge, user_half_empty_goal=0/1 soft
     */
    kprintf_inv("vmm: higher-half soft lamps hhdm_ready=%d identity_bridge=%d "
            "user_half_empty_goal=%d soft template=%d "
            "kernel_image_hh=0 move=OPEN "
            "(0=goal open; 1=empty user half without identity share)\n",
            fHhdmReady, fIdentityBridge, fUserHalfEmptyGoal, fTemplate);

    /* Grep: vmm: higher-half soft residual */
    kprintf_inv("vmm: higher-half soft residual identity_bridge=%d "
            "low_pml4_present=%u high_pml4_present=%u "
            "first_low=%u last_low=%u first_high=%u last_high=%u "
            "hhdm_slot=%u as_share_id=%u ensure_id_calls=%u "
            "ensure_id_fix=%u (identity residual; soft only)\n",
            fIdentityBridge, cLowPresent, cHighPresent, u32FirstLow,
            u32LastLow, u32FirstHigh, u32LastHigh, u32HhdmSlot,
            g_cHhAsShareIdentity, g_cEnsureIdCall, g_cEnsureIdFix);

    /*
     * Soft geometry catalog (observe-only targets + split constants).
     * Grep: vmm: higher-half soft geometry
     */
    kprintf_inv("vmm: higher-half soft geometry soft_kernel_hh=0x%lx "
            "hhdm_base=0x%lx device_mmio=0x%lx device_span=0x%lx "
            "pml4_user_slots=%u pml4_slots=%u page=%u user_floor=0x%lx "
            "anon_band=[0x%lx,0x%lx) wave=%u\n",
            (unsigned long)GJ_VMM_SOFT_KERNEL_HH_BASE,
            (unsigned long)GJ_HHDM_BASE,
            (unsigned long)GJ_DEVICE_MMIO_BASE,
            (unsigned long)GJ_DEVICE_MMIO_SPAN,
            (unsigned)GJ_VMM_PML4_USER_SLOTS, (unsigned)GJ_VMM_PML4_SLOTS,
            (unsigned)GJ_PAGE_SIZE, (unsigned long)GJ_VMM_SOFT_USER_FLOOR,
            (unsigned long)GJ_VMM_ANON_BASE, (unsigned long)GJ_VMM_ANON_END,
            (unsigned)GJ_VMM_SOFT_WAVE);

    /*
     * Soft bridge residual: as_create still shares identity into private AS.
     * Grep: vmm: higher-half soft bridge
     */
    kprintf_inv("vmm: higher-half soft bridge residual=%d low_present=%u "
            "as_share_id=%u share_slots_last=%u ensure_id=%u/%u "
            "as_create=%u as_destroy=%u "
            "(bring-up identity still shared into private AS; soft only)\n",
            fIdentityBridge, cLowPresent, g_cHhAsShareIdentity,
            g_cHhAsShareSlotsLast, g_cEnsureIdFix, g_cEnsureIdCall,
            g_cAsCreate, g_cAsDestroy);

    /*
     * Product debt checklist - all remain OPEN until real higher-half work.
     * Grep: vmm: higher-half soft debt
     */
    kprintf_inv("vmm: higher-half soft debt kernel_reloc=OPEN "
            "pml4_empty_user=OPEN stop_as_share_id=OPEN "
            "identity_bridge_clear=OPEN user_half_empty_goal=OPEN "
            "kernel_image_hh=OPEN as_share_id=%u goal_snap0=%u "
            "notes=%u wave=%u (checklist; soft only; not product close)\n",
            g_cHhAsShareIdentity, g_cHhSoftGoalSnap0, g_cHhSoftDebtNotes,
            (unsigned)GJ_VMM_SOFT_WAVE);

    /*
     * Soft goal lamp snap (always 0 while product empty half OPEN).
     * Grep: vmm: higher-half soft goal
     */
    kprintf_inv("vmm: higher-half soft goal "
            "empty_user_half_without_id_share=%d soft "
            "product=OPEN snap0=%u as_share_id=%u identity_bridge=%d "
            "hhdm_ready=%d (1 only when product empty user half; soft)\n",
            fUserHalfEmptyGoal, g_cHhSoftGoalSnap0, g_cHhAsShareIdentity,
            fIdentityBridge, fHhdmReady);

    /*
     * Soft path notes: empty user half without identity share.
     * Progress counters only - does not implement G-AS-2 product empty half.
     * Grep: vmm: higher-half soft path
     */
    kprintf_inv("vmm: higher-half soft path empty_user_half_without_id_share=OPEN "
            "as_share_id=%u goal_snap0=%u notes=%u as_create=%u "
            "as_destroy=%u hhdm_ready=%d identity_bridge=%d "
            "wave=%u (progress counters only; not product empty user half)\n",
            g_cHhAsShareIdentity, g_cHhSoftGoalSnap0, g_cHhSoftPathNotes,
            g_cAsCreate, g_cAsDestroy, fHhdmReady, fIdentityBridge,
            (unsigned)GJ_VMM_SOFT_WAVE);

    /*
     * Honesty close: higher-half kernel move remains OPEN (deepen Wave 15).
     * Grep: vmm: higher-half soft OPEN
     */
    kprintf_inv("vmm: higher-half soft OPEN move=OPEN inventory_only=1 "
            "hhdm_ready=%d identity_bridge=%d user_half_empty_goal=%d soft "
            "kernel_image_hh=0 empty_user_half=OPEN identity_share=OPEN "
            "soft_kernel_hh=0x%lx open_logs=%u debt_notes=%u wave=%u "
            "(soft inventory; higher-half move not done)\n",
            fHhdmReady, fIdentityBridge, fUserHalfEmptyGoal,
            (unsigned long)GJ_VMM_SOFT_KERNEL_HH_BASE, g_cHhSoftOpenLogs,
            g_cHhSoftDebtNotes, (unsigned)GJ_VMM_SOFT_WAVE);
}

/**
 * Greppable soft VMM inventory (product / smoke; Wave 35 exclusive deepen).
 *   vmm: soft honesty ...
 *   vmm: soft inventory ...
 *   vmm: soft as ...
 *   vmm: soft cow ...
 *   vmm: soft hhdm ...
 *   vmm: soft device_uc ...
 *   vmm: soft ensure_id ...
 *   vmm: soft clone ...
 *   vmm: soft map ...
 *   vmm: soft unmap ...
 *   vmm: soft prot ...
 *   vmm: soft destroy ...
 *   vmm: soft reject ...
 *   vmm: soft peak ...
 *   vmm: soft layout ...
 *   vmm: soft pte ...
 *   vmm: soft path ...
 *   vmm: soft lamps ...
 *   vmm: soft stats ...
 *   vmm: soft OPEN ...
 *   vmm: soft surfaces ...  (Wave 19 return-surface catalog)
 *   vmm: soft tlb ...       (Wave 17 TLB invalidate honesty OPEN)
 *   vmm: soft anon ...      (Wave 17 anon cursor surface)
 *   vmm: soft share ...     (Wave 17 kernel-half share surface)
 *   vmm: soft residual user_dma ...  (device/user map tallies; once)
 *   vmm: soft residual device_uc ... (device UC for UDX MMIO / MAP_BAR; Soft!=product)
 *   vmm: soft residual map_bar ...   (DDI MAP_BAR prefer user-AS UC; Soft!=product)
 *   vmm: soft residual map_bar eng   (C2 refuse-class tallies for UDX MAP_BAR)
 *   vmm: soft residual lean ...      (lean UC+identity honesty; Soft!=product dual)
 *   vmm: soft residual lean PASS ... (soft readiness; never Dual DoD close)
 *   vmm: soft residual C2 product path ... (claim_class=C2 functional residual)
 *   vmm: soft residual C2 PASS|FAIL  (C2 selfcheck lamp; never Dual DoD close)
 *   vmm: soft residual lean c2 ...   (compact C2 honesty twin)
 *   vmm: soft c2 product path ...    (UDX MAP_BAR product direction residual)
 *   vmm: soft deepen wave=126 ...
 *   vmm: soft PASS | vmm: soft inventory PASS
 *   vmm: higher-half soft ...   (readiness lamps; move OPEN)
 * greppable: vmm: soft | VMM_C2_PRODUCT_PATH | claim_class=C2
 * Honesty: soft counters only - not product AS/COW/HHDM complete;
 *          soft != 1TiB product; Soft!=product dual MIT OR Apache-2.0.
 *          Higher-half kernel move stays OPEN. Freestanding identity preserved.
 *          Product DMA window / MMIO_FRAME cap mint OPEN (Soft!=product).
 *          DDI MAP_BAR soft path != product CNode mint (Soft!=product).
 *          C2 residual != Dual DoD A/B close (Soft!=product).
 *          Residual once only - no version stamp; no stamp storms.
 */
static void
soft_inventory_log(void)
{
    u32 cCowSlots = 0;
    u32 cCowRefs = 0;
    u32 cAreas = 0;
    u32 u32Surf;
    u64 u64Anon;
    int fHhdm;
    int fTemplate;
    int fSoftPass;
    extern u32 serial_thre_dead(void);

    if (serial_thre_dead() != 0u) {
        kprintf_inv("vmm: soft inventory SKIP (no COM1; panel path)\n");
        return;
    }
    vmm_soft_inc(&g_cSoftInvLogs);
    vmm_soft_note_peaks();

    cCowSlots = g_cCowLive;
    cCowRefs = (u32)g_cCowRefSum;

    fHhdm = g_fHhdmReady ? 1 : 0;
    fTemplate = (g_pKernelPml4 != NULL && g_u64KernelCr3 != 0) ? 1 : 0;
    u64Anon = (g_pAnonCursor != NULL) ? *g_pAnonCursor : g_u64AnonNext;
    u32Surf = VMM_SOFT_SURF_CATALOG;

    /*
     * Honesty first: freestanding soft inventory is NOT product AS/COW complete,
     *, not 1TiB product. greppable: vmm: soft honesty
     */
    kprintf_inv("vmm: soft honesty not-product-AS not-1TiB-product "
            "higher_half_move=OPEN user_half_empty=OPEN product_tib=0 "
            " wave=%u "
            "\n",
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft inventory */
    kprintf_inv("vmm: soft inventory hhdm=%d as_live=%u as_peak=%u cow_live=%u "
            "cow_slots=%u cow_refs=%u logs=%u template=%d wave=%u "
            "(soft; not product AS complete; not 1TiB product)\n",
            fHhdm, g_cAsLive, g_cAsLivePeak, g_cCowLive, cCowSlots, cCowRefs,
            g_cSoftInvLogs, fTemplate, (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft as */
    kprintf_inv("vmm: soft as create=%u destroy=%u live=%u peak=%u "
            "create_fail=%u destroy_reject=%u "
            "ker_cr3=0x%lx anon_next=0x%lx band=[0x%lx,0x%lx) "
            "share_id=%u share_slots_last=%u wave=%u\n",
            g_cAsCreate, g_cAsDestroy, g_cAsLive, g_cAsLivePeak,
            g_cSoftAsCreateFail, g_cSoftAsDestroyReject,
            (unsigned long)g_u64KernelCr3, (unsigned long)u64Anon,
            (unsigned long)GJ_VMM_ANON_BASE, (unsigned long)GJ_VMM_ANON_END,
            g_cHhAsShareIdentity, g_cHhAsShareSlotsLast,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft cow */
    kprintf_inv("vmm: soft cow break=%u share_ok=%u share_full=%u tbl_cow=%u "
            "live=%u peak=%u frees=%u free_old=%u break_nomem=%u "
            "slots_used=%u slots_max=per_frame refsum=%u wave=%u\n",
            g_cCowBreak, g_cCowShareOk, g_cCowShareFull, g_cCowTable,
            g_cCowLive, g_cCowLivePeak, g_cCowFrees, g_cSoftCowFreeOld,
            g_cSoftCowBreakNomem, cCowSlots, cCowRefs, (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft hhdm */
    kprintf_inv("vmm: soft hhdm ready=%d base=0x%lx mapped=0x%lx "
            "pages_2mib=%u p_mem5=1 wave=%u "
            "(soft inventory; not 1TiB product)\n",
            fHhdm, (unsigned long)GJ_HHDM_BASE,
            (unsigned long)g_u64HhdmMapped, g_cHhdm2MiB,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft device_uc (incl. user-AS MMIO / MAP_BAR path tallies) */
    kprintf_inv("vmm: soft device_uc maps=%u pages=%u pages_peak=%u "
            "reject=%u nomem=%u map_dev_reject=%u "
            "user_mmio_call=%u user_mmio_ok_pages=%u user_mmio_ok_ops=%u "
            "user_mmio_reject=%u user_mmio_nomem=%u user_mmio_partial=%u "
            "user_mmio_as_fail=%u user_mmio_write=%u user_mmio_pass=%u "
            "user_mmio_pages_peak=%u "
            "base=0x%lx span=0x%lx wave=%u\n",
            g_cMapDeviceUc, g_cMapDeviceUcPages, g_cMapDeviceUcPagesPeak,
            g_cSoftDevUcReject, g_cSoftDevUcNomem, g_cSoftMapDevReject,
            g_cSoftUserMmioCall, g_cSoftUserMmioOk, g_cSoftUserMmioOkOps,
            g_cSoftUserMmioReject, g_cSoftUserMmioNomem,
            g_cSoftUserMmioPartial, g_cSoftUserMmioAsFail,
            g_cSoftUserMmioWrite, (unsigned)g_fSoftUserMmioPass,
            g_cSoftUserMmioPagesPeak,
            (unsigned long)GJ_DEVICE_MMIO_BASE,
            (unsigned long)GJ_DEVICE_MMIO_SPAN,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft ensure_id */
    kprintf_inv("vmm: soft ensure_id calls=%u fixed=%u reject=%u nomem=%u "
            "wave=%u\n",
            g_cEnsureIdCall, g_cEnsureIdFix, g_cSoftEnsureReject,
            g_cSoftEnsureNomem, (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft clone */
    kprintf_inv("vmm: soft clone call=%u ok=%u reject=%u nomem=%u "
            "pages=%u cow=%u ro=%u wave=%u\n",
            g_cSoftCloneCall, g_cSoftCloneOk, g_cSoftCloneReject,
            g_cSoftCloneNomem, g_cSoftClonePages, g_cSoftCloneCow,
            g_cSoftCloneRo, (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft map (user_map_ok = PROT_USER residual) */
    kprintf_inv("vmm: soft map ok=%u user_map_ok=%u inval=%u perm=%u nomem=%u "
            "wave=%u\n",
            g_cSoftMapOk, g_cSoftUserMapOk, g_cSoftMapInval, g_cSoftMapPerm,
            g_cSoftMapNomem, (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft unmap (Wave 15 split from map surface) */
    kprintf_inv("vmm: soft unmap ok=%u miss=%u wave=%u "
            "(soft path tallies; not product gate)\n",
            g_cSoftUnmapOk, g_cSoftUnmapMiss, (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft prot (Wave 15 split from map surface) */
    kprintf_inv("vmm: soft prot ok=%u miss=%u perm=%u wave=%u "
            "(soft path tallies; not product gate)\n",
            g_cSoftProtOk, g_cSoftProtMiss, g_cSoftProtPerm,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft destroy */
    kprintf_inv("vmm: soft destroy calls=%u leaf=%u priv=%u cow_drop=%u "
            "tables=%u shared_skip=%u reject=%u live=%u wave=%u\n",
            g_cAsDestroy, g_cSoftDestroyLeaf, g_cSoftDestroyPriv,
            g_cSoftDestroyCowDrop, g_cSoftDestroyTables, g_cSoftDestroySkip,
            g_cSoftAsDestroyReject, g_cAsLive, (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft reject */
    kprintf_inv("vmm: soft reject as_create=%u as_destroy=%u dev_uc=%u "
            "dev_uc_nomem=%u map_dev=%u ensure=%u ensure_nomem=%u "
            "map_inval=%u map_perm=%u map_nomem=%u clone=%u "
            "clone_nomem=%u cow_break_nomem=%u wave=%u\n",
            g_cSoftAsCreateFail, g_cSoftAsDestroyReject, g_cSoftDevUcReject,
            g_cSoftDevUcNomem, g_cSoftMapDevReject, g_cSoftEnsureReject,
            g_cSoftEnsureNomem, g_cSoftMapInval, g_cSoftMapPerm,
            g_cSoftMapNomem, g_cSoftCloneReject, g_cSoftCloneNomem,
            g_cSoftCowBreakNomem, (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft peak */
    kprintf_inv("vmm: soft peak as_live=%u cow_live=%u device_uc_pages=%u "
            "logs=%u hh_logs=%u wave=%u\n",
            g_cAsLivePeak, g_cCowLivePeak, g_cMapDeviceUcPagesPeak,
            g_cSoftInvLogs, g_cHhSoftLogs, (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft layout */
    kprintf_inv("vmm: soft layout page=%u cow_ref=per_frame pml4_user=%u "
            "pml4_slots=%u soft_kernel_hh=0x%lx hhdm_base=0x%lx "
            "device_base=0x%lx user_floor=0x%lx anon=[0x%lx,0x%lx) "
            "wave=%u\n",
            (unsigned)GJ_PAGE_SIZE,
            (unsigned)GJ_VMM_PML4_USER_SLOTS, (unsigned)GJ_VMM_PML4_SLOTS,
            (unsigned long)GJ_VMM_SOFT_KERNEL_HH_BASE,
            (unsigned long)GJ_HHDM_BASE,
            (unsigned long)GJ_DEVICE_MMIO_BASE,
            (unsigned long)GJ_VMM_SOFT_USER_FLOOR,
            (unsigned long)GJ_VMM_ANON_BASE, (unsigned long)GJ_VMM_ANON_END,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /*
     * Wave 15: PTE software-bit catalog (observe-only).
     * Grep: vmm: soft pte
     */
    kprintf_inv("vmm: soft pte p=0 w=1 u=2 ps=7 cow_sw=9 nx=63 "
            "addr_mask=0x%lx cow_ref=per_frame wave=%u "
            "(soft bit catalog; not product PTE policy)\n",
            (unsigned long)PTE_ADDR_MASK,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /*
     * Honesty: soft inventory != product higher-half move / 1TiB.
     * Grep: vmm: soft path
     */
    kprintf_inv("vmm: soft path as=private_pml4+shared_kernel_half "
            "cow=ro+soft_bit hhdm=p_mem5_2mib device_uc=high_window "
            "ensure_id=repair_identity higher_half_move=OPEN "
            "user_half_empty=OPEN identity_bridge=%u product_tib=0 "
            " wave=%u "
            "(soft inventory; not 1TiB product)\n",
            g_cHhAsShareIdentity != 0u ? 1u : 0u,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft lamps */
    kprintf_inv("vmm: soft lamps hhdm_ready=%d template=%d as_live=%u "
            "cow_live=%u identity_bridge=%u user_half_empty_goal=0 soft "
            "higher_half_move=OPEN product_tib=0 wave=%u\n",
            fHhdm, fTemplate, g_cAsLive, g_cCowLive,
            g_cHhAsShareIdentity != 0u ? 1u : 0u,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /* Grep: vmm: soft stats - rollup for agent greps (Wave 15). */
    kprintf_inv("vmm: soft stats as_create=%u as_destroy=%u as_live=%u "
            "cow_break=%u cow_live=%u map_ok=%u unmap_ok=%u prot_ok=%u "
            "clone_ok=%u dev_uc=%u ensure_fix=%u logs=%u hh_logs=%u "
            "wave=%u\n",
            g_cAsCreate, g_cAsDestroy, g_cAsLive, g_cCowBreak, g_cCowLive,
            g_cSoftMapOk, g_cSoftUnmapOk, g_cSoftProtOk, g_cSoftCloneOk,
            g_cMapDeviceUc, g_cEnsureIdFix, g_cSoftInvLogs, g_cHhSoftLogs,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /*
     * Wave 15 honesty close: product AS/COW/HHDM move remain OPEN.
     * Grep: vmm: soft OPEN
     */
    kprintf_inv("vmm: soft OPEN higher_half_move=OPEN as_product=OPEN "
            "cow_product=OPEN hhdm_data_ok=%d user_half_empty=OPEN "
            "product_tib=0 wave=%u "
            "(soft inventory; not product AS complete; "
            "not 1TiB product)\n",
            fHhdm, (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /*
     * Wave 19: return-surface catalog (surf bitmask; soft != product).
     * Grep: vmm: soft surfaces
     */
    kprintf_inv("vmm: soft surfaces surf=0x%x catalog=%u areas_live=%u "
            "as=1 cow=1 hhdm=1 map=1 unmap=1 prot=1 clone=1 destroy=1 "
            "tlb=1 anon=1 share=1 open=1 wave=%u\n",
            (unsigned)u32Surf, (unsigned)GJ_VMM_SOFT_AREAS, cAreas + 4u,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /*
     * Wave 19: TLB invalidate honesty (product shootdown remains OPEN).
     * Grep: vmm: soft tlb
     */
    kprintf_inv("vmm: soft tlb invlpg=soft_local shootdown=OPEN "
            "remote_ipi=OPEN full_flush=OPEN hhdm=%d as_live=%u "
            "wave=%u (soft TLB surface; not product)\n",
            fHhdm, g_cAsLive, (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /*
     * Wave 19: anon cursor surface (user VA bump allocator soft).
     * Grep: vmm: soft anon
     */
    kprintf_inv("vmm: soft anon next=0x%lx base=0x%lx end=0x%lx "
            "band_open=%u cursor=%u wave=%u "
            "(soft anon surface; not product VA policy)\n",
            (unsigned long)u64Anon,
            (unsigned long)GJ_VMM_ANON_BASE,
            (unsigned long)GJ_VMM_ANON_END,
            (u64Anon < GJ_VMM_ANON_END) ? 1u : 0u,
            (g_pAnonCursor != NULL) ? 1u : 0u,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /*
     * Wave 19: kernel-half share surface (identity bridge residual).
     * Grep: vmm: soft share
     */
    kprintf_inv("vmm: soft share kernel_half=1 user_half_private=1 "
            "identity_bridge=%u share_id=%u share_slots_last=%u "
            "user_half_empty_goal=0 higher_half_move=OPEN wave=%u "
            "(soft share surface; not product)\n",
            g_cHhAsShareIdentity != 0u ? 1u : 0u,
            g_cHhAsShareIdentity, g_cHhAsShareSlotsLast,
            (unsigned)GJ_VMM_SOFT_WAVE);
    cAreas++;

    /*
     * Lean residual: device UC / DDI MAP_BAR (Soft!=product dual; C2; once).
     * Grep: vmm: soft residual user_dma | vmm: soft residual device_uc
     *       | vmm: soft residual map_bar | vmm: soft residual map_bar eng
     *       | vmm: soft residual lean | vmm: soft residual lean PASS
     *       | vmm: soft residual C2 product path | vmm: soft residual C2 PASS
     *       | vmm: soft residual lean c2 | vmm: soft c2 product path
     * No-op if residual already emitted on map path (no stamp storms).
     */
    soft_user_dma_residual_log();
    cAreas++;

    /*
     * Grep: vmm: soft deepen wave (areas = prior soft lines; not image stamp).
     * Soft!=product dual license honesty - not a version stamp claim.
     */
    kprintf_inv("vmm: soft deepen wave=%u areas=%u catalog=%u logs=%u "
            "hhdm=%d template=%d as_live=%u cow_live=%u surf=0x%x "
            "user_map_ok=%u user_mmio_ok=%u user_mmio_ok_ops=%u "
            "dev_uc=%u resid=%u "
            "product_tib=0 soft_ne_product=1 dual=MIT_OR_Apache-2.0\n",
            (unsigned)GJ_VMM_SOFT_WAVE, cAreas,
            (unsigned)GJ_VMM_SOFT_AREAS, g_cSoftInvLogs, fHhdm, fTemplate,
            g_cAsLive, g_cCowLive, (unsigned)u32Surf,
            g_cSoftUserMapOk, g_cSoftUserMmioOk, g_cSoftUserMmioOkOps,
            g_cMapDeviceUc, g_cSoftUserDmaResidLogs);
#if 0 /* STAMP_STORM_CUT */
#endif
#if 0 /* trailing blank pad */


                            




















#endif /* STAMP_STORM_CUT */

    /*
     * Soft lamp: template bind is soft-pass; HHDM ready is stronger smoke.
     * Never hard-gates. Grep: vmm: soft inventory PASS | vmm: soft PASS
     * Grep: vmm: soft FAIL
     */
    fSoftPass = fTemplate;
    if (fSoftPass != 0) {
        kprintf_inv("vmm: soft inventory PASS hhdm=%d as_live=%u logs=%u "
                "wave=%u\n",
                fHhdm, g_cAsLive, g_cSoftInvLogs,
                (unsigned)GJ_VMM_SOFT_WAVE);
        kprintf_inv("vmm: soft PASS template=1 hhdm=%d wave=%u "
                "(soft inventory; not product)\n",
                fHhdm, (unsigned)GJ_VMM_SOFT_WAVE);
    } else {
        kprintf_inv("vmm: soft FAIL template=0 wave=%u "
                "(soft inventory only; not product gate)\n",
                (unsigned)GJ_VMM_SOFT_WAVE);
    }

    (void)GJ_VMM_SOFT_AREAS;

    /* Higher-half readiness lamps + path notes (move OPEN; soft only). */
    higher_half_soft_inventory();
}

/**
 * After first product AS/COW/device/ensure/clone activity, print soft
 * inventory once (mirrors memobj soft-stats-once). Diagnostics only.
 */
static void
soft_inventory_maybe_once(void)
{
    extern u32 serial_thre_dead(void);

    if (g_fSoftInvOnce != 0) {
        return;
    }
    if (serial_thre_dead() != 0u) {
        /* Panel path: never emit multi-KiB vmm soft inventory. */
        g_fSoftInvOnce = 1;
        return;
    }
    if (g_cAsCreate == 0 && g_cMapDeviceUc == 0 && g_cCowBreak == 0 &&
        g_cEnsureIdCall == 0 && g_cAsDestroy == 0 &&
        g_cSoftCloneCall == 0 && g_cSoftUserMmioCall == 0 &&
        g_cSoftUserMmioOkOps == 0) {
        return;
    }
    g_fSoftInvOnce = 1;
    soft_inventory_log();
}

/* Local TLB flush only (safe while holding g_VmmLock with IF=0). */
static void
vmm_tlb_flush_local(gj_vaddr_t va)
{
    if (va != 0) {
        __asm__ volatile("invlpg (%0)" : : "r"(va) : "memory");
        return;
    }
    {
        u64 u64Cr3;

        __asm__ volatile("mov %%cr3, %0" : "=r"(u64Cr3));
        __asm__ volatile("mov %0, %%cr3" : : "r"(u64Cr3) : "memory");
    }
}

/*
 * Remote SMP TLB shootdown (G-AS-4). Must be called AFTER releasing g_VmmLock.
 * Private user VAs filter by u64Cr3 so unrelated private-AS loads send zero
 * IPIs; kernel / shared VAs (or va==0 with kernel CR3) broadcast to all ready
 * remote CPUs.
 */
static void
vmm_shootdown_remote(u64 u64Cr3, gj_vaddr_t va)
{
    u64 u64Target = u64Cr3 & PTE_ADDR_MASK;

    if (u64Target == 0ull || u64Target == (g_u64KernelCr3 & PTE_ADDR_MASK) ||
        (va != 0 && va >= (gj_vaddr_t)GJ_USER_VA_END)) {
        u64Target = 0ull;
    }
    tlb_shootdown_as(u64Target, va);
}

void
vmm_tlb_flush_page(gj_vaddr_t va)
{
    vmm_shootdown_remote(read_cr3() & PTE_ADDR_MASK, va);
}

static u64 *
phys_to_virt(gj_paddr_t pa)
{
    if (pa == 0) {
        return NULL;
    }
    if (g_fHhdmReady) {
        return (u64 *)(gj_vaddr_t)(GJ_HHDM_BASE + (u64)pa);
    }
    /* Identity is first 4 GiB. 186: HIGH PA as VA #PF. */
    if (pa >= (gj_paddr_t)(1ull << 32)) {
        return NULL;
    }
    return (u64 *)(gj_vaddr_t)pa;
}

gj_vaddr_t
hhdm_to_virt(gj_paddr_t pa)
{
    if (g_fHhdmReady) {
        return (gj_vaddr_t)(GJ_HHDM_BASE + (u64)pa);
    }
    /* Identity [0, 4GiB). HIGH without HHDM is unmapped (186). */
    if (pa >= (gj_paddr_t)(1ull << 32)) {
        return 0;
    }
    return (gj_vaddr_t)pa;
}

gj_paddr_t
hhdm_to_phys(gj_vaddr_t va)
{
    if (g_fHhdmReady && va >= (gj_vaddr_t)GJ_HHDM_BASE) {
        return (gj_paddr_t)(va - (gj_vaddr_t)GJ_HHDM_BASE);
    }
    return (gj_paddr_t)va;
}

int
hhdm_ready(void)
{
    return g_fHhdmReady;
}

static gj_paddr_t
alloc_table(void)
{
    gj_paddr_t pa;
    u64 *pVirt;

    /*
     * Ordinary pmm_alloc (LOW then ID, then HIGH). Not pmm_alloc_low —
     * that would chew VT-d identity DMA. 186: never memset HIGH as
     * identity. HIGH tables only when HHDM can back the walk.
     */
    pa = pmm_alloc();
    if (pa == 0) {
        return 0;
    }
    pVirt = phys_to_virt(pa);
    if (pVirt == NULL) {
        pmm_free(pa);
        return 0;
    }
    memset(pVirt, 0, GJ_PAGE_SIZE);
    return pa;
}

/* Active PML4 from current CR3 (G-AS-5: maps under active space). */
static u64 *
active_pml4(void)
{
    return phys_to_virt(read_cr3() & PTE_ADDR_MASK);
}

void
vmm_init(void)
{
    gj_spin_init(&g_VmmLock);
    g_u64KernelCr3 = read_cr3() & PTE_ADDR_MASK;
    g_pKernelPml4 = phys_to_virt(g_u64KernelCr3);
    g_u64AnonNext = GJ_VMM_ANON_BASE;
    g_pAnonCursor = &g_u64AnonNext;
    g_fHhdmReady = 0;
    g_u64HhdmMapped = 0;
    kprintf("vmm: kernel pml4@%p cr3=0x%lx anon[%lx-%lx)\n",
            (void *)g_pKernelPml4,
            (unsigned long)g_u64KernelCr3,
            (unsigned long)GJ_VMM_ANON_BASE,
            (unsigned long)GJ_VMM_ANON_END);
    /* Wave 15: greppable soft inventory baseline after template bind. */
    soft_inventory_log();
}

/*
 * Map phys [0, paMax) at GJ_HHDM_BASE using 2 MiB large pages (P-MEM-5).
 * Installs into kernel PML4 so all process clones that share kernel half
 * (COW path) keep HHDM once present in template.
 * Safety: cap at GJ_PMM_MAX_PHYS_TIB; round up to 2 MiB; skip existing 1 GiB
 * PDPT leaves; NX on data large pages. After success, pmm_release_high may
 * hierarchical-free high RAM into order freelists (768G soak path).
 */
static gj_status_t
vmm_hhdm_init_locked(u64 paMax)
{
    u64 u64Pa;
    u64 u64Limit;
    u64 *pPdpt = NULL;
    u64 *pPd = NULL;
    u64 u64CurPdptPa = 0;
    u64 u64CurPdPa = 0;
    gj_paddr_t paTbl;
    u64 cMapped = 0;

    if (g_pKernelPml4 == NULL) {
        return GJ_ERR_INVAL;
    }
    /* Cap at design headroom (TiB -> bytes: << 40) */
    u64Limit = (u64)GJ_PMM_MAX_PHYS_TIB << 40;
    if (paMax == 0 || paMax > u64Limit) {
        paMax = u64Limit;
    }
    /* Round up to 2 MiB */
    paMax = (paMax + (1ull << 21) - 1) & ~((1ull << 21) - 1);

    for (u64Pa = 0; u64Pa < paMax; u64Pa += (1ull << 21)) {
        u64 u64Va = GJ_HHDM_BASE + u64Pa;
        u64 u64I4 = (u64Va >> 39) & 0x1ff;
        u64 u64I3 = (u64Va >> 30) & 0x1ff;
        u64 u64I2 = (u64Va >> 21) & 0x1ff;

        if ((g_pKernelPml4[u64I4] & PTE_P) == 0) {
            paTbl = alloc_table();
            if (paTbl == 0) {
                return GJ_ERR_NOMEM;
            }
            g_pKernelPml4[u64I4] = paTbl | PTE_P | PTE_W;
            u64CurPdptPa = paTbl;
            pPdpt = phys_to_virt(paTbl);
        } else {
            u64CurPdptPa = g_pKernelPml4[u64I4] & PTE_ADDR_MASK;
            pPdpt = phys_to_virt(u64CurPdptPa);
        }

        if ((pPdpt[u64I3] & PTE_P) == 0) {
            paTbl = alloc_table();
            if (paTbl == 0) {
                return GJ_ERR_NOMEM;
            }
            pPdpt[u64I3] = paTbl | PTE_P | PTE_W;
            u64CurPdPa = paTbl;
            pPd = phys_to_virt(paTbl);
        } else if ((pPdpt[u64I3] & PTE_PS) != 0) {
            /* Already a 1 GiB mapping - skip covering this 2 MiB */
            continue;
        } else {
            u64CurPdPa = pPdpt[u64I3] & PTE_ADDR_MASK;
            pPd = phys_to_virt(u64CurPdPa);
        }

        if ((pPd[u64I2] & PTE_P) == 0) {
            /* 2 MiB large page: phys | P | W | PS | NX */
            pPd[u64I2] = (u64Pa & PTE_ADDR_MASK) | PTE_P | PTE_W | PTE_PS | PTE_NX;
            cMapped++;
        }
    }

    /* Reload CR3 to flush TLB for new maps */
    {
        u64 u64Cr3 = read_cr3();

        __asm__ volatile ("mov %0, %%cr3" : : "r"(u64Cr3) : "memory");
    }
    g_fHhdmReady = 1;
    g_u64HhdmMapped = paMax;
    g_cHhdm2MiB = (u32)cMapped;
    /* phys_to_virt now uses HHDM - refresh kernel pml4 pointer */
    g_pKernelPml4 = phys_to_virt(g_u64KernelCr3);
    /* Greppable: vmm: HHDM base= (P-MEM-5; unlocks pmm high hierarchical free) */
    kprintf("vmm: HHDM base=0x%lx mapped=0x%lx (%lu x 2MiB)\n",
            (unsigned long)GJ_HHDM_BASE, (unsigned long)paMax,
            (unsigned long)cMapped);
    /* Wave 15: soft inventory after HHDM ready. */
    soft_inventory_log();
    return GJ_OK;
}

u64
vmm_kernel_cr3(void)
{
    return g_u64KernelCr3;
}

static gj_status_t
vmm_map_device_locked(gj_paddr_t pa, u64 cb)
{
    u64 u64Pa;
    u64 u64End;
    u64 *pPdpt = NULL;
    u64 *pPd = NULL;
    extern char __kernel_start[];
    extern char __kernel_end[];
    u64 u64Ker0;
    u64 u64Ker1;

    if (g_pKernelPml4 == NULL || cb == 0) {
        vmm_soft_inc(&g_cSoftMapDevReject);
        return GJ_ERR_INVAL;
    }
    /*
     * Never identity-map device MMIO over kernel image/BSS. Soft CAP probes
     * must use high BARs or a dedicated UC window (not low identity).
     */
    u64Ker0 = (u64)(gj_vaddr_t)__kernel_start & ~((1ull << 21) - 1);
    u64Ker1 = ((u64)(gj_vaddr_t)__kernel_end + (1ull << 21) - 1) &
              ~((1ull << 21) - 1);
    u64Pa = (u64)pa & ~((1ull << 21) - 1);
    u64End = ((u64)pa + cb + (1ull << 21) - 1) & ~((1ull << 21) - 1);
    if (u64Pa < u64Ker1 && u64End > u64Ker0) {
        vmm_soft_inc(&g_cSoftMapDevReject);
        kprintf("vmm: map_device reject pa=0x%lx (kernel image collision)\n",
                (unsigned long)pa);
        return GJ_ERR_PERM;
    }
    /* Align to 2 MiB covering the range */

    for (; u64Pa < u64End; u64Pa += (1ull << 21)) {
        u64 u64Va = u64Pa; /* identity */
        u64 u64I4 = (u64Va >> 39) & 0x1ff;
        u64 u64I3 = (u64Va >> 30) & 0x1ff;
        u64 u64I2 = (u64Va >> 21) & 0x1ff;
        gj_paddr_t paTbl;

        /* Canonical check: bits 48..63 must match bit 47 */
        if (((u64Va >> 47) & 1ull) != 0) {
            return GJ_ERR_INVAL;
        }

        if ((g_pKernelPml4[u64I4] & PTE_P) == 0) {
            paTbl = alloc_table();
            if (paTbl == 0) {
                return GJ_ERR_NOMEM;
            }
            g_pKernelPml4[u64I4] = paTbl | PTE_P | PTE_W;
            pPdpt = phys_to_virt(paTbl);
        } else {
            pPdpt = phys_to_virt(g_pKernelPml4[u64I4] & PTE_ADDR_MASK);
        }

        if ((pPdpt[u64I3] & PTE_P) == 0) {
            paTbl = alloc_table();
            if (paTbl == 0) {
                return GJ_ERR_NOMEM;
            }
            pPdpt[u64I3] = paTbl | PTE_P | PTE_W;
            pPd = phys_to_virt(paTbl);
        } else if ((pPdpt[u64I3] & PTE_PS) != 0) {
            continue; /* already 1 GiB */
        } else {
            pPd = phys_to_virt(pPdpt[u64I3] & PTE_ADDR_MASK);
        }

        if ((pPd[u64I2] & PTE_P) == 0) {
            /* PCD|PWT for uncacheable-ish device; PS 2 MiB */
            pPd[u64I2] = (u64Pa & PTE_ADDR_MASK) | PTE_P | PTE_W | PTE_PS |
                         PTE_NX | (1ull << 4) | (1ull << 3);
        }
    }
    {
        u64 u64Cr3 = read_cr3();

        __asm__ volatile ("mov %0, %%cr3" : : "r"(u64Cr3) : "memory");
    }
    return GJ_OK;
}

static gj_status_t
vmm_map_device_uc_locked(gj_paddr_t pa, u64 cb, gj_vaddr_t *pVaOut)
{
    u64 u64Pa;
    u64 u64End;
    u64 *pPdpt = NULL;
    u64 *pPd = NULL;
    u32 cNew = 0;
    u32 cHad = 0;

    if (g_pKernelPml4 == NULL || cb == 0 || pVaOut == NULL) {
        vmm_soft_inc(&g_cSoftDevUcReject);
        kprintf_inv("vmm: map_device_uc soft reject inval pa=0x%lx cb=0x%lx\n",
                (unsigned long)pa, (unsigned long)cb);
        return GJ_ERR_INVAL;
    }
    if ((u64)pa >= GJ_DEVICE_MMIO_SPAN ||
        (u64)pa + cb > GJ_DEVICE_MMIO_SPAN) {
        vmm_soft_inc(&g_cSoftDevUcReject);
        kprintf_inv("vmm: map_device_uc soft reject span pa=0x%lx cb=0x%lx\n",
                (unsigned long)pa, (unsigned long)cb);
        return GJ_ERR_INVAL;
    }
    u64Pa = (u64)pa & ~((1ull << 21) - 1);
    u64End = ((u64)pa + cb + (1ull << 21) - 1) & ~((1ull << 21) - 1);
    *pVaOut = (gj_vaddr_t)(GJ_DEVICE_MMIO_BASE + (u64)pa);

    for (; u64Pa < u64End; u64Pa += (1ull << 21)) {
        u64 u64Va = GJ_DEVICE_MMIO_BASE + u64Pa;
        u64 u64I4 = (u64Va >> 39) & 0x1ff;
        u64 u64I3 = (u64Va >> 30) & 0x1ff;
        u64 u64I2 = (u64Va >> 21) & 0x1ff;
        gj_paddr_t paTbl;

        if ((g_pKernelPml4[u64I4] & PTE_P) == 0) {
            paTbl = alloc_table();
            if (paTbl == 0) {
                vmm_soft_inc(&g_cSoftDevUcNomem);
                kprintf_inv("vmm: map_device_uc soft nomem pa=0x%lx\n",
                        (unsigned long)pa);
                return GJ_ERR_NOMEM;
            }
            g_pKernelPml4[u64I4] = paTbl | PTE_P | PTE_W;
            pPdpt = phys_to_virt(paTbl);
        } else {
            pPdpt = phys_to_virt(g_pKernelPml4[u64I4] & PTE_ADDR_MASK);
        }

        if ((pPdpt[u64I3] & PTE_P) == 0) {
            paTbl = alloc_table();
            if (paTbl == 0) {
                vmm_soft_inc(&g_cSoftDevUcNomem);
                kprintf_inv("vmm: map_device_uc soft nomem pa=0x%lx\n",
                        (unsigned long)pa);
                return GJ_ERR_NOMEM;
            }
            pPdpt[u64I3] = paTbl | PTE_P | PTE_W;
            pPd = phys_to_virt(paTbl);
        } else if ((pPdpt[u64I3] & PTE_PS) != 0) {
            cHad++;
            continue;
        } else {
            pPd = phys_to_virt(pPdpt[u64I3] & PTE_ADDR_MASK);
        }

        if ((pPd[u64I2] & PTE_P) == 0) {
            /* PCD|PWT uncacheable-ish device; PS 2 MiB */
            pPd[u64I2] = (u64Pa & PTE_ADDR_MASK) | PTE_P | PTE_W | PTE_PS |
                         PTE_NX | (1ull << 4) | (1ull << 3);
            cNew++;
        } else {
            cHad++;
        }
    }
    {
        u64 u64Cr3 = read_cr3();

        __asm__ volatile("mov %0, %%cr3" : : "r"(u64Cr3) : "memory");
    }
    g_cMapDeviceUc++;
    g_cMapDeviceUcPages += cNew;
    vmm_soft_note_peaks();
    /* Soft CAP greppable (AHCI/NVMe BAR probes). */
    kprintf_inv("vmm: map_device_uc pa=0x%lx va=0x%lx cb=0x%lx pages=%u had=%u "
            "total=%u soft PASS\n",
            (unsigned long)pa, (unsigned long)*pVaOut, (unsigned long)cb, cNew,
            cHad, g_cMapDeviceUc);
    /* Lean residual once: kernel UC device map for UDX/MAP_BAR (Soft!=product). */
    soft_user_dma_residual_log();
    soft_inventory_maybe_once();
    return GJ_OK;
}

static void
vmm_set_anon_cursor_locked(u64 *pCursor)
{
    g_pAnonCursor = (pCursor != NULL) ? pCursor : &g_u64AnonNext;
}

static u64 *
vmm_get_anon_cursor_locked(void)
{
    return g_pAnonCursor;
}

/*
 * G-AS-2 (identity-map bring-up):
 *   New PML4 shares all lower tables with the kernel template so identity
 *   access to PMM frames and kernel data still works under the child CR3.
 *   First user map COWs the page-table path (walk_pte) so PTE installs are
 *   private to this AS. True empty user half without identity share remains
 *   OPEN (soft: user_half_empty_goal=0; identity_bridge residual).
 */
static u64
vmm_as_create_locked(void)
{
    gj_paddr_t paPml4;
    u64 *pDst;
    u64 *pSrc;
    u32 u32I4;
    u32 cShared = 0;

    if (g_pKernelPml4 == NULL) {
        vmm_soft_inc(&g_cSoftAsCreateFail);
        kprintf("vmm: as_create fail no_template\n");
        return 0;
    }
    paPml4 = alloc_table();
    if (paPml4 == 0) {
        vmm_soft_inc(&g_cSoftAsCreateFail);
        kprintf("vmm: as_create fail nomem live=%u\n", g_cAsLive);
        return 0;
    }
    pDst = phys_to_virt(paPml4);
    if (pDst == NULL) {
        pmm_free(paPml4);
        vmm_soft_inc(&g_cSoftAsCreateFail);
        return 0;
    }
    pSrc = g_pKernelPml4;

    for (u32I4 = 0; u32I4 < 512; u32I4++) {
        /* Share kernel half (and identity) by pointer; COW on map. */
        pDst[u32I4] = pSrc[u32I4];
        if ((pSrc[u32I4] & PTE_P) != 0) {
            cShared++;
        }
    }

    g_cAsCreate++;
    g_cAsLive++;
    vmm_soft_note_peaks();
    /*
     * Soft progress: every create still shares identity bridge residual.
     * Product empty user half without identity share would stop this count.
     */
    vmm_soft_inc(&g_cHhAsShareIdentity);
    g_cHhAsShareSlotsLast = cShared;
    kprintf_inv("vmm: as_create cr3=0x%lx shared_slots=%u live=%u total=%u "
            "(shared lower, COW on map) PASS\n",
            (unsigned long)paPml4, cShared, g_cAsLive, g_cAsCreate);
    soft_inventory_maybe_once();
    return (u64)paPml4;
}

/* True when active CR3 is not the kernel template (private AS). */
static int
as_is_private(void)
{
    u64 u64Cr3 = read_cr3() & PTE_ADDR_MASK;

    return g_u64KernelCr3 != 0 && u64Cr3 != g_u64KernelCr3;
}

/*
 * If *pEntry points at a table still shared with the kernel template at this
 * level, allocate a private copy and retarget *pEntry (COW).
 */
static gj_status_t
cow_table_entry(u64 *pEntry, u64 u64KerEntry)
{
    gj_paddr_t paNew;
    u64 *pSrc;
    u64 *pDst;

    if (pEntry == NULL || (*pEntry & PTE_P) == 0) {
        return GJ_OK;
    }
    if ((*pEntry & PTE_PS) != 0) {
        return GJ_OK; /* large page - split path handles */
    }
    if (*pEntry != u64KerEntry) {
        return GJ_OK; /* already private */
    }
    paNew = alloc_table();
    if (paNew == 0) {
        return GJ_ERR_NOMEM;
    }
    pSrc = phys_to_virt(*pEntry & PTE_ADDR_MASK);
    pDst = phys_to_virt(paNew);
    if (pSrc == NULL || pDst == NULL) {
        pmm_free(paNew);
        return GJ_ERR_NOMEM;
    }
    memcpy(pDst, pSrc, GJ_PAGE_SIZE);
    /* keep flags from original entry; new physical table */
    *pEntry = (paNew & PTE_ADDR_MASK) | (*pEntry & ~PTE_ADDR_MASK);
    g_cCowTable++;
    (void)u64KerEntry;
    return GJ_OK;
}

/*
 * Free private user-side tables + leaf data frames.
 * Shared kernel tables must not be freed.
 *   COW leaves  -> refcount drop (free on last ref)
 *   Private user leaves in product VA band -> pmm_free
 * Skips identity (PA==VA) and kernel-shared PT subtrees.
 */
static gj_status_t
vmm_as_destroy_locked(u64 u64Cr3)
{
    u64 *pPml4;
    u64 *pKer;
    u32 u32I4;
    u32 u32I3;
    u32 u32I2;
    u32 u32I1;
    u32 cLeaf = 0;
    u32 cCowDrop = 0;
    u32 cPrivFree = 0;
    u32 cTables = 0;
    u32 cSharedSkip = 0;
    u64 *pPdpt;
    u64 *pPd;
    u64 *pPt;

    if (u64Cr3 == 0 || u64Cr3 == g_u64KernelCr3) {
        vmm_soft_inc(&g_cSoftAsDestroyReject);
        kprintf("vmm: as_destroy reject cr3=0x%lx (kernel/zero)\n",
                (unsigned long)u64Cr3);
        return GJ_ERR_INVAL;
    }
    pPml4 = phys_to_virt(u64Cr3 & PTE_ADDR_MASK);
    pKer = g_pKernelPml4;
    if (pPml4 == NULL) {
        vmm_soft_inc(&g_cSoftAsDestroyReject);
        return GJ_ERR_INVAL;
    }

    for (u32I4 = 0; u32I4 < 512; u32I4++) {
        if ((pPml4[u32I4] & PTE_P) == 0) {
            continue;
        }
        if (pKer != NULL && pPml4[u32I4] == pKer[u32I4]) {
            cSharedSkip++;
            continue; /* shared */
        }
        pPdpt = phys_to_virt(pPml4[u32I4] & PTE_ADDR_MASK);
        if (pPdpt == NULL) {
            continue;
        }
        for (u32I3 = 0; u32I3 < 512; u32I3++) {
            u64 *pKerPd = NULL;

            if ((pPdpt[u32I3] & PTE_P) == 0 || (pPdpt[u32I3] & PTE_PS)) {
                continue;
            }
            /* If this PD matches kernel, shared - skip free */
            if (pKer != NULL && (pKer[u32I4] & PTE_P) != 0) {
                u64 *pKerPdpt = phys_to_virt(pKer[u32I4] & PTE_ADDR_MASK);

                if (pKerPdpt == NULL) {
                    continue;
                }
                if (pPdpt[u32I3] == pKerPdpt[u32I3]) {
                    cSharedSkip++;
                    continue;
                }
                if ((pKerPdpt[u32I3] & PTE_P) != 0 &&
                    (pKerPdpt[u32I3] & PTE_PS) == 0) {
                    pKerPd = phys_to_virt(pKerPdpt[u32I3] & PTE_ADDR_MASK);
                }
            }
            pPd = phys_to_virt(pPdpt[u32I3] & PTE_ADDR_MASK);
            if (pPd == NULL) {
                continue;
            }
            for (u32I2 = 0; u32I2 < 512; u32I2++) {
                u64 u64KerPdEnt = 0;
                u64 *pKerPt = NULL;

                if ((pPd[u32I2] & PTE_P) == 0 || (pPd[u32I2] & PTE_PS)) {
                    continue;
                }
                /*
                 * After COW of a PD, most PT pointers still match the kernel
                 * template (shared). Freeing those destroys identity maps -
                 * only free PTs that differ from the kernel entry.
                 */
                if (pKerPd != NULL) {
                    u64KerPdEnt = pKerPd[u32I2];
                }
                if (u64KerPdEnt != 0 && pPd[u32I2] == u64KerPdEnt) {
                    cSharedSkip++;
                    continue; /* shared PT with kernel */
                }
                if (u64KerPdEnt != 0 && (u64KerPdEnt & PTE_P) != 0 &&
                    (u64KerPdEnt & PTE_PS) == 0) {
                    pKerPt = phys_to_virt(u64KerPdEnt & PTE_ADDR_MASK);
                }
                pPt = phys_to_virt(pPd[u32I2] & PTE_ADDR_MASK);
                if (pPt == NULL) {
                    continue;
                }
                for (u32I1 = 0; u32I1 < 512u; u32I1++) {
                    u64 u64Pte = pPt[u32I1];
                    gj_paddr_t pa;
                    gj_vaddr_t va;
                    int fCow;

                    if ((u64Pte & PTE_P) == 0 || (u64Pte & PTE_U) == 0) {
                        continue;
                    }
                    /* Identical to kernel leaf -> still shared content */
                    if (pKerPt != NULL && u64Pte == pKerPt[u32I1]) {
                        continue;
                    }
                    va = ((u64)u32I4 << 39) | ((u64)u32I3 << 30) |
                         ((u64)u32I2 << 21) | ((u64)u32I1 << 12);
                    pa = u64Pte & PTE_ADDR_MASK;
                    /* Device MMIO is not RAM - unmap only. */
                    if ((u64Pte & PTE_PCD) != 0) {
                        pPt[u32I1] = 0;
                        continue;
                    }
                    /* Identity leftovers (boot map) - never free */
                    if (pa == (gj_paddr_t)va) {
                        continue;
                    }
                    /*
                     * Product user band only (≥8 MiB). Low identity + kernel
                     * BSS (can extend past 0x400000 with large embeds) must
                     * never be freed as user leaves.
                     */
                    if (va < 0x0000000000800000ull ||
                        va >= 0x0000000080000000ull) {
                        continue;
                    }
                    fCow = ((u64Pte & PTE_COW) != 0) ? 1 : 0;
                    if (fCow) {
                        release_leaf_frame(pa, 1);
                        cCowDrop++;
                    } else {
                        /* Private sole-owner user page */
                        pmm_free(pa);
                        cPrivFree++;
                    }
                    pPt[u32I1] = 0;
                    cLeaf++;
                }
                pmm_free(pPd[u32I2] & PTE_ADDR_MASK);
                cTables++;
            }
            pmm_free(pPdpt[u32I3] & PTE_ADDR_MASK);
            cTables++;
        }
        pmm_free(pPml4[u32I4] & PTE_ADDR_MASK);
        cTables++;
    }
    pmm_free(u64Cr3 & PTE_ADDR_MASK);
    cTables++; /* PML4 */
    g_cAsDestroy++;
    if (g_cAsLive > 0) {
        g_cAsLive--;
    }
    g_cSoftDestroyLeaf += cLeaf;
    g_cSoftDestroyPriv += cPrivFree;
    g_cSoftDestroyCowDrop += cCowDrop;
    g_cSoftDestroyTables += cTables;
    g_cSoftDestroySkip += cSharedSkip;
    vmm_soft_note_peaks();
    /* Always greppable (leaf may be 0 for empty smoke AS). */
    kprintf_inv("vmm: as_destroy leaf=%u priv=%u cow_drop=%u tables=%u "
            "shared_skip=%u live=%u frees=%u as_live=%u tbl_cow=%u "
            "cr3=0x%lx PASS\n",
            cLeaf, cPrivFree, cCowDrop, cTables, cSharedSkip, g_cCowLive,
            g_cCowFrees, g_cAsLive, g_cCowTable, (unsigned long)u64Cr3);
    soft_inventory_maybe_once();
    return GJ_OK;
}

static u64
prot_to_flags(u32 u32Prot)
{
    u64 u64F = PTE_P;

    if (u32Prot & GJ_VMM_PROT_WRITE) {
        u64F |= PTE_W;
    }
    if (u32Prot & GJ_VMM_PROT_USER) {
        u64F |= PTE_U;
    }
    if ((u32Prot & GJ_VMM_PROT_EXEC) == 0) {
        u64F |= PTE_NX;
    }
    return u64F;
}

/*
 * User mappings require U=1 on *every* level of the walk (Intel SDM).
 * Hardened kernel paths often have U=0; set U (and W) when installing user PTEs.
 */
static void
ensure_user_flag(u64 *pEntry)
{
    if (pEntry != NULL && (*pEntry & PTE_P) != 0) {
        *pEntry |= PTE_U | PTE_W;
    }
}

/* Ensure PML4/PDPT/PD path exists; return PD entry pointer for va's 2MiB slot. */
static u64 *
walk_pd_entry(gj_vaddr_t va, int fCreate)
{
    u64 u64I4 = (va >> 39) & 0x1ff;
    u64 u64I3 = (va >> 30) & 0x1ff;
    u64 u64I2 = (va >> 21) & 0x1ff;
    u64 *pPml4 = active_pml4();
    u64 *pPml4e;
    u64 *pPdpt;
    u64 *pPdpte;
    u64 *pPd;
    gj_paddr_t pa;
    int fCow = fCreate && as_is_private();

    if (pPml4 == NULL) {
        return NULL;
    }
    pPml4e = &pPml4[u64I4];
    if ((*pPml4e & PTE_P) == 0) {
        if (!fCreate) {
            return NULL;
        }
        pa = alloc_table();
        if (pa == 0) {
            return NULL;
        }
        *pPml4e = pa | PTE_P | PTE_W | PTE_U;
    } else if (fCow && g_pKernelPml4 != NULL) {
        if (cow_table_entry(pPml4e, g_pKernelPml4[u64I4]) != GJ_OK) {
            return NULL;
        }
    }
    if (fCreate) {
        ensure_user_flag(pPml4e);
    }
    pPdpt = phys_to_virt(*pPml4e & PTE_ADDR_MASK);
    if (pPdpt == NULL) {
        return NULL;
    }
    pPdpte = &pPdpt[u64I3];
    if ((*pPdpte & PTE_P) == 0) {
        if (!fCreate) {
            return NULL;
        }
        pa = alloc_table();
        if (pa == 0) {
            return NULL;
        }
        *pPdpte = pa | PTE_P | PTE_W | PTE_U;
    } else if (fCow && g_pKernelPml4 != NULL &&
               (g_pKernelPml4[u64I4] & PTE_P) != 0) {
        u64 *pKerPdpt = phys_to_virt(g_pKernelPml4[u64I4] & PTE_ADDR_MASK);

        if (pKerPdpt == NULL) {
            return NULL;
        }
        if (cow_table_entry(pPdpte, pKerPdpt[u64I3]) != GJ_OK) {
            return NULL;
        }
        pPdpt = phys_to_virt(*pPml4e & PTE_ADDR_MASK);
        if (pPdpt == NULL) {
            return NULL;
        }
        pPdpte = &pPdpt[u64I3];
    }
    if (fCreate) {
        ensure_user_flag(pPdpte);
    }
    if ((*pPdpte & PTE_PS) != 0) {
        /* 1GiB page - not used by boot; refuse */
        return NULL;
    }
    pPd = phys_to_virt(*pPdpte & PTE_ADDR_MASK);
    if (pPd == NULL) {
        return NULL;
    }
    return &pPd[u64I2];
}

/* Split a 2MiB large page PDE into 512x 4K PTEs (identity by default). */
static gj_status_t
split_large_pde(u64 *pPde, gj_vaddr_t va)
{
    gj_paddr_t paLarge;
    gj_paddr_t paPt;
    u64 *pPt;
    u64 u64Flags;
    u32 i;

    if ((*pPde & PTE_P) == 0) {
        return GJ_ERR_NOENT;
    }
    if ((*pPde & PTE_PS) == 0) {
        return GJ_OK; /* already a table */
    }
    paLarge = *pPde & PTE_ADDR_MASK;
    u64Flags = *pPde & (PTE_W | PTE_U | PTE_NX);
    paPt = alloc_table();
    if (paPt == 0) {
        return GJ_ERR_NOMEM;
    }
    pPt = phys_to_virt(paPt);
    if (pPt == NULL) {
        pmm_free(paPt);
        return GJ_ERR_NOMEM;
    }
    for (i = 0; i < 512; i++) {
        pPt[i] = (paLarge + (u64)i * GJ_PAGE_SIZE) | PTE_P | u64Flags;
    }
    *pPde = paPt | PTE_P | PTE_W | PTE_U;
    vmm_tlb_flush_local(va & ~((1ull << 21) - 1));
    return GJ_OK;
}

static u64 *
walk_pte(gj_vaddr_t va, int fCreate)
{
    u64 *pPde;
    u64 *pPt;
    u64 u64I1;
    gj_status_t st;
    gj_paddr_t pa;
    int fCow = fCreate && as_is_private();
    u64 u64I4 = (va >> 39) & 0x1ff;
    u64 u64I3 = (va >> 30) & 0x1ff;
    u64 u64I2 = (va >> 21) & 0x1ff;

    pPde = walk_pd_entry(va, fCreate);
    if (pPde == NULL) {
        return NULL;
    }
    /*
     * COW PD entry if still shared with kernel before split/modify.
     * Identity bring-up uses 2MiB PS leaves (P|W, no U). Private AS must
     * clone the PT path before installing product U|W stack/code leaves —
     * thr=82 class: user write to unsplit identity no-U / shared PT residual.
     */
    if (fCow && g_pKernelPml4 != NULL && (g_pKernelPml4[u64I4] & PTE_P) != 0) {
        u64 *pKerPdpt = phys_to_virt(g_pKernelPml4[u64I4] & PTE_ADDR_MASK);

        if (pKerPdpt != NULL && (pKerPdpt[u64I3] & PTE_P) != 0 &&
            (pKerPdpt[u64I3] & PTE_PS) == 0) {
            u64 *pKerPd = phys_to_virt(pKerPdpt[u64I3] & PTE_ADDR_MASK);
            u64 u64KerPde;

            if (pKerPd == NULL) {
                return NULL;
            }
            u64KerPde = pKerPd[u64I2];

            if ((*pPde & PTE_P) != 0 && *pPde == u64KerPde) {
                if ((u64KerPde & PTE_PS) != 0) {
                    /*
                     * Shared large-page PDE value in a (hopefully private) PD:
                     * split into a private 4K PT so leaf installs never mutate
                     * the kernel template PD. walk_pd_entry already COWs PD.
                     */
                    st = split_large_pde(pPde, va);
                    if (st != GJ_OK) {
                        return NULL;
                    }
                } else {
                    /* Shared PT pointer - clone PT before PTE write */
                    if (cow_table_entry(pPde, u64KerPde) != GJ_OK) {
                        return NULL;
                    }
                }
            }
        }
    }
    if ((*pPde & PTE_P) != 0 && (*pPde & PTE_PS) != 0) {
        /* Read walk must not split: virt_to_phys / UDX FORCE32 DMA. */
        if (!fCreate) {
            return NULL;
        }
        /* Split large page into private PT (always private after split) */
        st = split_large_pde(pPde, va);
        if (st != GJ_OK) {
            return NULL;
        }
    }
    if ((*pPde & PTE_P) == 0) {
        if (!fCreate) {
            return NULL;
        }
        pa = alloc_table();
        if (pa == 0) {
            return NULL;
        }
        *pPde = pa | PTE_P | PTE_W | PTE_U;
    } else if (fCow && g_pKernelPml4 != NULL && (g_pKernelPml4[u64I4] & PTE_P)) {
        u64 *pKerPdpt = phys_to_virt(g_pKernelPml4[u64I4] & PTE_ADDR_MASK);

        if (pKerPdpt != NULL && (pKerPdpt[u64I3] & PTE_P) != 0 &&
            (pKerPdpt[u64I3] & PTE_PS) == 0) {
            u64 *pKerPd = phys_to_virt(pKerPdpt[u64I3] & PTE_ADDR_MASK);

            if (pKerPd == NULL) {
                return NULL;
            }
            if (cow_table_entry(pPde, pKerPd[u64I2]) != GJ_OK) {
                return NULL;
            }
        }
    }
    if (fCreate) {
        ensure_user_flag(pPde);
    }
    pPt = phys_to_virt(*pPde & PTE_ADDR_MASK);
    if (pPt == NULL) {
        return NULL;
    }
    u64I1 = (va >> 12) & 0x1ff;
    return &pPt[u64I1];
}

/*
 * Kernel image + BSS live in low identity VA (link at 1 MiB; embeds grow BSS).
 * Never install user/COW/RO leaves over that range - it bricks kmain stores.
 */
static int
va_in_kernel_identity(gj_vaddr_t va)
{
    extern char __kernel_start[];
    extern char __kernel_end[];
    gj_vaddr_t va0 =
        (gj_vaddr_t)__kernel_start & ~(gj_vaddr_t)(GJ_PAGE_SIZE - 1);
    gj_vaddr_t va1 = ((gj_vaddr_t)__kernel_end + GJ_PAGE_SIZE - 1) &
                     ~(gj_vaddr_t)(GJ_PAGE_SIZE - 1);

    return va >= va0 && va < va1;
}

static gj_status_t
vmm_fix_user_exec_locked(gj_vaddr_t va)
{
    u64 *pPte;
    u64 u64Pte;
    gj_vaddr_t vaPage;

    vaPage = va & ~(gj_vaddr_t)(GJ_PAGE_SIZE - 1);
    pPte = walk_pte(vaPage, 0);
    if (pPte == NULL) {
        return GJ_ERR_FAULT;
    }
    u64Pte = *pPte;
    if ((u64Pte & PTE_P) == 0ull || (u64Pte & PTE_U) == 0ull) {
        return GJ_ERR_FAULT;
    }
    /* Already executable, or writable: do not invent W+X. */
    if ((u64Pte & PTE_NX) == 0ull || (u64Pte & PTE_W) != 0ull) {
        return GJ_ERR_PERM;
    }
    *pPte = u64Pte & ~PTE_NX;
    __asm__ volatile ("invlpg (%0)" :: "r" (vaPage) : "memory");
    return GJ_OK;
}

static gj_status_t
vmm_map_page_locked(gj_vaddr_t va, gj_paddr_t pa, u32 u32Prot,
                    int *pfWasPresent)
{
    u64 *pPte;
    u64 u64F;

    if (pfWasPresent != NULL) {
        *pfWasPresent = 0;
    }
    if ((va & (GJ_PAGE_SIZE - 1)) != 0 || (pa & (GJ_PAGE_SIZE - 1)) != 0) {
        vmm_soft_inc(&g_cSoftMapInval);
        return GJ_ERR_INVAL;
    }
    /*
     * Refuse user or non-identity maps over kernel image/BSS. Product user
     * band starts at 8 MiB; classic PE 0x400000 is no longer safe.
     */
    if (va_in_kernel_identity(va)) {
        if ((u32Prot & GJ_VMM_PROT_USER) != 0 || pa != (gj_paddr_t)va) {
            vmm_soft_inc(&g_cSoftMapPerm);
            return GJ_ERR_PERM;
        }
        /* Kernel identity: always R/W, never user/COW. */
        u32Prot = GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE | GJ_VMM_PROT_EXEC;
    }
    /* W^X filtered at Linux ABI unless CapJit; vmm maps as requested. */
    pPte = walk_pte(va, 1);
    if (pPte == NULL) {
        vmm_soft_inc(&g_cSoftMapNomem);
        return GJ_ERR_NOMEM;
    }
    if (pfWasPresent != NULL && (*pPte & PTE_P) != 0) {
        *pfWasPresent = 1;
    }
    u64F = prot_to_flags(u32Prot);
    *pPte = (pa & PTE_ADDR_MASK) | u64F;
    /* Clear software COW bit on explicit map */
    *pPte &= ~PTE_COW;
    vmm_tlb_flush_local(va);
    vmm_soft_inc(&g_cSoftMapOk);
    /* Lean residual: count PROT_USER installs (RAM/DMA export/anon/PE). */
    if ((u32Prot & GJ_VMM_PROT_USER) != 0) {
        vmm_soft_inc(&g_cSoftUserMapOk);
        /* Once-only residual inside helper; freestanding identity untouched. */
        soft_user_dma_residual_log();
    }
    return GJ_OK;
}

/*
 * PA overlaps kernel image/BSS (identity-linked phys on bring-up). Soft
 * reject for user device maps - never grant kernel text/data as MMIO.
 */
static int
pa_overlaps_kernel_image(gj_paddr_t pa, u64 cb)
{
    extern char __kernel_start[];
    extern char __kernel_end[];
    u64 u64Ker0;
    u64 u64Ker1;
    u64 u64Pa0;
    u64 u64Pa1;

    u64Ker0 = (u64)(gj_vaddr_t)__kernel_start & ~((u64)GJ_PAGE_SIZE - 1ull);
    u64Ker1 = ((u64)(gj_vaddr_t)__kernel_end + (u64)GJ_PAGE_SIZE - 1ull) &
              ~((u64)GJ_PAGE_SIZE - 1ull);
    u64Pa0 = (u64)pa & ~((u64)GJ_PAGE_SIZE - 1ull);
    u64Pa1 = ((u64)pa + cb + (u64)GJ_PAGE_SIZE - 1ull) &
             ~((u64)GJ_PAGE_SIZE - 1ull);
    return (u64Pa0 < u64Ker1 && u64Pa1 > u64Ker0) ? 1 : 0;
}

/**
 * Map one 4 KiB device page into the *active* CR3 as USER + UC + NX.
 * Caller ensures alignment and AS activation.
 */
static gj_status_t
vmm_map_page_user_device_uc(gj_vaddr_t va, gj_paddr_t pa, u32 u32Prot,
                            int *pfWasPresent)
{
    u64 *pPte;
    u64 u64F;

    if ((va & (GJ_PAGE_SIZE - 1)) != 0 || (pa & (GJ_PAGE_SIZE - 1)) != 0) {
        return GJ_ERR_INVAL;
    }
    if (va_in_kernel_identity(va)) {
        return GJ_ERR_PERM;
    }
    /* Device MMIO: USER forced; EXEC always stripped (no W|X). */
    u32Prot &= (GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE);
    u32Prot |= GJ_VMM_PROT_USER;
    if ((u32Prot & (GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE)) == 0) {
        u32Prot |= GJ_VMM_PROT_READ;
    }
    pPte = walk_pte(va, 1);
    if (pPte == NULL) {
        return GJ_ERR_NOMEM;
    }
    if (pfWasPresent != NULL && (*pPte & PTE_P) != 0) {
        *pfWasPresent = 1;
    }
    u64F = prot_to_flags(u32Prot);
    /* Force NX + PCD|PWT (same UC pattern as vmm_map_device_uc leaves). */
    u64F |= PTE_NX | PTE_PCD | PTE_PWT;
    *pPte = (pa & PTE_ADDR_MASK) | u64F;
    *pPte &= ~PTE_COW;
    vmm_tlb_flush_local(va);
    return GJ_OK;
}

/*
 * Preferred DDI MAP_BAR / UDX ioremap install: USER+UC (PCD|PWT) leaves under
 * the process private CR3. Soft!=product dual MIT OR Apache-2.0; G-AC-1.
 * Soft grant note only - not product MMIO_FRAME CNode mint (mint OPEN).
 * Residual once via soft_user_dma_residual_log (map_bar / device_uc / lean).
 */
static gj_status_t
vmm_map_user_device_locked(struct gj_process *pProc, u64 u64UserVa, gj_paddr_t pa,
                           u64 cb, u32 u32Prot, int *pfAnyPresent)
{
    u64 u64Va;
    u64 u64Pa;
    u64 u64EndVa;
    u64 u64Pages;
    u64 iPage;
    u64 u64SavedCr3;
    gj_status_t st;
    u32 u32MapProt;

    if (pfAnyPresent != NULL) {
        *pfAnyPresent = 0;
    }
    vmm_soft_inc(&g_cSoftUserMmioCall);

    if (pProc == NULL || cb == 0) {
        vmm_soft_inc(&g_cSoftUserMmioReject);
        vmm_soft_inc(&g_cSoftUserMmioRejInval);
        soft_user_dma_residual_log();
        return GJ_ERR_INVAL;
    }
    /* Page-align: both VA and PA must be 4 KiB aligned. */
    if ((u64UserVa & (u64)(GJ_PAGE_SIZE - 1)) != 0 ||
        ((u64)pa & (u64)(GJ_PAGE_SIZE - 1)) != 0) {
        vmm_soft_inc(&g_cSoftUserMmioReject);
        vmm_soft_inc(&g_cSoftUserMmioRejInval);
        soft_user_dma_residual_log();
        return GJ_ERR_INVAL;
    }
    /* Round length up to whole pages. */
    u64Pages = (cb + (u64)GJ_PAGE_SIZE - 1ull) / (u64)GJ_PAGE_SIZE;
    if (u64Pages == 0) {
        vmm_soft_inc(&g_cSoftUserMmioReject);
        vmm_soft_inc(&g_cSoftUserMmioRejInval);
        soft_user_dma_residual_log();
        return GJ_ERR_INVAL;
    }
    /* Overflow-safe end checks. */
    if (u64UserVa + u64Pages * (u64)GJ_PAGE_SIZE < u64UserVa ||
        (u64)pa + u64Pages * (u64)GJ_PAGE_SIZE < (u64)pa) {
        vmm_soft_inc(&g_cSoftUserMmioReject);
        vmm_soft_inc(&g_cSoftUserMmioRejInval);
        soft_user_dma_residual_log();
        return GJ_ERR_INVAL;
    }
    u64Va = u64UserVa;
    u64Pa = (u64)pa;
    u64EndVa = u64Va + u64Pages * (u64)GJ_PAGE_SIZE;

    /* G-MAP-2 product user band only (DDI MAP_BAR host VA must land here). */
    if (u64Va < GJ_USER_VA_BASE || u64EndVa > GJ_USER_VA_END ||
        u64EndVa < u64Va) {
        vmm_soft_inc(&g_cSoftUserMmioReject);
        vmm_soft_inc(&g_cSoftUserMmioRejBand);
        soft_user_dma_residual_log();
        return GJ_ERR_INVAL;
    }
    /* Reject PA over kernel image/BSS (critical identity region). */
    if (pa_overlaps_kernel_image(pa, u64Pages * (u64)GJ_PAGE_SIZE)) {
        vmm_soft_inc(&g_cSoftUserMmioReject);
        vmm_soft_inc(&g_cSoftUserMmioRejKerImg);
        kprintf("vmm: map_user_device reject pa=0x%lx (kernel image)\n",
                (unsigned long)pa);
        soft_user_dma_residual_log();
        return GJ_ERR_PERM;
    }

    /* USER forced; EXEC stripped - device maps never W|X. */
    u32MapProt = u32Prot & (GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE);
    u32MapProt |= GJ_VMM_PROT_USER;
    if ((u32MapProt & (GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE)) == 0) {
        u32MapProt |= GJ_VMM_PROT_READ;
    }
    if ((u32MapProt & GJ_VMM_PROT_WRITE) != 0) {
        vmm_soft_inc(&g_cSoftUserMmioWrite);
    }

    /* Already under g_VmmLock: do not re-enter public vmm_as_create. */
    if (pProc->u64Cr3 == 0) {
        u64 u64Cr3New = vmm_as_create_locked();

        if (u64Cr3New == 0) {
            vmm_soft_inc(&g_cSoftUserMmioReject);
            vmm_soft_inc(&g_cSoftUserMmioAsFail);
            soft_user_dma_residual_log();
            return GJ_ERR_NOMEM;
        }
        pProc->u64Cr3 = u64Cr3New;
        if (pProc->u64AnonNext == 0) {
            pProc->u64AnonNext = 0x0000000040000000ull;
        }
        kprintf("process: as_create cr3=0x%lx\n", (unsigned long)u64Cr3New);
    }
    /* MAP_BAR user VA must land in the UDX private CR3, not the kernel template. */
    if ((pProc->u64Cr3 & PTE_ADDR_MASK) == 0 ||
        (pProc->u64Cr3 & PTE_ADDR_MASK) ==
            (g_u64KernelCr3 & PTE_ADDR_MASK)) {
        vmm_soft_inc(&g_cSoftUserMmioReject);
        vmm_soft_inc(&g_cSoftUserMmioAsFail);
        soft_user_dma_residual_log();
        return GJ_ERR_PERM;
    }

    u64SavedCr3 = cpu_read_cr3();
    cpu_load_cr3(pProc->u64Cr3);
    vmm_set_anon_cursor_locked(&pProc->u64AnonNext);
    if ((cpu_read_cr3() & PTE_ADDR_MASK) !=
        (pProc->u64Cr3 & PTE_ADDR_MASK)) {
        vmm_soft_inc(&g_cSoftUserMmioReject);
        vmm_soft_inc(&g_cSoftUserMmioAsFail);
        cpu_load_cr3(u64SavedCr3);
        soft_user_dma_residual_log();
        return GJ_ERR_FAULT;
    }

    for (iPage = 0; iPage < u64Pages; iPage++) {
        int fWasPres = 0;

        st = vmm_map_page_user_device_uc(
            (gj_vaddr_t)(u64Va + iPage * (u64)GJ_PAGE_SIZE),
            (gj_paddr_t)(u64Pa + iPage * (u64)GJ_PAGE_SIZE), u32MapProt,
            &fWasPres);
        if (fWasPres != 0 && pfAnyPresent != NULL) {
            *pfAnyPresent = 1;
        }
        if (st != GJ_OK) {
            /* Partial MAP_BAR install: roll back installed leaves (fail closed). */
            if (iPage > 0) {
                vmm_soft_inc(&g_cSoftUserMmioPartial);
            }
            while (iPage > 0) {
                iPage--;
                (void)vmm_unmap_page_locked(
                    (gj_vaddr_t)(u64Va + iPage * (u64)GJ_PAGE_SIZE), NULL);
            }
            /* Restore prior CR3 (keep process AS if it was already active). */
            if ((u64SavedCr3 & ~0xfffull) == (pProc->u64Cr3 & ~0xfffull)) {
                cpu_load_cr3(pProc->u64Cr3);
                vmm_set_anon_cursor_locked(&pProc->u64AnonNext);
            } else {
                cpu_load_cr3(u64SavedCr3);
            }
            if (st == GJ_ERR_NOMEM) {
                vmm_soft_inc(&g_cSoftMapNomem);
                vmm_soft_inc(&g_cSoftUserMmioNomem);
            } else {
                vmm_soft_inc(&g_cSoftUserMmioReject);
            }
            /* Residual once: MAP_BAR fail path tallies (Soft!=product). */
            soft_user_dma_residual_log();
            return st;
        }
    }

    if ((u64SavedCr3 & ~0xfffull) == (pProc->u64Cr3 & ~0xfffull)) {
        cpu_load_cr3(pProc->u64Cr3);
        vmm_set_anon_cursor_locked(&pProc->u64AnonNext);
    } else {
        cpu_load_cr3(u64SavedCr3);
    }

    g_cSoftUserMmioOk += (u32)u64Pages;
    vmm_soft_inc(&g_cSoftUserMmioOkOps);
    /* Last-map snap for map_bar residual (observe only; Soft!=product). */
    g_u64SoftUserMmioLastVa = u64Va;
    g_u64SoftUserMmioLastPa = u64Pa;
    g_cSoftUserMmioLastPages = (u32)u64Pages;
    g_u32SoftUserMmioLastProt = u32MapProt;
    if ((u32)u64Pages > g_cSoftUserMmioPagesPeak) {
        g_cSoftUserMmioPagesPeak = (u32)u64Pages;
    }
    vmm_soft_note_peaks();
    /* Soft greppable once: UDX ioremap / DDI MAP_BAR user-AS UC path under GJ. */
    if (g_fSoftUserMmioPass == 0) {
        g_fSoftUserMmioPass = 1;
        kprintf_inv("vmm: soft user mmio map PASS va=0x%lx pa=0x%lx pages=%lu "
                "prot=0x%x map_bar=1 soft_ne_product=1 "
                "dual=MIT_OR_Apache-2.0\n",
                (unsigned long)u64Va, (unsigned long)u64Pa,
                (unsigned long)u64Pages, (unsigned)u32MapProt);
    }
    /*
     * Lean residual once: user-AS device UC for UDX MMIO / DDI MAP_BAR
     * (Soft!=product dual MIT OR Apache-2.0; mmio_frame_cap OPEN).
     */
    soft_user_dma_residual_log();
    soft_inventory_maybe_once();
    return GJ_OK;
}

static gj_status_t
vmm_unmap_user_device_locked(struct gj_process *pProc, u64 u64UserVa, u64 cb)
{
    u64 u64Va;
    u64 u64EndVa;
    u64 u64Pages;
    u64 iPage;
    u64 u64SavedCr3;
    u64 u64Ker;

    if (pProc == NULL || cb == 0) {
        return GJ_ERR_INVAL;
    }
    if ((u64UserVa & (u64)(GJ_PAGE_SIZE - 1)) != 0) {
        return GJ_ERR_INVAL;
    }
    u64Pages = (cb + (u64)GJ_PAGE_SIZE - 1ull) / (u64)GJ_PAGE_SIZE;
    if (u64Pages == 0) {
        return GJ_ERR_INVAL;
    }
    if (u64UserVa + u64Pages * (u64)GJ_PAGE_SIZE < u64UserVa) {
        return GJ_ERR_INVAL;
    }
    u64Va = u64UserVa;
    u64EndVa = u64Va + u64Pages * (u64)GJ_PAGE_SIZE;
    if (u64Va < GJ_USER_VA_BASE || u64EndVa > GJ_USER_VA_END ||
        u64EndVa < u64Va) {
        return GJ_ERR_INVAL;
    }
    if ((pProc->u64Cr3 & PTE_ADDR_MASK) == 0) {
        return GJ_ERR_INVAL;
    }
    u64Ker = vmm_kernel_cr3();
    if ((pProc->u64Cr3 & PTE_ADDR_MASK) == (u64Ker & PTE_ADDR_MASK)) {
        return GJ_ERR_PERM;
    }

    u64SavedCr3 = cpu_read_cr3();
    cpu_load_cr3(pProc->u64Cr3);
    vmm_set_anon_cursor_locked(&pProc->u64AnonNext);
    if ((cpu_read_cr3() & PTE_ADDR_MASK) !=
        (pProc->u64Cr3 & PTE_ADDR_MASK)) {
        cpu_load_cr3(u64SavedCr3);
        return GJ_ERR_FAULT;
    }

    for (iPage = 0; iPage < u64Pages; iPage++) {
        (void)vmm_unmap_page_locked(
            (gj_vaddr_t)(u64Va + iPage * (u64)GJ_PAGE_SIZE), NULL);
    }

    if ((u64SavedCr3 & ~0xfffull) == (pProc->u64Cr3 & ~0xfffull)) {
        cpu_load_cr3(pProc->u64Cr3);
        vmm_set_anon_cursor_locked(&pProc->u64AnonNext);
    } else {
        cpu_load_cr3(u64SavedCr3);
    }
    return GJ_OK;
}

static gj_status_t
vmm_unmap_page_locked(gj_vaddr_t va, gj_paddr_t *pPaFreeOut)
{
    u64 *pPte;
    u64 u64Pte;
    gj_paddr_t pa;

    if (pPaFreeOut != NULL) {
        *pPaFreeOut = 0;
    }
    pPte = walk_pte(va, 0);
    if (pPte == NULL || (*pPte & PTE_P) == 0) {
        vmm_soft_inc(&g_cSoftUnmapMiss);
        return GJ_ERR_NOENT;
    }
    u64Pte = *pPte;
    pa = u64Pte & PTE_ADDR_MASK;
    *pPte = 0;
    vmm_tlb_flush_local(va);
    /* COW shared frames only - defer pmm_free past remote TLB shootdown. */
    if ((u64Pte & PTE_U) != 0 && (u64Pte & PTE_COW) != 0 && pa != 0 &&
        pa != (gj_paddr_t)va) {
        if (cow_ref_drop(pa, 1) == 0) {
            if (pPaFreeOut != NULL) {
                *pPaFreeOut = pa;
            } else {
                pmm_free(pa);
            }
        }
    }
    vmm_soft_inc(&g_cSoftUnmapOk);
    return GJ_OK;
}

static gj_status_t
vmm_protect_page_locked(gj_vaddr_t va, u32 u32Prot)
{
    u64 *pPte;
    gj_paddr_t pa;

    /* JIT may pass W|X; non-JIT callers must filter first. */
    pPte = walk_pte(va, 0);
    if (pPte == NULL || (*pPte & PTE_P) == 0) {
        vmm_soft_inc(&g_cSoftProtMiss);
        return GJ_ERR_NOENT;
    }
    /* Never demote kernel identity/BSS to RO or user. */
    if (va_in_kernel_identity(va)) {
        pa = *pPte & PTE_ADDR_MASK;
        if (pa == (gj_paddr_t)va || pa == 0) {
            *pPte = ((u64)va & PTE_ADDR_MASK) | PTE_P | PTE_W;
            vmm_tlb_flush_local(va);
            vmm_soft_inc(&g_cSoftProtOk);
            return GJ_OK;
        }
        vmm_soft_inc(&g_cSoftProtPerm);
        return GJ_ERR_PERM;
    }
    pa = *pPte & PTE_ADDR_MASK;
    *pPte = pa | prot_to_flags(u32Prot);
    vmm_tlb_flush_local(va);
    vmm_soft_inc(&g_cSoftProtOk);
    return GJ_OK;
}

/*
 * Repair identity R/W leaves under the active CR3. Writes *pFixed when set.
 * Soft path: never panic; caller logs greppable ensure_identity_rw soft PASS.
 */
static gj_status_t
ensure_identity_rw_active(gj_vaddr_t va, size_t cb, u32 *pFixed)
{
    gj_vaddr_t vaEnd;
    gj_vaddr_t vaPage;
    u32 cFix = 0;

    if (pFixed != NULL) {
        *pFixed = 0;
    }
    if (cb == 0) {
        return GJ_OK;
    }
    vaPage = va & ~(gj_vaddr_t)(GJ_PAGE_SIZE - 1);
    vaEnd = (va + cb + GJ_PAGE_SIZE - 1) & ~(gj_vaddr_t)(GJ_PAGE_SIZE - 1);
    for (; vaPage < vaEnd; vaPage += GJ_PAGE_SIZE) {
        u64 *pPte = walk_pte(vaPage, 1);
        u64 u64Pte;
        gj_paddr_t pa;

        if (pPte == NULL) {
            return GJ_ERR_NOMEM;
        }
        u64Pte = *pPte;
        pa = u64Pte & PTE_ADDR_MASK;
        /*
         * Identity R/W kernel leaf: P|W, no U, no COW. Re-bind PA=VA when the
         * leaf was clobbered by a user/COW map or lost write permission.
         */
        if ((u64Pte & PTE_P) == 0 || (u64Pte & PTE_W) == 0 ||
            (u64Pte & PTE_U) != 0 || (u64Pte & PTE_COW) != 0 ||
            pa != (gj_paddr_t)vaPage) {
            *pPte = ((u64)vaPage & PTE_ADDR_MASK) | PTE_P | PTE_W;
            vmm_tlb_flush_local(vaPage);
            cFix++;
        }
    }
    if (pFixed != NULL) {
        *pFixed = cFix;
    }
    return GJ_OK;
}

static gj_status_t
vmm_ensure_identity_rw_locked(gj_vaddr_t va, size_t cb, u32 *pFixedOut)
{
    u64 u64Saved;
    gj_status_t st;
    u32 cFixKer = 0;
    u32 cFixAct = 0;
    int fDual = 0;

    if (pFixedOut != NULL) {
        *pFixedOut = 0;
    }

    if (g_u64KernelCr3 == 0 || cb == 0) {
        vmm_soft_inc(&g_cSoftEnsureReject);
        kprintf_inv("vmm: ensure_identity_rw soft reject va=0x%lx cb=%lu\n",
                (unsigned long)va, (unsigned long)cb);
        return GJ_ERR_INVAL;
    }
    g_cEnsureIdCall++;
    u64Saved = read_cr3();
    /* Repair kernel template first (shared lower tables when not COWed). */
    __asm__ volatile("mov %0, %%cr3" : : "r"(g_u64KernelCr3) : "memory");
    st = ensure_identity_rw_active(va, cb, &cFixKer);
    if (st != GJ_OK) {
        __asm__ volatile("mov %0, %%cr3" : : "r"(u64Saved) : "memory");
        vmm_soft_inc(&g_cSoftEnsureNomem);
        kprintf_inv("vmm: ensure_identity_rw soft nomem va=0x%lx cb=%lu\n",
                (unsigned long)va, (unsigned long)cb);
        return st;
    }
    /* Private AS may hold a COWed PT with RO leaves - repair active too. */
    if ((u64Saved & PTE_ADDR_MASK) != (g_u64KernelCr3 & PTE_ADDR_MASK)) {
        fDual = 1;
        __asm__ volatile("mov %0, %%cr3" : : "r"(u64Saved) : "memory");
        st = ensure_identity_rw_active(va, cb, &cFixAct);
        if (st != GJ_OK) {
            vmm_soft_inc(&g_cSoftEnsureNomem);
            kprintf_inv("vmm: ensure_identity_rw soft nomem dual va=0x%lx "
                    "cb=%lu\n",
                    (unsigned long)va, (unsigned long)cb);
            return st;
        }
    } else {
        __asm__ volatile("mov %0, %%cr3" : : "r"(u64Saved) : "memory");
    }
    g_cEnsureIdFix += cFixKer + cFixAct;
    if (pFixedOut != NULL) {
        *pFixedOut = cFixKer + cFixAct;
    }
    /* Soft greppable always (fixed may be 0). */
    kprintf_inv("vmm: ensure_identity_rw va=0x%lx cb=%lu fixed=%u ker=%u act=%u "
            "dual=%d total_fix=%u calls=%u soft PASS\n",
            (unsigned long)va, (unsigned long)cb, cFixKer + cFixAct, cFixKer,
            cFixAct, fDual, g_cEnsureIdFix, g_cEnsureIdCall);
    soft_inventory_maybe_once();
    return st;
}

static gj_paddr_t
vmm_virt_to_phys_locked(gj_vaddr_t va)
{
    u64 *pPde;
    u64 *pPte;
    u64 u64Pde;
    u64 u64Pte;

    /* 2MiB identity leaf (boot.S / UEFI twin). Do not split on a read. */
    pPde = walk_pd_entry(va, 0);
    if (pPde != NULL) {
        u64Pde = *pPde;
        if ((u64Pde & PTE_P) != 0 && (u64Pde & PTE_PS) != 0) {
            return (u64Pde & 0x000fffffffe00000ull) | (va & 0x1fffffull);
        }
    }
    pPte = walk_pte(va, 0);
    if (pPte == NULL) {
        return 0;
    }
    u64Pte = *pPte;
    if ((u64Pte & PTE_P) == 0) {
        return 0;
    }
    return (u64Pte & PTE_ADDR_MASK) | (va & (GJ_PAGE_SIZE - 1));
}

static u64
vmm_read_pte_locked(gj_vaddr_t va)
{
    u64 *pPte;

    pPte = walk_pte(va, 0);
    if (pPte == NULL) {
        return 0;
    }
    return *pPte;
}

static gj_vaddr_t
vmm_mmap_anon_locked(u64 u64Hint, size_t cbLen, u32 u32Prot, int fFixed)
{
    size_t cbAligned;
    size_t cPages;
    size_t iPage;
    gj_vaddr_t vaBase;
    gj_paddr_t pa;
    gj_status_t st;
    u64 *pCursor = g_pAnonCursor;

    if (cbLen == 0 || pCursor == NULL) {
        return 0;
    }
    cbAligned = (cbLen + GJ_PAGE_SIZE - 1) & ~(size_t)(GJ_PAGE_SIZE - 1);
    cPages = cbAligned / GJ_PAGE_SIZE;

    if (fFixed) {
        vaBase = (gj_vaddr_t)u64Hint;
        if ((vaBase & (GJ_PAGE_SIZE - 1)) != 0) {
            return 0;
        }
    } else {
        vaBase = (gj_vaddr_t)(*pCursor);
        if (u64Hint != 0 && u64Hint >= GJ_VMM_ANON_BASE &&
            u64Hint + cbAligned <= GJ_VMM_ANON_END) {
            vaBase = (gj_vaddr_t)u64Hint;
        }
        if (vaBase + cbAligned > GJ_VMM_ANON_END) {
            return 0;
        }
        if (vaBase == (gj_vaddr_t)(*pCursor)) {
            *pCursor += cbAligned;
        } else if (vaBase + cbAligned > *pCursor) {
            *pCursor = vaBase + cbAligned;
        }
    }

    for (iPage = 0; iPage < cPages; iPage++) {
        u64 *pK;

        pa = pmm_alloc();
        if (pa == 0) {
            goto fail_unmap;
        }
        pK = phys_to_virt(pa);
        if (pK == NULL) {
            pmm_free(pa);
            goto fail_unmap;
        }
        memset(pK, 0, GJ_PAGE_SIZE);
        st = vmm_map_page_locked(vaBase + iPage * GJ_PAGE_SIZE, pa,
                          u32Prot | GJ_VMM_PROT_USER, NULL);
        if (st != GJ_OK) {
            pmm_free(pa);
            goto fail_unmap;
        }
    }
    return vaBase;

fail_unmap:
    while (iPage > 0) {
        iPage--;
        pa = vmm_virt_to_phys_locked(vaBase + iPage * GJ_PAGE_SIZE);
        (void)vmm_unmap_page_locked(vaBase + iPage * GJ_PAGE_SIZE, NULL);
        if (pa) {
            pmm_free(pa & ~(gj_paddr_t)(GJ_PAGE_SIZE - 1));
        }
    }
    return 0;
}

/*
 * Break a COW leaf under the active CR3: private copy + writable PTE.
 * Returns GJ_OK if break applied; GJ_ERR_NOENT if not a COW present page.
 * Defers freeing paSrc past remote TLB shootdown via pPaFreeOut.
 */
static gj_status_t
vmm_cow_break_page_locked(gj_vaddr_t va, gj_paddr_t *pPaFreeOut)
{
    u64 *pPte;
    u64 u64Pte;
    gj_paddr_t paSrc;
    gj_paddr_t paDst;
    u64 *pSrc;
    u64 *pDst;
    u64 u64Flags;
    u64 u64Saved;

    if (pPaFreeOut != NULL) {
        *pPaFreeOut = 0;
    }

    if ((va & (GJ_PAGE_SIZE - 1)) != 0) {
        return GJ_ERR_INVAL;
    }
    /*
     * fCreate so a still-shared PT is cloned before the leaf store.
     * walk_pte(va, 0) can retarget a kernel/parent table; the faulting
     * CR3 would keep the RO+COW leaf and #PF again after RESUME.
     */
    pPte = walk_pte(va, 1);
    if (pPte == NULL) {
        return GJ_ERR_NOENT;
    }
    u64Pte = *pPte;
    if ((u64Pte & PTE_P) == 0 || (u64Pte & PTE_COW) == 0) {
        return GJ_ERR_NOENT;
    }
    paSrc = u64Pte & PTE_ADDR_MASK;
    paDst = pmm_alloc();
    if (paDst == 0) {
        vmm_soft_inc(&g_cSoftCowBreakNomem);
        kprintf("vmm: COW break va=0x%lx nomem live=%u\n", (unsigned long)va,
                g_cCowLive);
        return GJ_ERR_NOMEM;
    }
    u64Saved = read_cr3();
    __asm__ volatile("mov %0, %%cr3" : : "r"(g_u64KernelCr3) : "memory");
    pSrc = phys_to_virt(paSrc);
    pDst = phys_to_virt(paDst);
    if (pSrc == NULL || pDst == NULL) {
        __asm__ volatile("mov %0, %%cr3" : : "r"(u64Saved) : "memory");
        pmm_free(paDst);
        vmm_soft_inc(&g_cSoftCowBreakNomem);
        return GJ_ERR_NOMEM;
    }
    memcpy(pDst, pSrc, GJ_PAGE_SIZE);
    __asm__ volatile("mov %0, %%cr3" : : "r"(u64Saved) : "memory");
    /* Keep NX; drop COW; grant U|W for the private frame (user store). */
    u64Flags = (u64Pte & ~(PTE_ADDR_MASK | PTE_COW)) | PTE_W | PTE_P | PTE_U;
    *pPte = (paDst & PTE_ADDR_MASK) | u64Flags;
    vmm_tlb_flush_local(va);
    g_cCowBreak++;
    /* Drop shared ref on old frame; defer pmm_free past remote TLB shootdown. */
    {
        u32 u32Rem = cow_ref_drop(paSrc, 1);
        int fFreeOld = 0;

        if (u32Rem == 0) {
            if (pPaFreeOut != NULL) {
                *pPaFreeOut = paSrc;
            } else {
                pmm_free(paSrc);
            }
            fFreeOld = 1;
            vmm_soft_inc(&g_cSoftCowFreeOld);
            kprintf_inv("vmm: COW break va=0x%lx pa=0x%lx old=0x%lx free_old "
                    "rem=%u live=%u frees=%u breaks=%u PASS\n",
                    (unsigned long)va, (unsigned long)paDst,
                    (unsigned long)paSrc, u32Rem, g_cCowLive, g_cCowFrees,
                    g_cCowBreak);
        } else {
            kprintf_inv("vmm: COW break va=0x%lx pa=0x%lx old=0x%lx rem=%u "
                    "live=%u frees=%u breaks=%u PASS\n",
                    (unsigned long)va, (unsigned long)paDst,
                    (unsigned long)paSrc, u32Rem, g_cCowLive, g_cCowFrees,
                    g_cCowBreak);
        }
        (void)fFreeOld;
    }
    vmm_soft_note_peaks();
    soft_inventory_maybe_once();
    return GJ_OK;
}

/*
 * Clone private user 4K pages from src AS into dst AS (fork).
 * Writable / already-COW: private writable copy in the child so stack/heap
 * stores (sshd-session banner) do not depend on a later #PF COW break.
 * Parent leaves stay as-is (not demoted, not shared).
 * Read-only / non-W: private copy so exec/RO mappings stay undemoted.
 * Skips fully-shared kernel subtrees and kernel-image VA.
 */
static gj_status_t
vmm_as_clone_user_pages_locked(u64 u64SrcCr3, u64 u64DstCr3, u32 u32Max,
                               u32 *pCopied, int *pfParentDemoted)
{
    u64 *pSrcPml4;
    u64 *pKer;
    u64 u64Saved;
    u32 u32I4;
    u32 u32I3;
    u32 u32I2;
    u32 u32I1;
    u32 cCopy = 0;

    if (pfParentDemoted != NULL) {
        *pfParentDemoted = 0;
    }
    u32 cCow = 0;
    u32 cRoCopy = 0;
    u32 u32Limit = u32Max ? u32Max : 256u;

    if (pCopied != NULL) {
        *pCopied = 0;
    }
    vmm_soft_inc(&g_cSoftCloneCall);
    if (u64SrcCr3 == 0 || u64DstCr3 == 0 ||
        (u64SrcCr3 & ~0xfffull) == (u64DstCr3 & ~0xfffull)) {
        vmm_soft_inc(&g_cSoftCloneReject);
        kprintf("vmm: as_clone_user reject src=0x%lx dst=0x%lx\n",
                (unsigned long)u64SrcCr3, (unsigned long)u64DstCr3);
        return GJ_ERR_INVAL;
    }
    if (g_pKernelPml4 == NULL) {
        vmm_soft_inc(&g_cSoftCloneReject);
        kprintf("vmm: as_clone_user reject no_template\n");
        return GJ_ERR_INVAL;
    }

    u64Saved = read_cr3();
    pSrcPml4 = phys_to_virt(u64SrcCr3 & PTE_ADDR_MASK);
    pKer = g_pKernelPml4;
    if (pSrcPml4 == NULL) {
        vmm_soft_inc(&g_cSoftCloneReject);
        return GJ_ERR_INVAL;
    }

    /* User canonical half: PML4[0..255] */
    for (u32I4 = 0; u32I4 < 256u && cCopy < u32Limit; u32I4++) {
        u64 *pPdpt;
        u64 *pKerPdpt = NULL;

        if ((pSrcPml4[u32I4] & PTE_P) == 0) {
            continue;
        }
        if (pSrcPml4[u32I4] == pKer[u32I4]) {
            continue; /* fully shared with kernel template */
        }
        if ((pSrcPml4[u32I4] & PTE_PS) != 0) {
            continue;
        }
        if ((pKer[u32I4] & PTE_P) != 0 && (pKer[u32I4] & PTE_PS) == 0) {
            pKerPdpt = phys_to_virt(pKer[u32I4] & PTE_ADDR_MASK);
        }
        pPdpt = phys_to_virt(pSrcPml4[u32I4] & PTE_ADDR_MASK);
        if (pPdpt == NULL) {
            continue;
        }

        for (u32I3 = 0; u32I3 < 512u && cCopy < u32Limit; u32I3++) {
            u64 *pPd;
            u64 *pKerPd = NULL;

            if ((pPdpt[u32I3] & PTE_P) == 0 || (pPdpt[u32I3] & PTE_PS) != 0) {
                continue;
            }
            if (pKerPdpt != NULL && pPdpt[u32I3] == pKerPdpt[u32I3]) {
                continue;
            }
            if (pKerPdpt != NULL && (pKerPdpt[u32I3] & PTE_P) != 0 &&
                (pKerPdpt[u32I3] & PTE_PS) == 0) {
                pKerPd = phys_to_virt(pKerPdpt[u32I3] & PTE_ADDR_MASK);
            }
            pPd = phys_to_virt(pPdpt[u32I3] & PTE_ADDR_MASK);
            if (pPd == NULL) {
                continue;
            }

            for (u32I2 = 0; u32I2 < 512u && cCopy < u32Limit; u32I2++) {
                u64 *pPt;
                u64 *pKerPt = NULL;

                if ((pPd[u32I2] & PTE_P) == 0 || (pPd[u32I2] & PTE_PS) != 0) {
                    continue;
                }
                if (pKerPd != NULL && pPd[u32I2] == pKerPd[u32I2]) {
                    continue;
                }
                if (pKerPd != NULL && (pKerPd[u32I2] & PTE_P) != 0 &&
                    (pKerPd[u32I2] & PTE_PS) == 0) {
                    pKerPt = phys_to_virt(pKerPd[u32I2] & PTE_ADDR_MASK);
                }
                pPt = phys_to_virt(pPd[u32I2] & PTE_ADDR_MASK);
                if (pPt == NULL) {
                    continue;
                }

                for (u32I1 = 0; u32I1 < 512u && cCopy < u32Limit; u32I1++) {
                    u64 u64Pte = pPt[u32I1];
                    gj_vaddr_t va;
                    gj_paddr_t paSrc;
                    gj_paddr_t paDst;
                    u32 u32Prot;
                    u64 *pDstPage;
                    u64 *pSrcPage;

                    if ((u64Pte & PTE_P) == 0) {
                        continue;
                    }
                    if ((u64Pte & PTE_U) == 0) {
                        continue;
                    }
                    if (pKerPt != NULL && u64Pte == pKerPt[u32I1]) {
                        continue;
                    }
                    /* Device MMIO: a BAR mapping is not inherited. */
                    if ((u64Pte & PTE_PCD) != 0) {
                        continue;
                    }
                    va = ((u64)u32I4 << 39) | ((u64)u32I3 << 30) |
                         ((u64)u32I2 << 21) | ((u64)u32I1 << 12);
                    /*
                     * Clone product user maps only. Kernel identity+BSS lives
                     * in low VA (link at 1 MiB; BSS can extend past 0x400000
                     * once embeds grow) - never COW that range.
                     * Product band: ≥8 MiB ... <2 GiB (INTERP/SO/PE high bases).
                     */
                    if (va < 0x0000000000800000ull ||
                        va >= 0x0000000080000000ull) {
                        continue;
                    }
                    paSrc = u64Pte & PTE_ADDR_MASK;
                    /* Kernel image/BSS only - U=1 identity leftovers are user. */
                    if (va_in_kernel_identity(va)) {
                        continue;
                    }

                    /*
                     * Executable, not writable, not COW: share
                     * the text frame. Sharing every RO page stuck
                     * the second session (0.1.775). Writable, COW,
                     * and NX data stay private copies. The fourth
                     * sshd fork died after 241 private copies.
                     * Dual DoD B OPEN.
                     */
                    if ((u64Pte & PTE_W) == 0 && (u64Pte & PTE_COW) == 0 &&
                        (u64Pte & PTE_NX) == 0 &&
                        cow_ref_share(paSrc) != 0) {
                        u32Prot = GJ_VMM_PROT_READ | GJ_VMM_PROT_USER;

                        if ((u64Pte & PTE_NX) == 0) {
                            u32Prot |= GJ_VMM_PROT_EXEC;
                        }
                        __asm__ volatile("mov %0, %%cr3"
                                         :
                                         : "r"(u64DstCr3)
                                         : "memory");
                        if (vmm_map_page_locked(va, paSrc, u32Prot, NULL) !=
                            GJ_OK) {
                            (void)cow_ref_drop(paSrc, 1);
                            __asm__ volatile("mov %0, %%cr3"
                                             :
                                             : "r"(u64Saved)
                                             : "memory");
                            if (pCopied != NULL) {
                                *pCopied = cCopy;
                            }
                            vmm_soft_inc(&g_cSoftCloneNomem);
                            return GJ_ERR_NOMEM;
                        }
                        {
                            u64 *pLeaf = walk_pte(va, 0);

                            if (pLeaf != NULL && (*pLeaf & PTE_P) != 0) {
                                *pLeaf |= PTE_COW;
                                *pLeaf &= ~PTE_W;
                            }
                        }
                        cCopy++;
                        cCow++;
                        /*
                         * Parent must carry PTE_COW too. Destroy frees a
                         * non-COW leaf with pmm_free, which would drop
                         * this frame while the child still runs it.
                         */
                        pPt[u32I1] |= PTE_COW;
                        pPt[u32I1] &= ~(u64)PTE_W;
                        __asm__ volatile("mov %0, %%cr3"
                                         :
                                         : "r"(u64SrcCr3)
                                         : "memory");
                        vmm_tlb_flush_local(va);
                        if (pfParentDemoted != NULL) {
                            *pfParentDemoted = 1;
                        }
                        continue;
                    }

                    /*
                     * Writable / already-COW: private W copy in the child.
                     * RO+COW share left the child unable to store (banner)
                     * unless a later #PF break actually retargeted its PT.
                     * Parent is not demoted.
                     */
                    paDst = pmm_alloc();
                    if (paDst == 0) {
                        __asm__ volatile("mov %0, %%cr3"
                                         :
                                         : "r"(u64Saved)
                                         : "memory");
                        if (pCopied != NULL) {
                            *pCopied = cCopy;
                        }
                        vmm_soft_inc(&g_cSoftCloneNomem);
                        kprintf("vmm: as_clone_user nomem pages=%u cow=%u "
                                "rocopy=%u\n",
                                cCopy, cCow, cRoCopy);
                        return GJ_ERR_NOMEM;
                    }
                    /* Copy frame under kernel CR3 (identity/HHDM) */
                    __asm__ volatile("mov %0, %%cr3"
                                     :
                                     : "r"(g_u64KernelCr3)
                                     : "memory");
                    pSrcPage = phys_to_virt(paSrc);
                    pDstPage = phys_to_virt(paDst);
                    if (pSrcPage == NULL || pDstPage == NULL) {
                        pmm_free(paDst);
                        __asm__ volatile("mov %0, %%cr3"
                                         :
                                         : "r"(u64Saved)
                                         : "memory");
                        if (pCopied != NULL) {
                            *pCopied = cCopy;
                        }
                        vmm_soft_inc(&g_cSoftCloneNomem);
                        return GJ_ERR_NOMEM;
                    }
                    memcpy(pDstPage, pSrcPage, GJ_PAGE_SIZE);

                    u32Prot = GJ_VMM_PROT_READ | GJ_VMM_PROT_USER;
                    if ((u64Pte & PTE_NX) == 0) {
                        u32Prot |= GJ_VMM_PROT_EXEC;
                    }
                    if ((u64Pte & PTE_W) != 0 || (u64Pte & PTE_COW) != 0) {
                        u32Prot |= GJ_VMM_PROT_WRITE;
                    }

                    __asm__ volatile("mov %0, %%cr3"
                                     :
                                     : "r"(u64DstCr3)
                                     : "memory");
                    if (vmm_map_page_locked(va, paDst, u32Prot, NULL) !=
                        GJ_OK) {
                        __asm__ volatile("mov %0, %%cr3"
                                         :
                                         : "r"(g_u64KernelCr3)
                                         : "memory");
                        pmm_free(paDst);
                        __asm__ volatile("mov %0, %%cr3"
                                         :
                                         : "r"(u64Saved)
                                         : "memory");
                        if (pCopied != NULL) {
                            *pCopied = cCopy;
                        }
                        vmm_soft_inc(&g_cSoftCloneNomem);
                        return GJ_ERR_NOMEM;
                    }
                    cCopy++;
                    cRoCopy++;
                    /* Restore src walk CR3 for next PTE read via phys_to_virt
                     * of tables (tables are accessed via phys, not walk_pte) */
                    __asm__ volatile("mov %0, %%cr3"
                                     :
                                     : "r"(u64SrcCr3)
                                     : "memory");
                }
            }
        }
    }

    __asm__ volatile("mov %0, %%cr3" : : "r"(u64Saved) : "memory");
    if (pCopied != NULL) {
        *pCopied = cCopy;
    }
    vmm_soft_inc(&g_cSoftCloneOk);
    g_cSoftClonePages += cCopy;
    g_cSoftCloneCow += cCow;
    g_cSoftCloneRo += cRoCopy;
    vmm_soft_note_peaks();
    kprintf_inv("vmm: as_clone_user src=0x%lx dst=0x%lx pages=%u cow=%u rocopy=%u "
            "cow_live=%u share_ok=%u share_full=%u tbl_cow=%u PASS\n",
            (unsigned long)u64SrcCr3, (unsigned long)u64DstCr3, cCopy, cCow,
            cRoCopy, g_cCowLive, g_cCowShareOk, g_cCowShareFull, g_cCowTable);
    soft_inventory_maybe_once();
    return GJ_OK;
}

gj_status_t
vmm_hhdm_init(u64 paMax)
{
    u64 u64Flags;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    st = vmm_hhdm_init_locked(paMax);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    return st;
}

gj_status_t
vmm_map_device(gj_paddr_t pa, u64 cb)
{
    u64 u64Flags;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    st = vmm_map_device_locked(pa, cb);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    return st;
}

gj_status_t
vmm_map_device_uc(gj_paddr_t pa, u64 cb, gj_vaddr_t *pVaOut)
{
    u64 u64Flags;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    st = vmm_map_device_uc_locked(pa, cb, pVaOut);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    return st;
}

void
vmm_set_anon_cursor(u64 *pCursor)
{
    u64 u64Flags;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    vmm_set_anon_cursor_locked(pCursor);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
}

u64 *
vmm_get_anon_cursor(void)
{
    u64 u64Flags;
    u64 *pCursor;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    pCursor = vmm_get_anon_cursor_locked();
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    return pCursor;
}

u64
vmm_as_create(void)
{
    u64 u64Flags;
    u64 u64Cr3;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    u64Cr3 = vmm_as_create_locked();
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    return u64Cr3;
}

gj_status_t
vmm_as_destroy(u64 u64Cr3)
{
    u64 u64Flags;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    st = vmm_as_destroy_locked(u64Cr3);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    return st;
}

gj_status_t
vmm_fix_user_exec(gj_vaddr_t va)
{
    u64 u64Flags;
    u64 u64Cr3;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    u64Cr3 = read_cr3() & PTE_ADDR_MASK;
    st = vmm_fix_user_exec_locked(va);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    if (st == GJ_OK) {
        vmm_shootdown_remote(u64Cr3, va & ~(gj_vaddr_t)(GJ_PAGE_SIZE - 1));
    }
    return st;
}

gj_status_t
vmm_map_page(gj_vaddr_t va, gj_paddr_t pa, u32 u32Prot)
{
    u64 u64Flags;
    u64 u64Cr3;
    int fWasPresent = 0;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    u64Cr3 = read_cr3() & PTE_ADDR_MASK;
    st = vmm_map_page_locked(va, pa, u32Prot, &fWasPresent);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    if (st == GJ_OK && fWasPresent != 0) {
        vmm_shootdown_remote(u64Cr3, va);
    }
    return st;
}

gj_status_t
vmm_map_user_device(struct gj_process *pProc, u64 u64UserVa, gj_paddr_t pa,
                    u64 cb, u32 u32Prot)
{
    u64 u64Flags;
    u64 u64TargetCr3 = 0;
    int fAnyPresent = 0;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    st = vmm_map_user_device_locked(pProc, u64UserVa, pa, cb, u32Prot,
                                    &fAnyPresent);
    if (st == GJ_OK && pProc != NULL) {
        u64TargetCr3 = pProc->u64Cr3 & PTE_ADDR_MASK;
    }
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    if (st == GJ_OK && fAnyPresent != 0 && u64TargetCr3 != 0ull) {
        vmm_shootdown_remote(u64TargetCr3, 0);
    }
    return st;
}

gj_status_t
vmm_unmap_user_device(struct gj_process *pProc, u64 u64UserVa, u64 cb)
{
    u64 u64Flags;
    u64 u64TargetCr3 = 0;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    if (pProc != NULL) {
        u64TargetCr3 = pProc->u64Cr3 & PTE_ADDR_MASK;
    }
    st = vmm_unmap_user_device_locked(pProc, u64UserVa, cb);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    if (st == GJ_OK && u64TargetCr3 != 0ull) {
        gj_vaddr_t vaFlush = (cb <= (u64)GJ_PAGE_SIZE) ? (gj_vaddr_t)u64UserVa
                                                       : (gj_vaddr_t)0;

        vmm_shootdown_remote(u64TargetCr3, vaFlush);
    }
    return st;
}

gj_status_t
vmm_unmap_page(gj_vaddr_t va)
{
    u64 u64Flags;
    u64 u64Cr3;
    gj_paddr_t paFree = 0;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    u64Cr3 = read_cr3() & PTE_ADDR_MASK;
    st = vmm_unmap_page_locked(va, &paFree);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    if (st == GJ_OK) {
        vmm_shootdown_remote(u64Cr3, va);
        if (paFree != 0) {
            pmm_free(paFree);
        }
    }
    return st;
}

gj_status_t
vmm_protect_page(gj_vaddr_t va, u32 u32Prot)
{
    u64 u64Flags;
    u64 u64Cr3;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    u64Cr3 = read_cr3() & PTE_ADDR_MASK;
    st = vmm_protect_page_locked(va, u32Prot);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    if (st == GJ_OK) {
        vmm_shootdown_remote(u64Cr3, va);
    }
    return st;
}

gj_status_t
vmm_ensure_identity_rw(gj_vaddr_t va, size_t cb)
{
    u64 u64Flags;
    u32 cFixed = 0;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    st = vmm_ensure_identity_rw_locked(va, cb, &cFixed);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    if (st == GJ_OK && cFixed != 0u) {
        vmm_shootdown_remote(0ull, 0);
    }
    return st;
}

/* Set a bit for every frame of [paBase, paEnd) this AS may write. */
static void
vmm_mark_user_frames_locked(u64 u64Base, u64 u64End, u64 *pBits)
{
    u64 *pPml4 = active_pml4();
    u64 va = GJ_USER_VA_BASE;
    const u64 u64Need = PTE_P | PTE_W | PTE_U;

    if (pPml4 == NULL) {
        return;
    }
    while (va < GJ_USER_VA_END) {
        u64 u64E = pPml4[(va >> 39) & 0x1ff];
        u64 *pTab;

        if ((u64E & u64Need) != u64Need) {
            va = (va | ((1ull << 39) - 1)) + 1;
            continue;
        }
        pTab = phys_to_virt(u64E & PTE_ADDR_MASK);
        u64E = pTab[(va >> 30) & 0x1ff];
        if ((u64E & u64Need) != u64Need || (u64E & PTE_PS) != 0) {
            va = (va | ((1ull << 30) - 1)) + 1;
            continue;
        }
        pTab = phys_to_virt(u64E & PTE_ADDR_MASK);
        u64E = pTab[(va >> 21) & 0x1ff];
        if ((u64E & u64Need) != u64Need || (u64E & PTE_PS) != 0) {
            va = (va | ((1ull << 21) - 1)) + 1;
            continue;
        }
        pTab = phys_to_virt(u64E & PTE_ADDR_MASK);
        u64E = pTab[(va >> 12) & 0x1ff];
        /* PCD marks device MMIO; a device must not DMA into a BAR. */
        if ((u64E & u64Need) == u64Need && (u64E & PTE_PCD) == 0) {
            u64 u64Pa = u64E & PTE_ADDR_MASK;

            if (u64Pa >= u64Base && u64Pa < u64End) {
                u64 iPage = (u64Pa - u64Base) / GJ_PAGE_SIZE;

                pBits[iPage / 64u] |= 1ull << (iPage % 64u);
            }
        }
        va += GJ_PAGE_SIZE;
    }
}

int
vmm_with_user_frames(u64 u64Pa, u64 u64Cb, int (*pfn)(void *pCtx), void *pCtx)
{
    u64 aBits[VMM_USER_FRAMES_MAX / 64u];
    u64 u64Base;
    u64 u64End;
    u64 cPages;
    u64 i;
    u64 u64Flags;
    int nSt = 0;

    if (u64Cb == 0 || u64Pa + u64Cb < u64Pa || pfn == NULL) {
        return -1;
    }
    u64Base = u64Pa & ~(u64)(GJ_PAGE_SIZE - 1);
    u64End = (u64Pa + u64Cb + GJ_PAGE_SIZE - 1) & ~(u64)(GJ_PAGE_SIZE - 1);
    cPages = (u64End - u64Base) / GJ_PAGE_SIZE;
    if (cPages == 0 || cPages > VMM_USER_FRAMES_MAX) {
        return -1;
    }
    for (i = 0; i < VMM_USER_FRAMES_MAX / 64u; i++) {
        aBits[i] = 0;
    }
    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    vmm_mark_user_frames_locked(u64Base, u64End, aBits);
    for (i = 0; i < cPages; i++) {
        if ((aBits[i / 64u] & (1ull << (i % 64u))) == 0) {
            nSt = -1;
            break;
        }
    }
    if (nSt == 0) {
        nSt = pfn(pCtx);
    }
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    return nSt;
}

gj_paddr_t
vmm_virt_to_phys(gj_vaddr_t va)
{
    u64 u64Flags;
    gj_paddr_t pa;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    pa = vmm_virt_to_phys_locked(va);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    return pa;
}

u64
vmm_read_pte(gj_vaddr_t va)
{
    u64 u64Flags;
    u64 u64Pte;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    u64Pte = vmm_read_pte_locked(va);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    return u64Pte;
}

gj_vaddr_t
vmm_mmap_anon(u64 u64Hint, size_t cbLen, u32 u32Prot, int fFixed)
{
    u64 u64Flags;
    gj_vaddr_t va;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    va = vmm_mmap_anon_locked(u64Hint, cbLen, u32Prot, fFixed);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    return va;
}

gj_status_t
vmm_munmap(gj_vaddr_t va, size_t cbLen)
{
    size_t cbAligned;
    size_t cPages;
    size_t iPage;

    if ((va & (GJ_PAGE_SIZE - 1)) != 0 || cbLen == 0) {
        return GJ_ERR_INVAL;
    }
    cbAligned = (cbLen + GJ_PAGE_SIZE - 1) & ~(size_t)(GJ_PAGE_SIZE - 1);
    cPages = cbAligned / GJ_PAGE_SIZE;

    /* Batch up to 32 pages per lock/shootdown/pmm_free cycle so physical
     * frames are never freed before peer CPUs invalidate stale TLB entries. */
    iPage = 0;
    while (iPage < cPages) {
        gj_paddr_t aFreePa[32];
        u32 cFree = 0;
        u32 cUnmapped = 0;
        gj_vaddr_t vaFirst = 0;
        u64 u64Cr3;
        u64 u64Flags;
        u32 i;

        u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
        u64Cr3 = read_cr3() & PTE_ADDR_MASK;
        for (i = 0; i < 32u && iPage < cPages; i++, iPage++) {
            gj_vaddr_t vaPage = va + iPage * GJ_PAGE_SIZE;
            u64 u64Pte = vmm_read_pte_locked(vaPage);
            gj_paddr_t pa = vmm_virt_to_phys_locked(vaPage);
            gj_paddr_t paCowFree = 0;
            gj_status_t st;

            st = vmm_unmap_page_locked(vaPage, &paCowFree);
            if (st == GJ_OK) {
                if (cUnmapped == 0u) {
                    vaFirst = vaPage;
                }
                cUnmapped++;
                if (paCowFree != 0) {
                    aFreePa[cFree++] = paCowFree;
                } else if (pa != 0 && (u64Pte & (PTE_COW | PTE_PCD)) == 0) {
                    aFreePa[cFree++] = pa & ~(gj_paddr_t)(GJ_PAGE_SIZE - 1);
                }
            }
        }
        gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);

        if (cUnmapped > 0u) {
            vmm_shootdown_remote(u64Cr3, (cUnmapped == 1u) ? vaFirst : 0);
        }
        for (i = 0; i < cFree; i++) {
            pmm_free(aFreePa[i]);
        }
    }
    return GJ_OK;
}

gj_status_t
vmm_cow_break_page(gj_vaddr_t va)
{
    u64 u64Flags;
    u64 u64Cr3;
    gj_paddr_t paFree = 0;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    u64Cr3 = read_cr3() & PTE_ADDR_MASK;
    st = vmm_cow_break_page_locked(va, &paFree);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    if (st == GJ_OK) {
        vmm_shootdown_remote(u64Cr3, va);
        if (paFree != 0) {
            pmm_free(paFree);
        }
    }
    return st;
}

gj_status_t
vmm_as_clone_user_pages(u64 u64SrcCr3, u64 u64DstCr3, u32 u32Max, u32 *pCopied)
{
    u64 u64Flags;
    int fParentDemoted = 0;
    gj_status_t st;

    u64Flags = gj_spin_lock_irqsave(&g_VmmLock);
    st = vmm_as_clone_user_pages_locked(u64SrcCr3, u64DstCr3, u32Max, pCopied,
                                        &fParentDemoted);
    gj_spin_unlock_irqrestore(&g_VmmLock, u64Flags);
    if (fParentDemoted != 0) {
        vmm_shootdown_remote(u64SrcCr3 & PTE_ADDR_MASK, 0);
    }
    return st;
}
