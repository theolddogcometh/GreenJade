/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Per-CPU state (struct gj_cpu) + soft pool inventory.
 * Pure C11 freestanding; dual-licensed MIT OR Apache-2.0.
 *
 * -------------------------------------------------------------------------
 * Scope
 * -------------------------------------------------------------------------
 * x86_64 product path: one published percpu block per logical CPU. GS_BASE
 * (and KERNEL_GS_BASE for swapgs) point at that block so SYSCALL / IRQ soft
 * paths can recover kernel stack and current thread without a global lock.
 *
 * This header is the soft contract for layout and pool observability.
 * Implementation lives in kernel/cpu/cpu.c; asm offsets are consumed by
 * syscall_entry.S and related stubs - treat the leading fields as ABI.
 *
 * Platform profile: docs/X86_64_INTEL_PLATFORM.md P-SMP-1..6, P-ABI-1.
 * Design ceiling: GJ_MAX_CPUS / GJ_CPU_STATIC_MAX in gj/config.h.
 *
 * -------------------------------------------------------------------------
 * Layout contract (asm offsets - do not reorder leading fields)
 * -------------------------------------------------------------------------
 *   +0  u64KernelRsp   kernel/syscall stack top (gs:0 on SYSCALL entry)
 *   +8  u64UserRsp     user RSP snapshot (swapgs / sysret path)
 *   +16 u64UserRip     user RIP snapshot
 *   +24 u64UserRflags  user RFLAGS snapshot
 *   +32 pCurrent       scheduler current thread (struct gj_thread *)
 *   +40 u64Cr3         active address-space CR3 shadow
 *   +48 u64UserRbx     SYSCALL-entry user rbx (Linux fork callee-saves)
 *   +56 u64UserRbp
 *   +64 u64UserR12
 *   +72 u64UserR13
 *   +80 u64UserR14
 *   +88 u64UserR15
 * Remaining fields (u32CpuId, u32Online, aSyscallStack[]) may grow only
 * after this prefix; never insert between +0 and +40.
 *
 * Percpu pool
 * -----------
 *   Static BSS  [0 .. GJ_CPU_STATIC_MAX)     - always linked in image
 *   PMM growth  [STATIC_MAX .. GJ_MAX_CPUS)  - cpu_init_ap allocates dyn
 *
 * Soft inventory (boot telemetry / probes - not hot-path locks)
 * ------------------------------------------------------------
 *   cpu_for_id / cpu_slot_online / cpu_dyn_percpu_count
 *   cpu_soft_* snapshot, kind, counters, greppable cpu_soft_log
 *
 * Soft never hard-gates product bring-up. Counters wrap OK.
 *
 * greppable: cpu: soft
 * greppable: GJ_CPU_SOFT_KIND_
 * greppable: cpu_soft_log / cpu_soft_snapshot / cpu_for_id
 * greppable: GS_BASE KERNEL_GS swapgs
 */
#pragma once

#include <gj/config.h>
#include <gj/types.h>

struct gj_thread;
struct gj_process;

/**
 * Per-CPU fallback stack size (bytes).
 * Used as BSP stack before a thread installs its own kstack; hard IRQs use
 * TSS.RSP0 (see gj/gdt.h), not this array, once the TSS is live.
 */
#define GJ_SYSCALL_STACK_SIZE (16u * 1024u)

/* Soft percpu publish class for a slot (derived + sticky counters). */
#define GJ_CPU_SOFT_KIND_NONE    0u /* OOB or never published online */
#define GJ_CPU_SOFT_KIND_STATIC  1u /* BSS g_aCpus[] online */
#define GJ_CPU_SOFT_KIND_DYN     2u /* PMM-backed g_apCpuDyn[] online */

/**
 * Soft snapshot of the percpu pool (static BSS + PMM dyn growth).
 * Filled by cpu_soft_snapshot(); safe for BSP telemetry after cpu_init_bsp.
 * All sticky counters are wrap-OK diagnostics - never used as hard gates.
 */
struct gj_cpu_soft {
    u32 u32Online;        /* published online count (g_u32NOnline) */
    u32 u32StaticOnline;  /* online slots in [0, GJ_CPU_STATIC_MAX) */
    u32 u32DynOnline;     /* online slots in [STATIC_MAX, GJ_MAX_CPUS) */
    u32 u32DynAlloc;      /* successful PMM percpu allocations */
    u32 u32Oom;           /* PMM percpu alloc failures (sticky) */
    u32 u32Reject;        /* cpu_init_ap OOB / BSP-id rejects (sticky) */
    u32 u32Idempotent;    /* already-online early returns (sticky) */
    u32 u32MaxOnlineId;   /* highest published cpu id (0 if BSP only) */
    u32 u32StaticMax;     /* GJ_CPU_STATIC_MAX (design) */
    u32 u32MaxCpus;       /* GJ_MAX_CPUS (design ceiling) */
    u32 u32LastInitId;    /* last cpu_init_ap id seen (0 after BSP only) */
    u32 u32LastPages;     /* page count of last dyn alloc attempt */
    u64 u64LastDynPa;     /* PA of last successful dyn alloc (0 if none) */
    u32 u32PercpuBytes;   /* sizeof(struct gj_cpu) */
    u32 u32GsSane;        /* soft: 1 if current GS_BASE is a published slot */
};

/**
 * Per-CPU control block. One published instance per online logical CPU.
 *
 * Leading prefix (+0..+40) plus user callee-saves (+48..+88) are an
 * asm/SYSCALL contract - see file banner.
 * aSyscallStack is the early/fallback stack body; after a thread is current,
 * u64KernelRsp is typically retargeted to that thread's kernel stack top.
 */
struct gj_cpu {
    /* Must stay at start - asm offsets (syscall_entry.S / swapgs path). */
    u64                 u64KernelRsp;   /* +0  top of per-CPU syscall/kernel stack */
    u64                 u64UserRsp;     /* +8 */
    u64                 u64UserRip;     /* +16 */
    u64                 u64UserRflags;  /* +24 */
    struct gj_thread   *pCurrent;       /* +32 */
    u64                 u64Cr3;         /* +40 current CR3 */
    u64                 u64UserRbx;     /* +48 user callee-saves at SYSCALL */
    u64                 u64UserRbp;     /* +56 */
    u64                 u64UserR12;     /* +64 */
    u64                 u64UserR13;     /* +72 */
    u64                 u64UserR14;     /* +80 */
    u64                 u64UserR15;     /* +88 */
    /* GS+96. 0 means this CPU is not inside a SYSCALL. Cleared in
     * syscall_entry.S after cli and before sysretq. */
    u32                 u32SyscallOwner;
    u32                 u32CpuId;
    u32                 u32Online;      /* 1 once GS published for this slot */
    u8                  aSyscallStack[GJ_SYSCALL_STACK_SIZE]
        __attribute__((aligned(16)));
};

_Static_assert(offsetof(struct gj_cpu, u64KernelRsp) == 0, "gs+0 KernelRsp");
_Static_assert(offsetof(struct gj_cpu, u64UserRsp) == 8, "gs+8 UserRsp");
_Static_assert(offsetof(struct gj_cpu, u64UserRip) == 16, "gs+16 UserRip");
_Static_assert(offsetof(struct gj_cpu, u64UserRflags) == 24, "gs+24 UserRflags");
_Static_assert(offsetof(struct gj_cpu, pCurrent) == 32, "gs+32 pCurrent");
_Static_assert(offsetof(struct gj_cpu, u64Cr3) == 40, "gs+40 Cr3");
_Static_assert(offsetof(struct gj_cpu, u64UserRbx) == 48, "gs+48 UserRbx");
_Static_assert(offsetof(struct gj_cpu, u64UserRbp) == 56, "gs+56 UserRbp");
_Static_assert(offsetof(struct gj_cpu, u64UserR12) == 64, "gs+64 UserR12");
_Static_assert(offsetof(struct gj_cpu, u64UserR13) == 72, "gs+72 UserR13");
_Static_assert(offsetof(struct gj_cpu, u64UserR14) == 80, "gs+80 UserR14");
_Static_assert(offsetof(struct gj_cpu, u64UserR15) == 88, "gs+88 UserR15");
_Static_assert(offsetof(struct gj_cpu, u32SyscallOwner) == 96,
               "gs+96 SyscallOwner");

/**
 * Publish BSP slot 0: zero/fill g_aCpus[0], set u64KernelRsp to stack top,
 * mark online, program GS_BASE via cpu_gs_init. Call once on the boot CPU
 * before SYSCALL MSRs or AP bring-up depend on cpu_current().
 */
void cpu_init_bsp(void);

/**
 * Online secondary CPU slot after the AP has reached long mode.
 * Idempotent: already-online slots soft-count and return. May PMM-allocate
 * a dyn percpu block when u32CpuId >= GJ_CPU_STATIC_MAX.
 */
void cpu_init_ap(u32 u32CpuId);

/**
 * Hot path: return the percpu block for the executing CPU (via GS_BASE).
 * Undefined before cpu_gs_init / cpu_init_bsp on that CPU.
 */
struct gj_cpu *cpu_current(void);

/** Hot path: logical cpu id of the executing CPU (u32CpuId). */
u32  cpu_id(void);

/** Published online inventory count (BSP + APs that completed cpu_init_ap). */
u32  cpu_online_count(void);

/**
 * Soft inventory: published percpu for slot, or NULL if OOB / not online.
 * Safe for BSP telemetry; not a substitute for cpu_current() on the hot path.
 */
struct gj_cpu *cpu_for_id(u32 u32CpuId);

/** Soft: 1 if slot has published online percpu (static or PMM-dyn). */
int  cpu_slot_online(u32 u32CpuId);

/** Soft: count of successful PMM-backed percpu allocations (id >= STATIC_MAX). */
u32  cpu_dyn_percpu_count(void);

/* ------------------------------------------------------------------ */
/* Soft percpu pool observability (boot telemetry - not hot-path)       */
/* ------------------------------------------------------------------ */

/** Soft snapshot of pool / counter inventory into *pOut (NULL-safe). */
void cpu_soft_snapshot(struct gj_cpu_soft *pOut);

/**
 * Soft: publish class for slot (GJ_CPU_SOFT_KIND_*).
 * NONE if OOB or not online; STATIC / DYN when published.
 */
u32  cpu_soft_kind(u32 u32CpuId);

/** Soft: count of online slots in the static BSS pool. */
u32  cpu_soft_static_online(void);

/** Soft: count of online PMM-dyn slots (id >= STATIC_MAX). */
u32  cpu_soft_dyn_online(void);

/** Soft: sticky PMM percpu OOM fail count. */
u32  cpu_soft_oom_count(void);

/** Soft: highest published online cpu id (0 when only BSP). */
u32  cpu_soft_max_online_id(void);

/**
 * Preempt depth for this CPU. A non-zero depth keeps the quantum from
 * slicing the current thread. Spinlocks raise it for the hold.
 */
void cpu_preempt_inc(void);
void cpu_preempt_dec(void);
u32  cpu_preempt_depth(void);

/** Soft: kstack top (u64KernelRsp) for published slot, or 0. */
u64  cpu_soft_kstack_top(u32 u32CpuId);

/** Soft: CR3 shadow for published slot, or 0 if unpublished. */
u64  cpu_soft_cr3(u32 u32CpuId);

/**
 * Soft: 1 if MSR_GS_BASE points at a published online percpu (static or dyn).
 * BSP before GS init may report 0; after cpu_init_bsp should be 1 on BSP.
 */
int  cpu_soft_gs_sane(void);

/**
 * Greppable percpu soft summary. Emits:
 *   cpu: soft PASS|UP|PARTIAL online=... static=... dyn=... oom=... ...
 *   cpu: soft slot=... kind=... kstack=... cr3=... thr=...
 * Safe any time after cpu_init_bsp; also invoked from BSP/AP soft paths.
 * greppable: cpu: soft
 */
void cpu_soft_log(void);

/** Install pThr as this CPU's pCurrent (scheduler / context switch). */
void cpu_set_current_thread(struct gj_thread *pThr);

/** Return pCurrent for this CPU, or NULL if none / pre-sched. */
struct gj_thread *cpu_current_thread(void);

/**
 * Write CR3 and update the percpu CR3 shadow (u64Cr3).
 * Publishes u64Cr3 seq-cst before mov cr3 so SMP TLB shootdown never misses
 * a concurrent switch into the target address space.
 */
void cpu_load_cr3(u64 u64Cr3);

/** Return published active CR3 (page-aligned) for CPU slot, or 0 if offline. */
u64  cpu_active_cr3(u32 u32CpuId);

/** Program IA32_FS_BASE (clone SETTLS / arch_prctl ARCH_SET_FS). */
void cpu_set_fs_base(u64 u64Base);

/** Read live CR3 from the CPU (not only the soft shadow). */
u64  cpu_read_cr3(void);

/**
 * Program IA32_GS_BASE (and related) so GS points at *pCpu.
 * Required before cpu_current() / SYSCALL entry can use gs: offsets.
 */
void cpu_gs_init(struct gj_cpu *pCpu);

/**
 * Snapshot GS user callee-saves for LINUX fork child u32Thr.
 * Parent is still in this SYSCALL; live GS rbx/rbp/r12-r15 are the user's.
 * cpu_enter_user copies this onto the child TCB before sysretq.
 */
void cpu_fork_capture_user_gprs(u32 u32Thr);

/*
 * TSC-deadline stays off. apic_timer_hz forces g_fTscDeadline = 0 and
 * programs a periodic local APIC (LAPIC_TIMER_PERIODIC, bit 17, vector
 * 48, mask bit clear). The AP local-timer path does the same when
 * g_fTscDeadline is 0. Do not set the deadline flag and do not arm
 * IA32_TSC_DEADLINE. The old freeze was HLT while LVTT was in
 * TSC-deadline mode (bit 18, guest LVTT 0x40030, IRR empty, host thread
 * time flat). That mode is not programmed now. scheduler_run and
 * scheduler_run_ap call this once when pick_next is the idle thread or
 * the current thread, then the for(;;) loop returns to schedule. One
 * periodic LAPIC interrupt (PIT on the boot CPU as well) resumes the
 * instruction after hlt. timer_sleep_until is a different function and
 * stays sti; pause. 0.1.610 and 0.1.611: do not put thread_yield,
 * thread_block, or schedule into this idle helper. Dual DoD A and B
 * stay OPEN.
 */
static inline void
cpu_idle_hlt(void)
{
    __asm__ volatile (
        "sti\n\t"
        "hlt\n\t"
        ::: "memory");
}
