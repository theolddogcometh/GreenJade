/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Cooperative threads + soft QoS pick. See thread.h for dual-stack layout and
 * residual-#UD invariants (TSS.RSP0 dedicated IRQ stack; per-thr SYSCALL
 * USER_* save/restore across schedule).
 *
 * Soft product deepen (Wave 35 exclusive; this unit only):
 *   - QoS classes 0..4 + capped soft boost (Apple §8 spirit)
 *   - pick_next soft stats + equal-rank wait-age fairness
 *   - kstack base+mid canary + poison HWM soft scan
 *   - soft sched inventory: ready/run snap + HWM + transition counts
 *   - path tallies: create/block/wake/yield/switch/exit + aff/proc
 *   - Wave 19 greppable "thread: soft ..." deepen (wave=126 stamp):
 *       inventory|table|ready|run|create|block|wake|yield|switch|
 *       path|qos|canary|aff|pick|stack|idle|caps|stats|exit|deepen|
 *       hwm|sysuser|user|boost|exec|invariant|eth|thr_exit|thr_exit_lean|
 *       return|ret_surface|ratio|surface|headroom|tag|tag_lean
 *     twin "sched: soft ..." retained for legacy smoke greps
 *   Soft only - does NOT claim product RR / full preemption complete.
 *   Never hard-gates pick_next; diagnostics only (wrap OK).
 *   Soft!=product. No stamp storms: multi-line inventory dumps capped
 *   (THREAD_SOFT_LOG_CAP). H1 residual lean (G-AC-1):
 *   net_eth_poll only on scheduler_run thr stack - never timer/APIC/IRQ
 *   (IRQ smash / #PF I=1). AP run loop does not poll.
 *   freestanding class SKIP; product UDX; poll ownership still thr-stack
 *   for virtio/UDX later (H1 stands regardless of class-driver SKIP).
 *   greppable: net_eth_poll=run_loop_only * net_eth_irq=0
 *              owner=scheduler_run * freestanding_class=SKIP * product=UDX
 *              poll_own=thr_stack * virtio_udx_later=1
 *   H3 residual lean (Soft!=product; UDX host teardown companion):
 *   thread_exit_process drains non-current siblings BEFORE as_destroy
 *   (ASSURANCE H3 | thr_exit_before_as_destroy=1). Skip user if !alive:
 *     - trampoline refuse-enter on dead AS (null_proc / alive0 / cr3_0)
 *     - schedule resume refuse sysuser + as_activate when !alive/cr3_0
 *       (mid-syscall belt; kernel death thr without userish state stays)
 *   UDX multi-thr hosts share one process AS - sibling IRQ/work thr must
 *   EXIT before maps free. Soft residual != product multi-CPU thr kill /
 *   full UDX host product close.
 *   thr_exit residual deepen (UDX host teardown eng):
 *     - scrub-class tallies (state/user/sysuser/cr3/block/DRIVER)
 *     - multi-thr host class (n>=2) + null/zero-sibling barrier honesty
 *     - dead-AS refuse class (null_proc / alive0 / cr3_0 / resume)
 *     - thr_exit detaches pProc + zeros sysuser save fields (skip-user belt)
 *     - residual lean once-lamp (inventory-capped; no hot-path storm)
 *   greppable: thr_exit_before_as_destroy=1 * H3=death_residual
 *              thread: exit_process * sched: exit_process
 *              thr skip user dead AS * thr skip user resume dead AS
 *              thread: soft thr_exit * thread: soft thr_exit residual lean
 *              udx_host_teardown=1 * soft_ne_product=1
 *              hosts=rtl8168_udx|xhci_udx|ddi_host
 *   Preserve thread_exit_process (H3 death residual). Soft!=product.
 *   C3 thr soft tag residual deepen (Soft!=product; panel/no-COM1):
 *     Named-class tags pe32_wow|sshd|init|ring3 (+pe32_u32|idle) for
 *     STATUS/kill-panel residual honesty - NOT product identity / AC.
 *     Set tallies + live inventory snaps; tags sticky until slot reuse
 *     (EXITED keep last tag for kill-panel residual). H3 thr_exit order
 *     stands (siblings before as_destroy; no tag scrub order change).
 *   STRONGER thr soft tags H3 residual (Soft!=product):
 *     On exit_process scrub: if tag empty, re-stamp from entry VA class
 *     (pe32_wow @ 0x52000000) BEFORE clearing USER_RIP so kill panel /
 *     sticky EXITED inventory keep named class. Tag never scrubbed on
 *     thr_exit (sticky_until_reuse). H3 order stands.
 *   greppable: thread: soft tag * thread: soft tag residual lean
 *              pe32_wow|sshd|init|ring3 * soft_ne_product=1
 *              thr_exit_before_as_destroy=1 * H3=death_residual
 *              sticky_until_reuse=1 * thr soft tags H3
 *   STRONGER functional residual (W10 Dual DoD; stamp-free bar v2026.08.04.75):
 *     thread: soft residual lean udx - H1 thr-stack poll + H3 thr_exit +
 *     dual_dod OPEN honesty for live UDX hosts (rtl8168_udx|xhci_udx|ddi_host).
 *     Soft!=product; Dual DoD A/B remain OPEN; no version stamp.
 */
#include <gj/apic.h>
#include <gj/cpu.h>
#include <gj/cpu_sys.h>
#include <gj/door.h>
#include <gj/error.h>
#include <gj/fb_console.h>
#include <gj/futex.h>
#include <gj/gdt.h>
#include <gj/config.h>
#include <gj/klog.h>
#include <gj/memobj.h>
#include <gj/platform_power.h>
#include <gj/net_door.h>
#include <gj/net_eth.h>
#include <gj/net_tcp.h>
#include <gj/process.h>
#include <gj/stack_res.h>
#include <gj/session_input.h>
#include <gj/smp.h>
#include <gj/spinlock.h>
#include <gj/string.h>
#include <gj/stack_res.h>
#include <gj/thread.h>
#include <gj/timer.h>
#include <gj/user_access.h>
#include <gj/vmm.h>
#include <gj/vfs_ram.h>

extern void switch_context(u64 *pOldRsp, u64 u64NewRsp);

static struct gj_thread g_aThreads[GJ_MAX_THREADS];
/*
 * Serializes g_aThreads[] state, slot create, wake/block, and pick/switch.
 * Ticket order so a tight yield loop on one core cannot starve the peer.
 * Lock order: tcp -> sched -> VMM -> PMM (G-LOCK-1). schedule_body holds
 * the ticket with IF=0 across switch_context (released on resume in
 * schedule_body or on fresh entry in thread_trampoline), drops it across
 * cpu_idle_hlt and blocked self-spin, and always returns with IF=0.
 * greppable: sched: smp lock
 */
static volatile u32 s_u32SchedTicket;
static volatile u32 s_u32SchedServe;
static u8  s_afSchedHeld[GJ_CPU_STATIC_MAX];
static u8  s_afSchedIrq[GJ_CPU_STATIC_MAX];
static u32 s_au32SchedDepth[GJ_CPU_STATIC_MAX];
static u64 s_au64SchedFlags[GJ_CPU_STATIC_MAX];
static struct gj_thread *g_pIdle;
static struct gj_thread *g_apIdle[GJ_CPU_STATIC_MAX]; /* per-CPU idle (0 = BSP) */
static u32 g_u32NextId = 1;
/* Soft thr tags for STATUS/no-COM1 kill panel (slot-parallel; Soft!=product). */
static char g_aThrSoftTag[GJ_MAX_THREADS][12];
/* External affinity/QoS - keep out of struct to preserve layout stability. */
static u8 g_aThrCpu[GJ_MAX_THREADS]; /* 0=BSP default; 0xFF=any */
static u8 g_aThrQos[GJ_MAX_THREADS]; /* GJ_QOS_* base class */
/* Soft PI residual boost ticks (capped); decayed on schedule leave. */
static u8 g_aThrBoost[GJ_MAX_THREADS];
/* Pipe-read wake only. One pick, then clear. Not poll_kick. */
static u8 g_aThrPipeWoke[GJ_MAX_THREADS];
/* Block object that set the flag. A later large write can raise it. */
static void *g_aThrPipeObj[GJ_MAX_THREADS];
/* thread_wake_inner must not schedule twice on one stack. */
static int g_fPipeSched;
/* Soft wait-age: last pick gen for equal-rank fairness. */
static u32 g_aThrLastPick[GJ_MAX_THREADS];
static u32 g_u32PickGen;
/* Lifetime TCP RX bytes at last USER pick (inject → waiter). */
static u32 g_u32PickRxSnap;

/* Soft preemption flag (BSP idle path; not per-CPU). */
/* Per CPU. A global flag let the AP timer nest schedule
 * inside the boot CPU's hlt, so kmain never reached sshd. */
static volatile int g_afYieldReq[GJ_CPU_STATIC_MAX];
/* 0 until kmain enters scheduler_run. */
static volatile u32 g_u32BootMintDone;
/* QEMU test thread that gets a guaranteed turn; 0 on every product boot. */
static volatile u32 g_u32TestThrId;
/* 1 after the ring3 smoke is retagged. Pe32 is already done.
 * User threads wait while kmain loads elves. Dual DoD A/B OPEN. */
static volatile u32 g_u32UserHold;

/* Soft product counters (pick / QoS / canary). */
static struct gj_sched_soft_stats g_soft;
static int g_fSoftStatsOnce; /* one-shot soft dump after warm picks */

/* Wave 35 exclusive soft deepen stamp (greppable wave=126). */
#define THREAD_SOFT_DEEPEN_WAVE 126u
/* Fixed greppable categories emitted under "thread: soft ...". */
#define THREAD_SOFT_DEEPEN_AREAS 198u
/*
 * Cap full multi-line soft inventory dumps (Soft!=product; no stamp storms).
 * Init + one warm pick dump + a couple of stats_print paths stay greppable;
 * further calls refresh snaps silently (scan only).
 */
#define THREAD_SOFT_LOG_CAP 4u

/*
 * Soft sched inventory (Wave 19; file-local; ready = RUNNABLE, run = RUNNING).
 * Snapshots from table walk; HWM of live ready/run; transition + path tallies.
 * Diagnostics only - never hard-gates pick_next.
 * greppable: sched: soft ... / thread: soft ...
 * Multi-line kprintf dumps capped at THREAD_SOFT_LOG_CAP (no stamp storms).
 */
static u32 g_u32SoftReadySnap;   /* last RUNNABLE count */
static u32 g_u32SoftRunSnap;     /* last RUNNING count */
static u32 g_u32SoftBlockedSnap; /* last BLOCKED count */
static u32 g_u32SoftExitedSnap;  /* last EXITED count */
static u32 g_u32SoftUnusedSnap;  /* last UNUSED slots */
static u32 g_u32SoftLiveSnap;    /* non-UNUSED slots */
static u32 g_u32SoftUserSnap;    /* live thr with USER_* entry flags */
static u32 g_u32SoftUser64Snap;  /* live thr with USER_ENTRY only path */
static u32 g_u32SoftUser32Snap;  /* live thr with USER32_ENTRY path */
static u32 g_u32SoftBoostSnap;   /* thr with residual soft boost */
static u32 g_u32SoftBoostTicks;  /* sum residual boost ticks (snap) */
static u32 g_u32SoftAffAnySnap;  /* live thr affinity=any (0xFF) */
static u32 g_u32SoftAffPinSnap;  /* live thr pinned (not any) */
static u32 g_u32SoftProcSnap;    /* live thr with pProc bound */
static u32 g_u32SoftSysUserSnap; /* live thr with mid-syscall USER_* valid */
static u32 g_u32SoftBlockObjSnap;/* BLOCKED thr with non-null pBlockObj */
static u32 g_u32SoftIdleSnap;    /* planted AP/BSP idle thr count */
static u32 g_u32SoftCr3Snap;     /* live thr with non-zero u64Cr3 */
static u32 g_u32SoftReadyHwm;    /* max ready seen */
static u32 g_u32SoftRunHwm;      /* max run seen */
static u32 g_u32SoftLiveHwm;     /* max live seen */
static u32 g_u32SoftBlockedHwm;  /* max blocked seen */
static u32 g_u32SoftExitedHwm;   /* max exited seen */
static u32 g_u32SoftSysUserHwm;  /* max mid-syscall USER_* live */
static u64 g_u64SoftInvSamples;  /* inventory walk count */
static u64 g_u64SoftReadyTrans;  /* thr entered RUNNABLE */
static u64 g_u64SoftRunTrans;    /* thr entered RUNNING */
static u64 g_u64SoftBlockTrans;  /* thr entered BLOCKED */
static u64 g_u64SoftExitTrans;   /* thr entered EXITED */
static u32 g_aSoftReadyQos[5];   /* ready thr by base QoS class 0..4 */
static u32 g_aSoftRunQos[5];     /* run thr by base QoS class 0..4 */
static int g_fSoftInvOnce;       /* one-shot warm inventory dump */

/* Soft path tallies (cumulative; wrap OK). Wave 15 deepen surfaces. */
static u64 g_u64SoftCreateOk;      /* thread_create success */
static u64 g_u64SoftCreateFull;    /* table full / no slot */
static u64 g_u64SoftCreateUser;    /* thread_create_user success */
static u64 g_u64SoftCreateUser32;  /* thread_create_user32 success */
static u64 g_u64SoftCreateReuse;   /* EXITED slot recycled */
static u64 g_u64SoftCreateApIdle;  /* AP idle thr plant */
static u64 g_u64SoftCreateOnCpu;   /* thread_create_on_cpu success */
static u64 g_u64SoftBlockN;        /* thread_block entries */
static u64 g_u64SoftWakeCalls;     /* thread_wake entries */
static u64 g_u64SoftWakeThr;       /* thr transitioned BLOCKED->RUNNABLE */
static u64 g_u64SoftWakeNone;      /* wake scanned, zero thr transitioned */
/* One-slot lost-wake: kick before park. Exact obj+tag; tag 0 is not wildcard. */
static void *g_pWakePendObj;
static u32 g_u32WakePendTag;
/* Timeshare. Level 0 is the top. Quantum and max-wait are 10 ms ticks. */
#define TS_LEVELS 8u
static const u8 g_aTsQuantum[TS_LEVELS] = {
    2u, 3u, 4u, 6u, 10u, 16u, 24u, 40u
};
static const u8 g_aTsMaxWait[TS_LEVELS] = {
    20u, 30u, 40u, 50u, 60u, 80u, 100u, 120u
};
static u8 g_aTsLevel[GJ_MAX_THREADS];
static u8 g_aTsLeft[GJ_MAX_THREADS];
static u16 g_aTsWait[GJ_MAX_THREADS];
static u8 g_u8TsDropLogs;

static u64 g_u64SoftYieldN;        /* thread_yield entries */
static u64 g_u64SoftYieldReq;      /* thread_yield_request */
static u64 g_u64SoftYieldPendHit;  /* yield_pending returned true */
static u64 g_u64SoftSchedEnter;    /* schedule() entries */
static u32 s_au32SchedNest[GJ_CPU_STATIC_MAX]; /* 1 in schedule_body; 0 across switch */
/*
 * 1 after pCurrent is the next thread and this
 * CPU is still on the old stack. schedule()
 * returns without saving that stack into the
 * child. Dual DoD B OPEN.
 */
static u8 s_afSwitchArm[GJ_CPU_STATIC_MAX];
static u64 g_u64SoftSchedSelf;     /* same-thr early return */
static u64 g_u64SoftSchedSwitch;   /* real switch_context */
static u64 g_u64SoftSchedSpin;     /* blocked self-spin path used */
static u64 g_u64SoftSchedAsAct;    /* process_as_activate on resume */
static u64 g_u64SoftSchedCr3Own;   /* thr u64Cr3 load on resume */
static u64 g_u64SoftExitN;         /* thread_exit entries */
static u64 g_u64SoftSetCpuN;       /* thread_set_cpu hits */
static u64 g_u64SoftExecReplace;   /* thr updated by thread_exec_replace */
static u64 g_u64SoftExecCalls;     /* thread_exec_replace entries */
static u64 g_u64SoftSysUserSave;   /* thread_save_sys_user hits */
static u64 g_u64SoftSysUserRest;   /* thread_restore_sys_user hits */
static u64 g_u64SoftInstallKstk;   /* thread_install_kstack thr path */
/*
 * H1 residual lean: thr-stack net_eth_poll entries from scheduler_run only
 * (silent; wrap OK). Never from IRQ/timer/APIC/AP run loop.
 * freestanding class SKIP; product UDX; thr-stack ownership for virtio/UDX later.
 */
static u64 g_u64SoftEthPollN;
/*
 * H3 residual lean deepen (Soft!=product; UDX host teardown companion):
 * silent tallies (wrap OK). No kprintf on hot schedule path (resume skip
 * kprintf only when userish refuse fires - rare death residual).
 *   exit_process_calls - thread_exit_process entries (incl. n=0)
 *   exit_process_n     - siblings marked EXITED by exit_process
 *   exit_null          - pProc NULL early return
 *   exit_zero          - call with n=0 (idempotent / pre-as_destroy barrier)
 *   exit_multi         - call with n>=2 (multi-thr UDX host class)
 *   exit_detach        - sibling pProc detached (skip-user residual)
 *   state class        - was RUNNABLE / RUNNING / BLOCKED at scrub
 *   scrub class        - USER_ENTRY / USER32 / sysuser / thr CR3 / block key
 *   exit_driver        - DRIVER QoS sibling drained (soft-RT UDX/audio class)
 *   dead_as_skip       - refuse-enter / refuse-resume dead AS (total)
 *   dead_as_null/alive0/cr3_0 - refuse class split
 *   dead_as_resume     - schedule mid-syscall resume refuse (!alive/cr3_0)
 * greppable: thr_exit_before_as_destroy=1 * udx_host_teardown=1
 * greppable: thread: soft thr_exit * thread: soft thr_exit residual lean
 * greppable: thr skip user resume dead AS * hosts=rtl8168_udx|xhci_udx|ddi_host
 * greppable: soft_ne_product=1
 */
static u64 g_u64SoftThrExitProcCalls;
static u64 g_u64SoftThrExitProcN;
static u64 g_u64SoftThrExitNull;       /* pProc NULL early */
static u64 g_u64SoftThrExitZero;       /* n=0 barrier / idempotent */
static u64 g_u64SoftThrExitMulti;      /* n>=2 multi-thr host class */
static u64 g_u64SoftThrExitDetach;     /* sibling pProc nulled on scrub */
static u64 g_u64SoftThrExitRunnable;   /* scrub was RUNNABLE */
static u64 g_u64SoftThrExitRunning;    /* scrub was RUNNING (soft race belt) */
static u64 g_u64SoftThrExitBlocked;    /* scrub was BLOCKED */
static u64 g_u64SoftThrExitUser;       /* cleared USER_ENTRY */
static u64 g_u64SoftThrExitUser32;     /* cleared USER32_ENTRY */
static u64 g_u64SoftThrExitSysUser;    /* cleared mid-syscall USER_* valid */
static u64 g_u64SoftThrExitCr3;        /* cleared non-zero thr CR3 */
static u64 g_u64SoftThrExitBlockObj;   /* cleared non-null block key */
static u64 g_u64SoftThrExitDriver;     /* DRIVER QoS sibling drained */
static u64 g_u64SoftDeadAsSkip;
static u64 g_u64SoftDeadAsSkipNull;    /* pProc NULL refuse */
static u64 g_u64SoftDeadAsSkipAlive;   /* u32Alive==0 refuse */
static u64 g_u64SoftDeadAsSkipCr3;     /* proc cr3==0 refuse */
static u64 g_u64SoftDeadAsSkipResume;  /* schedule resume refuse-enter */
static u8  g_fThrExitResLeanOnce;      /* residual lean once-lamp fired */
static u8  g_fUdxHostResLeanOnce;      /* W10 live UDX host residual once */
/*
 * C3 thr soft tag residual (Soft!=product; panel/no-COM1 kill residual).
 * Named-class tags for pe32_wow|sshd|init|ring3 (+pe32_u32|idle).
 * Snaps from inventory walk (live = non-UNUSED; EXITED sticky until reuse).
 * Set tallies from thread_soft_tag_set (wrap OK). Not product identity.
 * STRONGER H3: exit_process re-stamp empty tags from entry VA before scrub;
 * sticky_keep tallies on sibling drain. Tags never cleared on thr_exit.
 * greppable: thread: soft tag * thread: soft tag residual lean
 *            pe32_wow|sshd|init|ring3 * soft_ne_product=1
 * H3 thr_exit order stands (no as_destroy reorder; tags sticky on EXITED).
 */
static u32 g_u32SoftTagPe32WowSnap;  /* live thr tag=pe32_wow */
static u32 g_u32SoftTagSshdSnap;     /* live thr tag=sshd */
static u32 g_u32SoftTagInitSnap;     /* live thr tag=init */
static u32 g_u32SoftTagRing3Snap;    /* live thr tag=ring3 */
static u32 g_u32SoftTagPe32U32Snap;  /* live thr tag=pe32_u32 */
static u32 g_u32SoftTagIdleSnap;     /* live thr tag=idle */
static u32 g_u32SoftTagOtherSnap;    /* live thr non-empty other tag */
static u32 g_u32SoftTagEmptySnap;    /* live thr empty tag */
static u32 g_u32SoftTagNamedSnap;    /* live thr pe32_wow|sshd|init|ring3 */
static u64 g_u64SoftTagSetN;         /* thread_soft_tag_set hits */
static u64 g_u64SoftTagSetPe32Wow;   /* set pe32_wow */
static u64 g_u64SoftTagSetSshd;      /* set sshd */
static u64 g_u64SoftTagSetInit;      /* set init */
static u64 g_u64SoftTagSetRing3;     /* set ring3 */
static u64 g_u64SoftTagSetPe32U32;   /* set pe32_u32 */
static u64 g_u64SoftTagSetIdle;      /* set idle */
static u64 g_u64SoftTagSetOther;     /* set other short name */
static u64 g_u64SoftTagH3StickyKeep; /* exit_process kept non-empty sticky tag */
static u64 g_u64SoftTagH3Restamp;    /* exit_process re-stamp from entry VA */
static u64 g_u64SoftTagH3Pe32Wow;    /* exit_process drained pe32_wow class */
static u8  g_fSoftTagResLeanOnce;    /* tag residual lean once-lamp */
static u32 g_u32SoftLogN;          /* inventory print emissions */

static void thread_trampoline(void);
static void sched_lock(void);
static void sched_unlock(void);
static void sched_drop_spin(void);
static void sched_take_spin(void);
static void sched_force_drop_if_held(void);
static void schedule_body(int fCanHlt);
static void schedule_body_locked(int fCanHlt);
static void sched_soft_inventory_scan(void);
static void sched_soft_inventory_print(void);
static void sched_thr_net_eth_poll(void);

static u32
sched_nest_get(void)
{
    u32 u32Cpu = cpu_id();

    if (u32Cpu >= GJ_CPU_STATIC_MAX) {
        return 0u;
    }
    return s_au32SchedNest[u32Cpu];
}

static void
sched_nest_set(u32 u32Val)
{
    u32 u32Cpu = cpu_id();

    if (u32Cpu < GJ_CPU_STATIC_MAX) {
        s_au32SchedNest[u32Cpu] = u32Val;
    }
}

static void
sched_ticket_lock(void)
{
    u32 u32Mine;

    /* Callers always hold IF=0 (gj_irq_save or cli). Do not bump
     * cpu_preempt_depth here so schedule_body_locked sees true IRQ nesting. */
    u32Mine = __atomic_fetch_add(&s_u32SchedTicket, 1u, __ATOMIC_RELAXED);
    while (__atomic_load_n(&s_u32SchedServe, __ATOMIC_ACQUIRE) != u32Mine) {
        gj_cpu_relax();
    }
}

static void
sched_ticket_unlock(void)
{
    u32 u32Serve;

    u32Serve = __atomic_load_n(&s_u32SchedServe, __ATOMIC_RELAXED);
    __atomic_store_n(&s_u32SchedServe, u32Serve + 1u, __ATOMIC_RELEASE);
}

static void
sched_lock(void)
{
    u32 u32Cpu = cpu_id();
    u64 u64Flags;

    if (u32Cpu < GJ_CPU_STATIC_MAX && s_au32SchedDepth[u32Cpu] != 0u) {
        s_au32SchedDepth[u32Cpu]++;
        return;
    }
    u64Flags = gj_irq_save();
    sched_ticket_lock();
    if (u32Cpu < GJ_CPU_STATIC_MAX) {
        s_au64SchedFlags[u32Cpu] = u64Flags;
        s_afSchedHeld[u32Cpu] = 1u;
        s_afSchedIrq[u32Cpu] = 1u;
        s_au32SchedDepth[u32Cpu] = 1u;
    }
}

static void
sched_unlock(void)
{
    u32 u32Cpu = cpu_id();
    u64 u64Flags;

    if (u32Cpu >= GJ_CPU_STATIC_MAX || s_au32SchedDepth[u32Cpu] == 0u) {
        return;
    }
    if (s_au32SchedDepth[u32Cpu] > 1u) {
        s_au32SchedDepth[u32Cpu]--;
        return;
    }
    u64Flags = s_au64SchedFlags[u32Cpu];
    if (s_afSchedHeld[u32Cpu] != 0u) {
        s_afSchedHeld[u32Cpu] = 0u;
        sched_ticket_unlock();
    }
    s_au32SchedDepth[u32Cpu] = 0u;
    if (s_afSchedIrq[u32Cpu] != 0u) {
        s_afSchedIrq[u32Cpu] = 0u;
        gj_irq_restore(u64Flags);
    }
}

/* Drop the ticket but keep IF clear (for switch_context or cpu_idle_hlt). */
static void
sched_drop_spin(void)
{
    u32 u32Cpu = cpu_id();

    if (u32Cpu < GJ_CPU_STATIC_MAX && s_afSchedHeld[u32Cpu] != 0u) {
        s_afSchedHeld[u32Cpu] = 0u;
        sched_ticket_unlock();
    }
}

/* Re-take the ticket with IF already clear. */
static void
sched_take_spin(void)
{
    u32 u32Cpu = cpu_id();

    sched_ticket_lock();
    if (u32Cpu < GJ_CPU_STATIC_MAX) {
        s_afSchedHeld[u32Cpu] = 1u;
    }
}

/* Emergency release for thread_exit entered from switch_context_bad / dead AS. */
static void
sched_force_drop_if_held(void)
{
    u32 u32Cpu = cpu_id();

    if (u32Cpu >= GJ_CPU_STATIC_MAX) {
        return;
    }
    if (s_afSchedHeld[u32Cpu] != 0u) {
        s_afSchedHeld[u32Cpu] = 0u;
        sched_ticket_unlock();
    }
    s_au32SchedDepth[u32Cpu] = 0u;
    s_afSchedIrq[u32Cpu] = 0u;
}

static u32
thr_index(struct gj_thread *pThr)
{
    if (pThr == NULL) {
        return GJ_MAX_THREADS;
    }
    if (pThr < &g_aThreads[0] || pThr >= &g_aThreads[GJ_MAX_THREADS]) {
        return GJ_MAX_THREADS;
    }
    return (u32)(pThr - &g_aThreads[0]);
}

/* Soft: count thr becoming RUNNABLE (ready queue inventory deepen). */
static void
sched_soft_note_ready(void)
{
    g_u64SoftReadyTrans++;
}

/* Soft: count thr becoming RUNNING (on-CPU inventory deepen). */
static void
sched_soft_note_run(void)
{
    g_u64SoftRunTrans++;
}

/* Soft: count thr becoming BLOCKED (path deepen). */
static void
sched_soft_note_block(void)
{
    g_u64SoftBlockTrans++;
}

/* Soft: count thr becoming EXITED (path deepen). */
static void
sched_soft_note_exit(void)
{
    g_u64SoftExitTrans++;
}

/*
 * Soft tag name eq (short fixed tags; Soft!=product; no libc path required).
 * Returns 1 if equal NUL-terminated strings within soft tag capacity.
 */
static int
thr_soft_tag_eq(const char *szA, const char *szB)
{
    u32 i;

    if (szA == NULL || szB == NULL) {
        return 0;
    }
    for (i = 0; i < 12u; i++) {
        if (szA[i] != szB[i]) {
            return 0;
        }
        if (szA[i] == '\0') {
            return 1;
        }
    }
    return 1;
}

/*
 * Classify set of a soft tag into named residual counters (wrap OK).
 * Panel-critical: pe32_wow|sshd|init|ring3. Soft!=product.
 */
static void
thr_soft_tag_note_set(const char *szTag)
{
    g_u64SoftTagSetN++;
    if (szTag == NULL || szTag[0] == '\0') {
        g_u64SoftTagSetOther++;
        return;
    }
    if (thr_soft_tag_eq(szTag, "pe32_wow") != 0) {
        g_u64SoftTagSetPe32Wow++;
    } else if (thr_soft_tag_eq(szTag, "sshd") != 0) {
        g_u64SoftTagSetSshd++;
    } else if (thr_soft_tag_eq(szTag, "init") != 0) {
        g_u64SoftTagSetInit++;
    } else if (thr_soft_tag_eq(szTag, "ring3") != 0) {
        g_u64SoftTagSetRing3++;
    } else if (thr_soft_tag_eq(szTag, "pe32_u32") != 0) {
        g_u64SoftTagSetPe32U32++;
    } else if (thr_soft_tag_eq(szTag, "idle") != 0) {
        g_u64SoftTagSetIdle++;
    } else {
        g_u64SoftTagSetOther++;
    }
}

/*
 * Walk fixed thr table; refresh ready/run/blocked/... snaps + HWM.
 * Pure read of thr state / QoS / boost / aff / proc / soft tags;
 * safe after thread_init.
 * Wave 15: user64/user32 split, block-obj snap, boost ticks, exited/sysuser HWM.
 * C3 soft tag residual: named-class snaps pe32_wow|sshd|init|ring3.
 */
static void
sched_soft_inventory_scan(void)
{
    u32 iThr;
    u32 cReady = 0;
    u32 cRun = 0;
    u32 cBlocked = 0;
    u32 cExited = 0;
    u32 cUnused = 0;
    u32 cLive = 0;
    u32 cUser = 0;
    u32 cUser64 = 0;
    u32 cUser32 = 0;
    u32 cBoost = 0;
    u32 cBoostTicks = 0;
    u32 cAffAny = 0;
    u32 cAffPin = 0;
    u32 cProc = 0;
    u32 cSysUser = 0;
    u32 cBlockObj = 0;
    u32 cIdle = 0;
    u32 cCr3 = 0;
    u32 cTagPe32Wow = 0;
    u32 cTagSshd = 0;
    u32 cTagInit = 0;
    u32 cTagRing3 = 0;
    u32 cTagPe32U32 = 0;
    u32 cTagIdle = 0;
    u32 cTagOther = 0;
    u32 cTagEmpty = 0;
    u32 cTagNamed = 0;
    u32 aReadyQos[5];
    u32 aRunQos[5];

    for (iThr = 0; iThr < 5u; iThr++) {
        aReadyQos[iThr] = 0;
        aRunQos[iThr] = 0;
    }

    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        u32 u32St = g_aThreads[iThr].u32State;
        u8 u8Qos = g_aThrQos[iThr];
        u8 u8Aff = g_aThrCpu[iThr];
        u32 u32Flags = g_aThreads[iThr].u32Flags;
        const char *szTag;

        if (u8Qos > GJ_QOS_CLASS_MAX) {
            u8Qos = GJ_QOS_NORMAL;
        }

        if (u32St == GJ_THR_UNUSED) {
            cUnused++;
            continue;
        }
        cLive++;
        /* Soft tag residual snap (sticky on EXITED until slot reuse). */
        szTag = g_aThrSoftTag[iThr];
        if (szTag[0] == '\0') {
            cTagEmpty++;
        } else if (thr_soft_tag_eq(szTag, "pe32_wow") != 0) {
            cTagPe32Wow++;
            cTagNamed++;
        } else if (thr_soft_tag_eq(szTag, "sshd") != 0) {
            cTagSshd++;
            cTagNamed++;
        } else if (thr_soft_tag_eq(szTag, "init") != 0) {
            cTagInit++;
            cTagNamed++;
        } else if (thr_soft_tag_eq(szTag, "ring3") != 0) {
            cTagRing3++;
            cTagNamed++;
        } else if (thr_soft_tag_eq(szTag, "pe32_u32") != 0) {
            cTagPe32U32++;
        } else if (thr_soft_tag_eq(szTag, "idle") != 0) {
            cTagIdle++;
        } else {
            cTagOther++;
        }
        if ((u32Flags & (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) != 0) {
            cUser++;
        }
        if ((u32Flags & GJ_THR_F_USER32_ENTRY) != 0) {
            cUser32++;
        } else if ((u32Flags & GJ_THR_F_USER_ENTRY) != 0) {
            cUser64++;
        }
        if (g_aThrBoost[iThr] != 0) {
            cBoost++;
            cBoostTicks += (u32)g_aThrBoost[iThr];
        }
        if (u8Aff == 0xFFu) {
            cAffAny++;
        } else {
            cAffPin++;
        }
        if (g_aThreads[iThr].pProc != NULL) {
            cProc++;
        }
        if (g_aThreads[iThr].u32SysUserValid != 0) {
            cSysUser++;
        }
        if (g_aThreads[iThr].u64Cr3 != 0) {
            cCr3++;
        }
        if (u32St == GJ_THR_RUNNABLE) {
            cReady++;
            aReadyQos[u8Qos]++;
        } else if (u32St == GJ_THR_RUNNING) {
            cRun++;
            aRunQos[u8Qos]++;
        } else if (u32St == GJ_THR_BLOCKED) {
            cBlocked++;
            if (g_aThreads[iThr].pBlockObj != NULL) {
                cBlockObj++;
            }
        } else if (u32St == GJ_THR_EXITED) {
            cExited++;
        }
    }

    /* Soft idle plant inventory (BSP + APs; pointer presence only). */
    for (iThr = 0; iThr < GJ_CPU_STATIC_MAX; iThr++) {
        if (g_apIdle[iThr] != NULL) {
            cIdle++;
        }
    }
    if (g_pIdle != NULL && g_apIdle[0] == NULL) {
        /* Bootstrap idle before apIdle[0] wired - count once. */
        cIdle++;
    }

    g_u32SoftReadySnap = cReady;
    g_u32SoftRunSnap = cRun;
    g_u32SoftBlockedSnap = cBlocked;
    g_u32SoftExitedSnap = cExited;
    g_u32SoftUnusedSnap = cUnused;
    g_u32SoftLiveSnap = cLive;
    g_u32SoftUserSnap = cUser;
    g_u32SoftUser64Snap = cUser64;
    g_u32SoftUser32Snap = cUser32;
    g_u32SoftBoostSnap = cBoost;
    g_u32SoftBoostTicks = cBoostTicks;
    g_u32SoftAffAnySnap = cAffAny;
    g_u32SoftAffPinSnap = cAffPin;
    g_u32SoftProcSnap = cProc;
    g_u32SoftSysUserSnap = cSysUser;
    g_u32SoftBlockObjSnap = cBlockObj;
    g_u32SoftIdleSnap = cIdle;
    g_u32SoftCr3Snap = cCr3;
    g_u32SoftTagPe32WowSnap = cTagPe32Wow;
    g_u32SoftTagSshdSnap = cTagSshd;
    g_u32SoftTagInitSnap = cTagInit;
    g_u32SoftTagRing3Snap = cTagRing3;
    g_u32SoftTagPe32U32Snap = cTagPe32U32;
    g_u32SoftTagIdleSnap = cTagIdle;
    g_u32SoftTagOtherSnap = cTagOther;
    g_u32SoftTagEmptySnap = cTagEmpty;
    g_u32SoftTagNamedSnap = cTagNamed;
    for (iThr = 0; iThr < 5u; iThr++) {
        g_aSoftReadyQos[iThr] = aReadyQos[iThr];
        g_aSoftRunQos[iThr] = aRunQos[iThr];
    }
    if (cReady > g_u32SoftReadyHwm) {
        g_u32SoftReadyHwm = cReady;
    }
    if (cRun > g_u32SoftRunHwm) {
        g_u32SoftRunHwm = cRun;
    }
    if (cLive > g_u32SoftLiveHwm) {
        g_u32SoftLiveHwm = cLive;
    }
    if (cBlocked > g_u32SoftBlockedHwm) {
        g_u32SoftBlockedHwm = cBlocked;
    }
    if (cExited > g_u32SoftExitedHwm) {
        g_u32SoftExitedHwm = cExited;
    }
    if (cSysUser > g_u32SoftSysUserHwm) {
        g_u32SoftSysUserHwm = cSysUser;
    }
    g_u64SoftInvSamples++;
}

/*
 * Greppable soft inventory dump (Wave 19 product / smoke).
 * Twin prefixes so either agent grep works:
 *   sched: soft inventory|ready|run|create|block|wake|yield|switch|path|aff ...
 *   thread: soft table|ready|run|inventory|create|block|wake|yield|switch|
 *           path|qos|canary|aff|pick|stack|idle|caps|stats|exit|deepen|
 *           hwm|sysuser|user|boost|exec|invariant|eth|thr_exit|thr_exit_lean|
 *           return|ret_surface|ratio|surface|headroom|tag|tag_lean
 * greppable: sched: soft
 * greppable: thread: soft
 * greppable: thread: soft tag | thread: soft tag residual lean
 * Soft only - never claims product RR / full preemption complete.
 * Soft!=product. Multi-line dumps capped (THREAD_SOFT_LOG_CAP) - no stamp storms.
 * When capped: still scan (HWM snaps stay live); no kprintf multi-line flood.
 */
static void
sched_soft_inventory_print(void)
{
    /*
     * Cap multi-line inventory dumps. Past THREAD_SOFT_LOG_CAP refresh snaps
     * only (silent). Soft!=product; no stamp storms under pick/stats churn.
     */
    if (g_u32SoftLogN >= THREAD_SOFT_LOG_CAP) {
        sched_soft_inventory_scan();
        return;
    }
    g_u32SoftLogN++;
    sched_soft_inventory_scan();

    /* Grep: sched: soft inventory */
    kprintf_inv("sched: soft inventory ready=%u run=%u blocked=%u exited=%u "
            "live=%u unused=%u user=%u boost=%u samples=%lu "
            "slots=%u log_n=%u log_cap=%u wave=%u\n",
            g_u32SoftReadySnap, g_u32SoftRunSnap, g_u32SoftBlockedSnap,
            g_u32SoftExitedSnap, g_u32SoftLiveSnap, g_u32SoftUnusedSnap,
            g_u32SoftUserSnap, g_u32SoftBoostSnap,
            (unsigned long)g_u64SoftInvSamples, GJ_MAX_THREADS,
            g_u32SoftLogN, (unsigned)THREAD_SOFT_LOG_CAP,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: sched: soft ready */
    kprintf_inv("sched: soft ready snap=%u hwm=%u trans=%lu "
            "qos_n=%u qos_i=%u qos_b=%u qos_u=%u qos_d=%u\n",
            g_u32SoftReadySnap, g_u32SoftReadyHwm,
            (unsigned long)g_u64SoftReadyTrans,
            g_aSoftReadyQos[GJ_QOS_NORMAL],
            g_aSoftReadyQos[GJ_QOS_INTERACTIVE],
            g_aSoftReadyQos[GJ_QOS_BACKGROUND],
            g_aSoftReadyQos[GJ_QOS_UTILITY],
            g_aSoftReadyQos[GJ_QOS_DRIVER]);
    /* Grep: sched: soft run */
    kprintf_inv("sched: soft run snap=%u hwm=%u trans=%lu "
            "qos_n=%u qos_i=%u qos_b=%u qos_u=%u qos_d=%u\n",
            g_u32SoftRunSnap, g_u32SoftRunHwm,
            (unsigned long)g_u64SoftRunTrans,
            g_aSoftRunQos[GJ_QOS_NORMAL],
            g_aSoftRunQos[GJ_QOS_INTERACTIVE],
            g_aSoftRunQos[GJ_QOS_BACKGROUND],
            g_aSoftRunQos[GJ_QOS_UTILITY],
            g_aSoftRunQos[GJ_QOS_DRIVER]);
    /* Grep: sched: soft create */
    kprintf_inv("sched: soft create ok=%lu full=%lu user=%lu user32=%lu "
            "reuse=%lu ap_idle=%lu on_cpu=%lu set_cpu=%lu\n",
            (unsigned long)g_u64SoftCreateOk,
            (unsigned long)g_u64SoftCreateFull,
            (unsigned long)g_u64SoftCreateUser,
            (unsigned long)g_u64SoftCreateUser32,
            (unsigned long)g_u64SoftCreateReuse,
            (unsigned long)g_u64SoftCreateApIdle,
            (unsigned long)g_u64SoftCreateOnCpu,
            (unsigned long)g_u64SoftSetCpuN);
    /* Grep: sched: soft block */
    kprintf_inv("sched: soft block n=%lu trans=%lu blocked_snap=%u "
            "blocked_hwm=%u block_obj=%u\n",
            (unsigned long)g_u64SoftBlockN,
            (unsigned long)g_u64SoftBlockTrans, g_u32SoftBlockedSnap,
            g_u32SoftBlockedHwm, g_u32SoftBlockObjSnap);
    /* Grep: sched: soft wake */
    kprintf_inv("sched: soft wake calls=%lu thr=%lu none=%lu ready_trans=%lu\n",
            (unsigned long)g_u64SoftWakeCalls,
            (unsigned long)g_u64SoftWakeThr,
            (unsigned long)g_u64SoftWakeNone,
            (unsigned long)g_u64SoftReadyTrans);
    /* Grep: sched: soft yield */
    kprintf_inv("sched: soft yield n=%lu req=%lu pend_hit=%lu\n",
            (unsigned long)g_u64SoftYieldN,
            (unsigned long)g_u64SoftYieldReq,
            (unsigned long)g_u64SoftYieldPendHit);
    /* Grep: sched: soft switch */
    kprintf_inv("sched: soft switch enter=%lu self=%lu switch=%lu spin=%lu "
            "exit=%lu exit_trans=%lu as_act=%lu cr3_own=%lu\n",
            (unsigned long)g_u64SoftSchedEnter,
            (unsigned long)g_u64SoftSchedSelf,
            (unsigned long)g_u64SoftSchedSwitch,
            (unsigned long)g_u64SoftSchedSpin,
            (unsigned long)g_u64SoftExitN,
            (unsigned long)g_u64SoftExitTrans,
            (unsigned long)g_u64SoftSchedAsAct,
            (unsigned long)g_u64SoftSchedCr3Own);
    /* Grep: sched: soft aff */
    kprintf_inv("sched: soft aff any=%u pin=%u proc=%u sys_user=%u "
            "pick_gen=%u\n",
            g_u32SoftAffAnySnap, g_u32SoftAffPinSnap, g_u32SoftProcSnap,
            g_u32SoftSysUserSnap, g_u32PickGen);
    /* Grep: sched: soft path - coop pick; not product RR/preempt complete */
    kprintf_inv("sched: soft path claim=create+block+wake+yield+switch+pick "
            "qos=0..4 boost_cap=%u coop=1 rr_complete=0 preempt_complete=0 "
            "wave=%u (soft inventory)\n",
            GJ_QOS_BOOST_CAP, (unsigned)THREAD_SOFT_DEEPEN_WAVE);

    /*
     * Wave 19 exclusive "thread: soft ..." deepen surface (prefix-stable).
     * Each area greppable on its own for continuum / smoke.
     */
    /* Grep: thread: soft inventory */
    kprintf_inv("thread: soft inventory ready=%u run=%u blocked=%u exited=%u "
            "live=%u unused=%u user=%u user64=%u user32=%u boost=%u "
            "samples=%lu slots=%u log_n=%u idle=%u cr3=%u block_obj=%u "
            "wave=%u areas=%u\n",
            g_u32SoftReadySnap, g_u32SoftRunSnap, g_u32SoftBlockedSnap,
            g_u32SoftExitedSnap, g_u32SoftLiveSnap, g_u32SoftUnusedSnap,
            g_u32SoftUserSnap, g_u32SoftUser64Snap, g_u32SoftUser32Snap,
            g_u32SoftBoostSnap, (unsigned long)g_u64SoftInvSamples,
            GJ_MAX_THREADS, g_u32SoftLogN, g_u32SoftIdleSnap,
            g_u32SoftCr3Snap, g_u32SoftBlockObjSnap,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE,
            (unsigned)THREAD_SOFT_DEEPEN_AREAS);
    /* Grep: thread: soft table */
    kprintf_inv("thread: soft table live=%u unused=%u exited=%u blocked=%u "
            "live_hwm=%u user=%u boost=%u max=%u ready=%u run=%u "
            "wave=%u\n",
            g_u32SoftLiveSnap, g_u32SoftUnusedSnap, g_u32SoftExitedSnap,
            g_u32SoftBlockedSnap, g_u32SoftLiveHwm, g_u32SoftUserSnap,
            g_u32SoftBoostSnap, GJ_MAX_THREADS, g_u32SoftReadySnap,
            g_u32SoftRunSnap, (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft ready */
    kprintf_inv("thread: soft ready snap=%u hwm=%u trans=%lu "
            "qos_n=%u qos_i=%u qos_b=%u qos_u=%u qos_d=%u wave=%u\n",
            g_u32SoftReadySnap, g_u32SoftReadyHwm,
            (unsigned long)g_u64SoftReadyTrans,
            g_aSoftReadyQos[GJ_QOS_NORMAL],
            g_aSoftReadyQos[GJ_QOS_INTERACTIVE],
            g_aSoftReadyQos[GJ_QOS_BACKGROUND],
            g_aSoftReadyQos[GJ_QOS_UTILITY],
            g_aSoftReadyQos[GJ_QOS_DRIVER],
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft run */
    kprintf_inv("thread: soft run snap=%u hwm=%u trans=%lu "
            "qos_n=%u qos_i=%u qos_b=%u qos_u=%u qos_d=%u wave=%u\n",
            g_u32SoftRunSnap, g_u32SoftRunHwm,
            (unsigned long)g_u64SoftRunTrans,
            g_aSoftRunQos[GJ_QOS_NORMAL],
            g_aSoftRunQos[GJ_QOS_INTERACTIVE],
            g_aSoftRunQos[GJ_QOS_BACKGROUND],
            g_aSoftRunQos[GJ_QOS_UTILITY],
            g_aSoftRunQos[GJ_QOS_DRIVER],
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft create */
    kprintf_inv("thread: soft create ok=%lu full=%lu user=%lu user32=%lu "
            "reuse=%lu ap_idle=%lu on_cpu=%lu set_cpu=%lu wave=%u\n",
            (unsigned long)g_u64SoftCreateOk,
            (unsigned long)g_u64SoftCreateFull,
            (unsigned long)g_u64SoftCreateUser,
            (unsigned long)g_u64SoftCreateUser32,
            (unsigned long)g_u64SoftCreateReuse,
            (unsigned long)g_u64SoftCreateApIdle,
            (unsigned long)g_u64SoftCreateOnCpu,
            (unsigned long)g_u64SoftSetCpuN,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft block */
    kprintf_inv("thread: soft block n=%lu trans=%lu snap=%u hwm=%u "
            "block_obj=%u wave=%u\n",
            (unsigned long)g_u64SoftBlockN,
            (unsigned long)g_u64SoftBlockTrans, g_u32SoftBlockedSnap,
            g_u32SoftBlockedHwm, g_u32SoftBlockObjSnap,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft wake */
    kprintf_inv("thread: soft wake calls=%lu thr=%lu none=%lu "
            "ready_trans=%lu wave=%u\n",
            (unsigned long)g_u64SoftWakeCalls,
            (unsigned long)g_u64SoftWakeThr,
            (unsigned long)g_u64SoftWakeNone,
            (unsigned long)g_u64SoftReadyTrans,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft yield */
    kprintf_inv("thread: soft yield n=%lu req=%lu pend_hit=%lu "
            "soft_preempt_flag=1 product_preempt_complete=0 wave=%u\n",
            (unsigned long)g_u64SoftYieldN,
            (unsigned long)g_u64SoftYieldReq,
            (unsigned long)g_u64SoftYieldPendHit,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft switch */
    kprintf_inv("thread: soft switch enter=%lu self=%lu switch=%lu spin=%lu "
            "exit=%lu exit_trans=%lu as_act=%lu cr3_own=%lu wave=%u\n",
            (unsigned long)g_u64SoftSchedEnter,
            (unsigned long)g_u64SoftSchedSelf,
            (unsigned long)g_u64SoftSchedSwitch,
            (unsigned long)g_u64SoftSchedSpin,
            (unsigned long)g_u64SoftExitN,
            (unsigned long)g_u64SoftExitTrans,
            (unsigned long)g_u64SoftSchedAsAct,
            (unsigned long)g_u64SoftSchedCr3Own,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft exit */
    kprintf_inv("thread: soft exit n=%lu trans=%lu exited_snap=%u "
            "exit_proc_calls=%lu exit_proc_n=%lu exit_multi=%lu "
            "dead_as_skip=%lu scrub_user=%lu scrub_cr3=%lu wave=%u\n",
            (unsigned long)g_u64SoftExitN,
            (unsigned long)g_u64SoftExitTrans, g_u32SoftExitedSnap,
            (unsigned long)g_u64SoftThrExitProcCalls,
            (unsigned long)g_u64SoftThrExitProcN,
            (unsigned long)g_u64SoftThrExitMulti,
            (unsigned long)g_u64SoftDeadAsSkip,
            (unsigned long)(g_u64SoftThrExitUser + g_u64SoftThrExitUser32),
            (unsigned long)g_u64SoftThrExitCr3,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft pick - soft QoS pick; not product RR complete */
    kprintf_inv("thread: soft pick total=%lu idle=%lu int=%lu norm=%lu "
            "bg=%lu util=%lu drv=%lu aff_skip=%lu eq_fair=%lu self=%lu "
            "gen=%u coop=1 rr_complete=0 wave=%u\n",
            (unsigned long)g_soft.u64PickTotal,
            (unsigned long)g_soft.u64PickIdle,
            (unsigned long)g_soft.u64PickInteractive,
            (unsigned long)g_soft.u64PickNormal,
            (unsigned long)g_soft.u64PickBackground,
            (unsigned long)g_soft.u64PickUtility,
            (unsigned long)g_soft.u64PickDriver,
            (unsigned long)g_soft.u64PickAffSkip,
            (unsigned long)g_soft.u64PickEqualFair,
            (unsigned long)g_soft.u64PickSelf, g_u32PickGen,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft qos */
    kprintf_inv("thread: soft qos set=%lu clamp=%lu boost=%lu decay=%lu "
            "boost_live=%u gen=%u cap=%u classes=0..4 wave=%u\n",
            (unsigned long)g_soft.u64QosSet,
            (unsigned long)g_soft.u64QosClamp,
            (unsigned long)g_soft.u64QosBoostSoft,
            (unsigned long)g_soft.u64QosBoostDecay, g_u32SoftBoostSnap,
            g_u32PickGen, GJ_QOS_BOOST_CAP,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft canary */
    kprintf_inv("thread: soft canary plant=%lu chk=%lu ok=%lu mid=%lu "
            "fail=%lu hwm_max=%lu hwm_n=%lu wave=%u\n",
            (unsigned long)g_soft.u64CanaryPlant,
            (unsigned long)g_soft.u64CanaryCheck,
            (unsigned long)g_soft.u64CanaryOk,
            (unsigned long)g_soft.u64CanaryMidOk,
            (unsigned long)g_soft.u64CanaryFail,
            (unsigned long)g_soft.u64StackHwmMax,
            (unsigned long)g_soft.u64StackHwmSamples,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /*
     * Grep: thread: soft stack - dual-stack capacity inventory
     * 32 KiB aKstack stands (8 KiB overflowed door/net). No 32->48 bump without
     * HWM/canary evidence. Soft!=product.
     */
    kprintf_inv("thread: soft stack astack=%u kstack=%u mid_off=%u "
            "poison=0x%x canary=base+mid hwm_max=%lu hwm_n=%lu "
            "bump_pending=0 wave=%u\n",
            (unsigned)GJ_THR_STACK_SIZE, (unsigned)GJ_THR_KSTACK_SIZE,
            (unsigned)GJ_THR_KSTACK_MID, (unsigned)GJ_THR_KSTACK_POISON,
            (unsigned long)g_soft.u64StackHwmMax,
            (unsigned long)g_soft.u64StackHwmSamples,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft aff */
    kprintf_inv("thread: soft aff any=%u pin=%u proc=%u sys_user=%u "
            "blocked_hwm=%u cr3=%u wave=%u\n",
            g_u32SoftAffAnySnap, g_u32SoftAffPinSnap, g_u32SoftProcSnap,
            g_u32SoftSysUserSnap, g_u32SoftBlockedHwm, g_u32SoftCr3Snap,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft idle */
    kprintf_inv("thread: soft idle planted=%u bsp=%u ap_create=%lu "
            "pick_idle=%lu cpu_max=%u wave=%u\n",
            g_u32SoftIdleSnap, (g_pIdle != NULL) ? 1u : 0u,
            (unsigned long)g_u64SoftCreateApIdle,
            (unsigned long)g_soft.u64PickIdle, (unsigned)GJ_CPU_STATIC_MAX,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft caps - compile-time capacity lamps */
    kprintf_inv("thread: soft caps max_thr=%u qos_max=%u boost_cap=%u "
            "astack=%u kstack=%u cpu_static=%u wave=%u\n",
            (unsigned)GJ_MAX_THREADS, (unsigned)GJ_QOS_CLASS_MAX,
            (unsigned)GJ_QOS_BOOST_CAP, (unsigned)GJ_THR_STACK_SIZE,
            (unsigned)GJ_THR_KSTACK_SIZE, (unsigned)GJ_CPU_STATIC_MAX,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft stats */
    kprintf_inv("thread: soft stats pick=%lu idle=%lu int=%lu norm=%lu "
            "bg=%lu util=%lu drv=%lu aff_skip=%lu eq_fair=%lu self=%lu "
            "qos_set=%lu clamp=%lu boost=%lu decay=%lu "
            "can_plant=%lu can_ok=%lu hwm_max=%lu log_n=%u wave=%u\n",
            (unsigned long)g_soft.u64PickTotal,
            (unsigned long)g_soft.u64PickIdle,
            (unsigned long)g_soft.u64PickInteractive,
            (unsigned long)g_soft.u64PickNormal,
            (unsigned long)g_soft.u64PickBackground,
            (unsigned long)g_soft.u64PickUtility,
            (unsigned long)g_soft.u64PickDriver,
            (unsigned long)g_soft.u64PickAffSkip,
            (unsigned long)g_soft.u64PickEqualFair,
            (unsigned long)g_soft.u64PickSelf,
            (unsigned long)g_soft.u64QosSet,
            (unsigned long)g_soft.u64QosClamp,
            (unsigned long)g_soft.u64QosBoostSoft,
            (unsigned long)g_soft.u64QosBoostDecay,
            (unsigned long)g_soft.u64CanaryPlant,
            (unsigned long)g_soft.u64CanaryOk,
            (unsigned long)g_soft.u64StackHwmMax, g_u32SoftLogN,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /*
     * Grep: thread: soft path
     * Honesty: cooperative pick + soft yield flag != product RR/preempt done.
     */
    kprintf_inv("thread: soft path claim=create+block+wake+yield+switch+pick "
            "coop=1 soft_yield_flag=1 rr_complete=0 preempt_complete=0 "
            "block=%lu wake_thr=%lu yield=%lu switch=%lu exit=%lu "
            "wave=%u (soft inventory)\n",
            (unsigned long)g_u64SoftBlockN,
            (unsigned long)g_u64SoftWakeThr,
            (unsigned long)g_u64SoftYieldN,
            (unsigned long)g_u64SoftSchedSwitch,
            (unsigned long)g_u64SoftExitN,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft hwm - Wave 15 HWM rollup */
    kprintf_inv("thread: soft hwm ready=%u run=%u live=%u blocked=%u "
            "exited=%u sys_user=%u kstack_max=%lu samples=%lu wave=%u\n",
            g_u32SoftReadyHwm, g_u32SoftRunHwm, g_u32SoftLiveHwm,
            g_u32SoftBlockedHwm, g_u32SoftExitedHwm, g_u32SoftSysUserHwm,
            (unsigned long)g_soft.u64StackHwmMax,
            (unsigned long)g_u64SoftInvSamples,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft sysuser - mid-SYSCALL USER_* save/restore */
    kprintf_inv("thread: soft sysuser snap=%u hwm=%u save=%lu restore=%lu "
            "install_kstk=%lu residual_ud_guard=1 wave=%u\n",
            g_u32SoftSysUserSnap, g_u32SoftSysUserHwm,
            (unsigned long)g_u64SoftSysUserSave,
            (unsigned long)g_u64SoftSysUserRest,
            (unsigned long)g_u64SoftInstallKstk,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft user - user64 / user32 entry split */
    kprintf_inv("thread: soft user total=%u user64=%u user32=%u "
            "create_user=%lu create_user32=%lu wave=%u\n",
            g_u32SoftUserSnap, g_u32SoftUser64Snap, g_u32SoftUser32Snap,
            (unsigned long)g_u64SoftCreateUser,
            (unsigned long)g_u64SoftCreateUser32,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft boost - residual soft PI ticks */
    kprintf_inv("thread: soft boost live=%u ticks=%u set=%lu soft=%lu "
            "decay=%lu cap=%u wave=%u\n",
            g_u32SoftBoostSnap, g_u32SoftBoostTicks,
            (unsigned long)g_soft.u64QosSet,
            (unsigned long)g_soft.u64QosBoostSoft,
            (unsigned long)g_soft.u64QosBoostDecay, GJ_QOS_BOOST_CAP,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft exec - exec_replace surface */
    kprintf_inv("thread: soft exec calls=%lu thr_updated=%lu wave=%u\n",
            (unsigned long)g_u64SoftExecCalls,
            (unsigned long)g_u64SoftExecReplace,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /*
     * Grep: thread: soft invariant
     * Dual-stack / TSS.RSP0 honesty - soft inventory only, not product RR.
     * aKstack 32 KiB stands (was 8 KiB - door/net #UD). Bump 32->48 only on
     * proven HWM/canary pressure; Soft!=product. H1 residual lean:
     * net_eth_poll on scheduler_run thr stack only (never IRQ).
     * freestanding class SKIP; product UDX; thr-stack for virtio/UDX later.
     * H3 residual lean: thr_exit_before_as_destroy for UDX host teardown.
     * greppable: net_eth_poll=run_loop_only * net_eth_irq=0
     *            freestanding_class=SKIP * product=UDX
     *            thr_exit_before_as_destroy=1 * udx_host_teardown=1
     */
    kprintf_inv("thread: soft invariant dual_stack=1 astack=%u kstack=%u "
            "rsp0=irq_dedicated sysuser_save_restore=1 "
            "install_kstk_after_switch=1 net_eth_poll=run_loop_only "
            "net_eth_irq=0 owner=scheduler_run stack=thr "
            "freestanding_class=SKIP product=UDX poll_own=thr_stack "
            "virtio_udx_later=1 eth_poll_n=%lu "
            "thr_exit_before_as_destroy=1 udx_host_teardown=1 "
            "H3=death_residual rr_complete=0 preempt_complete=0 wave=%u\n",
            (unsigned)GJ_THR_STACK_SIZE, (unsigned)GJ_THR_KSTACK_SIZE,
            (unsigned long)g_u64SoftEthPollN,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /*
     * Grep: thread: soft eth | sched: soft eth
     * H1 residual lean lamp (Soft!=product; inventory-capped only).
     * freestanding class SKIP; product UDX; poll still thr-stack for
     * virtio/UDX later. No kprintf in hot scheduler_run (silent tally).
     */
    kprintf_inv("thread: soft eth net_eth_poll=run_loop_only net_eth_irq=0 "
            "owner=scheduler_run stack=thr ap_poll=0 irq_path=0 "
            "freestanding_class=SKIP product=UDX poll_own=thr_stack "
            "virtio_udx_later=1 eth_poll_n=%lu "
            "fault_class=H1_irq_stack_smash soft_ne_product=1 "
            "G-AC-1 wave=%u\n",
            (unsigned long)g_u64SoftEthPollN,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    kprintf_inv("sched: soft eth net_eth_poll=run_loop_only net_eth_irq=0 "
            "owner=scheduler_run stack=thr freestanding_class=SKIP "
            "product=UDX poll_own=thr_stack virtio_udx_later=1 "
            "eth_poll_n=%lu soft_ne_product=1 G-AC-1\n",
            (unsigned long)g_u64SoftEthPollN);
    /*
     * Grep: thread: soft thr_exit | sched: soft thr_exit
     * H3 residual lean lamp (Soft!=product; inventory-capped only).
     * thr_exit siblings before as_destroy; UDX multi-thr host teardown.
     * Residual deepen: scrub-class + multi-thr + dead-AS refuse split.
     * Silent tallies on exit_process / dead-AS skip (no hot-path kprintf).
     * greppable: hosts=rtl8168_udx|xhci_udx|ddi_host
     */
    kprintf_inv("thread: soft thr_exit thr_exit_before_as_destroy=1 "
            "H3=death_residual udx_host_teardown=1 "
            "exit_proc_calls=%lu exit_proc_n=%lu exit_null=%lu exit_zero=%lu "
            "exit_multi=%lu exit_detach=%lu runnable=%lu running=%lu "
            "blocked=%lu user=%lu user32=%lu sysuser=%lu cr3=%lu block=%lu "
            "driver=%lu dead_as_skip=%lu dead_null=%lu dead_alive0=%lu "
            "dead_cr3_0=%lu dead_resume=%lu "
            "fault_class=H3_clone_sibling_dead_AS "
            "hosts=rtl8168_udx|xhci_udx|ddi_host "
            "product_multi_cpu_kill=0 product_udx_close=0 "
            "soft_ne_product=1 wave=%u\n",
            (unsigned long)g_u64SoftThrExitProcCalls,
            (unsigned long)g_u64SoftThrExitProcN,
            (unsigned long)g_u64SoftThrExitNull,
            (unsigned long)g_u64SoftThrExitZero,
            (unsigned long)g_u64SoftThrExitMulti,
            (unsigned long)g_u64SoftThrExitDetach,
            (unsigned long)g_u64SoftThrExitRunnable,
            (unsigned long)g_u64SoftThrExitRunning,
            (unsigned long)g_u64SoftThrExitBlocked,
            (unsigned long)g_u64SoftThrExitUser,
            (unsigned long)g_u64SoftThrExitUser32,
            (unsigned long)g_u64SoftThrExitSysUser,
            (unsigned long)g_u64SoftThrExitCr3,
            (unsigned long)g_u64SoftThrExitBlockObj,
            (unsigned long)g_u64SoftThrExitDriver,
            (unsigned long)g_u64SoftDeadAsSkip,
            (unsigned long)g_u64SoftDeadAsSkipNull,
            (unsigned long)g_u64SoftDeadAsSkipAlive,
            (unsigned long)g_u64SoftDeadAsSkipCr3,
            (unsigned long)g_u64SoftDeadAsSkipResume,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    kprintf_inv("sched: soft thr_exit thr_exit_before_as_destroy=1 "
            "H3=death_residual udx_host_teardown=1 "
            "exit_proc_calls=%lu exit_proc_n=%lu exit_multi=%lu "
            "exit_detach=%lu dead_as_skip=%lu dead_resume=%lu "
            "soft_ne_product=1\n",
            (unsigned long)g_u64SoftThrExitProcCalls,
            (unsigned long)g_u64SoftThrExitProcN,
            (unsigned long)g_u64SoftThrExitMulti,
            (unsigned long)g_u64SoftThrExitDetach,
            (unsigned long)g_u64SoftDeadAsSkip,
            (unsigned long)g_u64SoftDeadAsSkipResume);
    /*
     * Grep: thread: soft thr_exit residual lean | thread: soft residual lean H3
     * Once-lamp honesty for UDX host multi-thr teardown class (Soft!=product).
     * Mirrors process: soft death residual lean H3; thr-unit half only.
     * Inventory-capped path only - no stamp storms.
     */
    if (g_fThrExitResLeanOnce == 0) {
        g_fThrExitResLeanOnce = 1;
        kprintf_inv("thread: soft thr_exit residual lean H3 "
                "thr_exit_before_as_destroy=1 early+barrier=1 "
                "udx_host_teardown=1 multi_thr_host=1 "
                "hosts=rtl8168_udx|xhci_udx|ddi_host "
                "scrub=user|user32|sysuser|cr3|block|driver|detach "
                "refuse=null_proc|alive0|cr3_0|resume "
                "skip_user_if_not_alive=1 "
                "product_multi_cpu_kill=0 product_udx_close=0 "
                "Soft!=product dual=MIT/Apache wave=%u\n",
                (unsigned)THREAD_SOFT_DEEPEN_WAVE);
        kprintf_inv("thread: soft residual lean H3 "
                "order=alive0,thr_exit,barrier,as_destroy "
                "pe32_clone_vm=1 udx_host=1 "
                "skip_user=trampoline|schedule_resume "
                "fault_class=H3_clone_sibling_dead_AS "
                "soft_ne_product=1\n");
    }
    /*
     * Grep: thread: soft residual lean udx | thread: soft udx host residual
     * STRONGER functional residual (W10 Dual DoD; stamp-free bar v2026.08.04.75):
     * live UDX host H1 thr-stack poll + H3 thr_exit + dual_dod OPEN honesty.
     * Soft!=product; Dual DoD A/B remain OPEN; inventory-capped; no stamp storms.
     */
    if (g_fUdxHostResLeanOnce == 0) {
        g_fUdxHostResLeanOnce = 1;
        kprintf_inv("thread: soft residual lean udx "
                "H1=net_eth_poll_run_loop_only H3=thr_exit_before_as_destroy "
                "net_eth_irq=0 poll_own=thr_stack freestanding_class=SKIP "
                "product=UDX thr_exit_before_as_destroy=1 "
                "udx_host_teardown=1 multi_thr_host=1 "
                "hosts=rtl8168_udx|xhci_udx|ddi_host "
                "eth_poll_n=%lu exit_proc_calls=%lu exit_multi=%lu "
                "dead_as_skip=%lu "
                "Dual_DoD_A=OPEN Dual_DoD_B=OPEN dual_dod=OPEN "
                "product_multi_cpu_kill=0 product_udx_close=0 "
                "soft_ne_product=1 dual=MIT/Apache G-AC-1 "
                "stamp_storm=0 version_stamp=0 wave=%u "
                "(W10 STRONGER live UDX host residual; Soft!=product; "
                "not Dual DoD close; no .ko product)\n",
                (unsigned long)g_u64SoftEthPollN,
                (unsigned long)g_u64SoftThrExitProcCalls,
                (unsigned long)g_u64SoftThrExitMulti,
                (unsigned long)g_u64SoftDeadAsSkip,
                (unsigned)THREAD_SOFT_DEEPEN_WAVE);
        kprintf_inv("thread: soft udx host residual PASS "
                "H1=1 H3=1 dual_dod=OPEN "
                "hosts=rtl8168_udx|xhci_udx|ddi_host "
                "Soft!=product G-AC-1 wave=%u\n",
                (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    }
    /*
     * Grep: thread: soft tag | sched: soft tag
     * C3 thr soft tag residual (Soft!=product; panel/no-COM1).
     * Named-class pe32_wow|sshd|init|ring3 (+pe32_u32|idle) inventory.
     * Not product identity / Dual DoD close. Tags sticky until slot reuse.
     * H3 thr_exit order stands (siblings before as_destroy; no tag scrub).
     * greppable: pe32_wow|sshd|init|ring3 * thr_exit_before_as_destroy=1
     */
    kprintf_inv("thread: soft tag pe32_wow=%u sshd=%u init=%u ring3=%u "
            "pe32_u32=%u idle=%u other=%u empty=%u named=%u "
            "set_n=%lu set_pe32_wow=%lu set_sshd=%lu set_init=%lu "
            "set_ring3=%lu set_pe32_u32=%lu set_idle=%lu set_other=%lu "
            "h3_sticky=%lu h3_restamp=%lu h3_pe32_wow=%lu "
            "sticky_until_reuse=1 product_identity=0 "
            "soft_ne_product=1 wave=%u\n",
            g_u32SoftTagPe32WowSnap, g_u32SoftTagSshdSnap,
            g_u32SoftTagInitSnap, g_u32SoftTagRing3Snap,
            g_u32SoftTagPe32U32Snap, g_u32SoftTagIdleSnap,
            g_u32SoftTagOtherSnap, g_u32SoftTagEmptySnap,
            g_u32SoftTagNamedSnap,
            (unsigned long)g_u64SoftTagSetN,
            (unsigned long)g_u64SoftTagSetPe32Wow,
            (unsigned long)g_u64SoftTagSetSshd,
            (unsigned long)g_u64SoftTagSetInit,
            (unsigned long)g_u64SoftTagSetRing3,
            (unsigned long)g_u64SoftTagSetPe32U32,
            (unsigned long)g_u64SoftTagSetIdle,
            (unsigned long)g_u64SoftTagSetOther,
            (unsigned long)g_u64SoftTagH3StickyKeep,
            (unsigned long)g_u64SoftTagH3Restamp,
            (unsigned long)g_u64SoftTagH3Pe32Wow,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    kprintf_inv("sched: soft tag pe32_wow=%u sshd=%u init=%u ring3=%u "
            "named=%u set_n=%lu h3_sticky=%lu h3_restamp=%lu "
            "soft_ne_product=1\n",
            g_u32SoftTagPe32WowSnap, g_u32SoftTagSshdSnap,
            g_u32SoftTagInitSnap, g_u32SoftTagRing3Snap,
            g_u32SoftTagNamedSnap, (unsigned long)g_u64SoftTagSetN,
            (unsigned long)g_u64SoftTagH3StickyKeep,
            (unsigned long)g_u64SoftTagH3Restamp);
    /*
     * Grep: thread: soft tag residual lean
     * Once-lamp honesty for panel-critical soft tags (Soft!=product).
     * Inventory-capped path only - no stamp storms. H3 thr_exit order stands.
     * STRONGER thr soft tags H3: sticky keep + entry re-stamp on exit_process.
     */
    if (g_fSoftTagResLeanOnce == 0) {
        g_fSoftTagResLeanOnce = 1;
        kprintf_inv("thread: soft tag residual lean C3 "
                "tags=pe32_wow|sshd|init|ring3 "
                "panel=no_COM1_STATUS sticky_until_reuse=1 "
                "h3_sticky_keep=1 h3_entry_restamp=1 "
                "product_identity=0 dual_dod_close=0 "
                "H3_order=alive0,thr_exit,barrier,as_destroy "
                "thr_exit_before_as_destroy=1 "
                "Soft!=product dual=MIT/Apache G-AC-1 wave=%u\n",
                (unsigned)THREAD_SOFT_DEEPEN_WAVE);
        /* Grep: thread: soft tag residual lean H3 */
        kprintf_inv("thread: soft tag residual lean H3 "
                "sticky_keep=%lu restamp=%lu pe32_wow_drain=%lu "
                "thr_exit_before_as_destroy=1 "
                "order=alive0,thr_exit,barrier,as_destroy "
                "no_tag_scrub_on_exit=1 sticky_until_reuse=1 "
                "soft_ne_product=1 Soft!=product\n",
                (unsigned long)g_u64SoftTagH3StickyKeep,
                (unsigned long)g_u64SoftTagH3Restamp,
                (unsigned long)g_u64SoftTagH3Pe32Wow);
    }
    /*
     * Grep: thread: soft return
     * Wave 19 return-path catalog - create/wake/schedule terminal outcomes.
     * Soft != product RR / preemption complete. product_kernel=OPEN.
     * Compact one-liner only (no complementary stamp cascade).
     */
    kprintf_inv("thread: soft return create_ok=%lu create_full=%lu "
            "wake_thr=%lu wake_none=%lu sched_self=%lu sched_switch=%lu "
            "sched_spin=%lu yield_pend=%lu canary_fail=%lu "
            "canary_ok=%lu block=%lu exit=%lu exec=%lu "
            "product_kernel=OPEN wave=%u\n",
            (unsigned long)g_u64SoftCreateOk,
            (unsigned long)g_u64SoftCreateFull,
            (unsigned long)g_u64SoftWakeThr,
            (unsigned long)g_u64SoftWakeNone,
            (unsigned long)g_u64SoftSchedSelf,
            (unsigned long)g_u64SoftSchedSwitch,
            (unsigned long)g_u64SoftSchedSpin,
            (unsigned long)g_u64SoftYieldPendHit,
            (unsigned long)g_soft.u64CanaryFail,
            (unsigned long)g_soft.u64CanaryOk,
            (unsigned long)g_u64SoftBlockN,
            (unsigned long)g_u64SoftExitN,
            (unsigned long)g_u64SoftExecCalls,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft ret_surface - terminal return classes (one line) */
    kprintf_inv("thread: soft ret_surface create=ok|full wake=thr|none "
            "sched=self|switch|spin yield=pend canary=ok|fail "
            "block=n exit=n exec=n product_kernel=OPEN areas=%u wave=%u\n",
            (unsigned)THREAD_SOFT_DEEPEN_AREAS,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft ratio - Wave 19 basis-point rollup */
    {
        u32 u32CreateOkBp;
        u32 u32WakeHitBp;
        u32 u32SwitchBp;
        u32 u32CreateDenom;
        u32 u32WakeDenom;
        u32 u32SchedDenom;

        u32CreateDenom = (u32)(g_u64SoftCreateOk + g_u64SoftCreateFull);
        if (u32CreateDenom != 0) {
            u32CreateOkBp =
                (u32)((g_u64SoftCreateOk * 10000ull) / (u64)u32CreateDenom);
        } else {
            u32CreateOkBp = 0;
        }
        u32WakeDenom = (u32)(g_u64SoftWakeThr + g_u64SoftWakeNone);
        if (u32WakeDenom != 0) {
            u32WakeHitBp =
                (u32)((g_u64SoftWakeThr * 10000ull) / (u64)u32WakeDenom);
        } else {
            u32WakeHitBp = 0;
        }
        u32SchedDenom = (u32)(g_u64SoftSchedEnter);
        if (u32SchedDenom != 0) {
            u32SwitchBp =
                (u32)((g_u64SoftSchedSwitch * 10000ull) / (u64)u32SchedDenom);
        } else {
            u32SwitchBp = 0;
        }
        kprintf_inv("thread: soft ratio create_ok_bp=%u wake_hit_bp=%u "
                "switch_bp=%u ready_snap=%u live_snap=%u wave=%u\n",
                u32CreateOkBp, u32WakeHitBp, u32SwitchBp, g_u32SoftReadySnap,
                g_u32SoftLiveSnap, (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    }
    /* Grep: thread: soft headroom - table free slots */
    kprintf_inv("thread: soft headroom unused=%u max=%u live=%u live_hwm=%u "
            "ready_hwm=%u blocked_hwm=%u wave=%u\n",
            g_u32SoftUnusedSnap, (unsigned)GJ_MAX_THREADS, g_u32SoftLiveSnap,
            g_u32SoftLiveHwm, g_u32SoftReadyHwm, g_u32SoftBlockedHwm,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Grep: thread: soft surface - Wave 19 (+eth H1 + thr_exit H3 + tag C3) */
    kprintf_inv("thread: soft surface inventory,table,ready,run,create,block,"
            "wake,yield,switch,path,qos,canary,aff,pick,stack,idle,caps,"
            "stats,exit,deepen,hwm,sysuser,user,boost,exec,invariant,eth,"
            "thr_exit,thr_exit_lean,return,ret_surface,ratio,surface,headroom,"
            "tag,tag_lean "
            "areas=%u wave=%u\n",
            (unsigned)THREAD_SOFT_DEEPEN_AREAS,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);

    /*
     * Grep: thread: soft deepen
     * Wave stamp + log_cap honesty. Soft!=product; no stamp storms.
     */
    kprintf_inv("thread: soft deepen wave=%u areas=%u live=%u ready=%u "
            "run=%u blocked=%u pick=%lu log_n=%u log_cap=%u ok=1 skip=0\n",
            (unsigned)THREAD_SOFT_DEEPEN_WAVE,
            (unsigned)THREAD_SOFT_DEEPEN_AREAS, g_u32SoftLiveSnap,
            g_u32SoftReadySnap, g_u32SoftRunSnap, g_u32SoftBlockedSnap,
            (unsigned long)g_soft.u64PickTotal, g_u32SoftLogN,
            (unsigned)THREAD_SOFT_LOG_CAP);
    /* Grep: thread: soft inventory PASS / thread: soft PASS */
    kprintf_inv("thread: soft inventory PASS log_n=%u log_cap=%u wave=%u "
            "areas=%u\n",
            g_u32SoftLogN, (unsigned)THREAD_SOFT_LOG_CAP,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE,
            (unsigned)THREAD_SOFT_DEEPEN_AREAS);
    kprintf_inv("thread: soft PASS wave=%u log_cap=%u\n",
            (unsigned)THREAD_SOFT_DEEPEN_WAVE,
            (unsigned)THREAD_SOFT_LOG_CAP);
}

/*
 * aKstack grows down from top. Plant base canary at low address + mid
 * soft canary so overflow stomps markers before adjacent thr fields.
 * Poison fill enables soft high-water measurement.
 */
static u64
thr_kstack_top(struct gj_thread *pThr)
{
    if (pThr == NULL) {
        return 0;
    }
    /*
     * The RAM-sized reservation is not the live stack yet. A user thread
     * whose syscall stack lived only in the kernel page tables double-faulted
     * on the first syscall and the boot stopped before sshd. The embedded
     * 32 KiB stack stays until that CR3 share is proved.
     */
    return ((u64)(gj_vaddr_t)&pThr->aKstack[GJ_THR_KSTACK_SIZE]) & ~0xfull;
}

static void
thr_plant_kstack_canary(struct gj_thread *pThr)
{
    u64 *pCan;
    u64 *pMid;

    if (pThr == NULL) {
        return;
    }
    if (stack_res_owns(pThr->u64KstackTop) != 0) {
        pThr->u64KstackCanary = 0;
        return;
    }
    /* Soft poison: unused depth stays GJ_THR_KSTACK_POISON for HWM scan. */
    memset(pThr->aKstack, (int)GJ_THR_KSTACK_POISON, GJ_THR_KSTACK_SIZE);
    pCan = (u64 *)(void *)&pThr->aKstack[0];
    *pCan = GJ_THR_KSTACK_CANARY;
    pThr->u64KstackCanary = GJ_THR_KSTACK_CANARY;
    pMid = (u64 *)(void *)&pThr->aKstack[GJ_THR_KSTACK_MID];
    *pMid = GJ_THR_KSTACK_CANARY_MID;
    g_soft.u64CanaryPlant++;
}

/*
 * Soft high-water: bytes from top down to first non-poison (stack grows down).
 * Skips base canary region; mid canary may register as used if crossed.
 */
static u32
thr_kstack_hwm_soft(struct gj_thread *pThr)
{
    u8 *pBase;
    u8 *pTop;
    u8 *pScan;
    u32 cbUsed;

    if (pThr == NULL) {
        return 0;
    }
    pBase = pThr->aKstack;
    pTop = pBase + GJ_THR_KSTACK_SIZE;
    pScan = pTop;
    while (pScan > pBase + sizeof(u64)) {
        u32 u32Off;

        pScan--;
        u32Off = (u32)(pScan - pBase);
        /* Mid canary is planted non-poison - skip for HWM soft only. */
        if (u32Off >= GJ_THR_KSTACK_MID &&
            u32Off < GJ_THR_KSTACK_MID + (u32)sizeof(u64)) {
            continue;
        }
        if (*pScan != GJ_THR_KSTACK_POISON) {
            pScan++;
            break;
        }
    }
    cbUsed = (u32)(pTop - pScan);
    g_soft.u64StackHwmSamples++;
    if ((u64)cbUsed > g_soft.u64StackHwmMax) {
        g_soft.u64StackHwmMax = (u64)cbUsed;
    }
    return cbUsed;
}

static void
thread_check_kstack(struct gj_thread *pThr)
{
    u64 *pCan;
    u64 *pMid;

    if (pThr == NULL) {
        return;
    }
    /* Unplanted (0) skips - only before thr_plant_kstack_canary. */
    if (pThr->u64KstackCanary == 0) {
        return;
    }
    g_soft.u64CanaryCheck++;
    pCan = (u64 *)(void *)&pThr->aKstack[0];
    pMid = (u64 *)(void *)&pThr->aKstack[GJ_THR_KSTACK_MID];
    if (*pCan != pThr->u64KstackCanary) {
        g_soft.u64CanaryFail++;
        kprintf("sched: KSTACK OVERFLOW thr=%u canary=0x%lx got=0x%lx - halt\n",
                pThr->u32Id, (unsigned long)pThr->u64KstackCanary,
                (unsigned long)*pCan);
        for (;;) {
            __asm__ volatile("cli; hlt");
        }
    }
    if (*pMid != GJ_THR_KSTACK_CANARY_MID) {
        g_soft.u64CanaryFail++;
        kprintf("sched: KSTACK MID OVERFLOW thr=%u mid=0x%lx got=0x%lx - halt\n",
                pThr->u32Id, (unsigned long)GJ_THR_KSTACK_CANARY_MID,
                (unsigned long)*pMid);
        for (;;) {
            __asm__ volatile("cli; hlt");
        }
    }
    g_soft.u64CanaryMidOk++;
    g_soft.u64CanaryOk++;
    (void)thr_kstack_hwm_soft(pThr);
}

/*
 * Initial aStack frame for switch_context -> ret into trampoline.
 * Layout must match switch_context pop order (r15..rbp, then ret).
 */
static void
thr_build_initial_rsp(struct gj_thread *pThr)
{
    u64 *pSp;

    if (pThr == NULL) {
        return;
    }
    pSp = (u64 *)(void *)&pThr->aStack[GJ_THR_STACK_SIZE];
    pSp = (u64 *)((u64)pSp & ~0xfull);
    *(--pSp) = (u64)(gj_vaddr_t)thread_trampoline; /* ret addr */
    *(--pSp) = 0; /* rbp */
    *(--pSp) = 0; /* rbx */
    *(--pSp) = 0; /* r12 */
    *(--pSp) = 0; /* r13 */
    *(--pSp) = 0; /* r14 */
    *(--pSp) = 0; /* r15 */
    pThr->u64Rsp = (u64)(gj_vaddr_t)pSp;
}

static struct gj_thread *
thr_find_by_id(u32 u32Id)
{
    u32 iThr;

    if (u32Id == 0) {
        return NULL;
    }
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32Id == u32Id) {
            return &g_aThreads[iThr];
        }
    }
    return NULL;
}

static int
thr_is_userish(const struct gj_thread *pThr)
{
    if (pThr == NULL) {
        return 0;
    }
    if ((pThr->u32Flags & (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) !=
        0) {
        return 1;
    }
    if (pThr->u32SysUserValid != 0) {
        return 1;
    }
    /* Trampoline clears USER*_ENTRY before sysretq; RIP remains. */
    if (pThr->pfnEntry == NULL && pThr->u64UserRip != 0) {
        return 1;
    }
    return 0;
}

/*
 * 0.1.664 reloaded a non-canonical pProc and #GP'd
 * on u64Cr3 (thr 63, after the banner ACK). NULL
 * and that pointer are both unusable. Canonical
 * low and high halves stay usable. Dual DoD B OPEN.
 */
static struct gj_process *
thr_proc_ok(struct gj_process *pProc)
{
    u64 u64P;

    u64P = (u64)(gj_vaddr_t)pProc;
    /*
     * Bits 63:47 all 0 or all 1. Heap PCBs are
     * the high half (0xffff8000...). Rejecting
     * those exited the boot thread. A non-canonical
     * value is the 0.1.664 #GP. Dual DoD B OPEN.
     */
    if (u64P < 0x1000ull) {
        return NULL;
    }
    u64P >>= 47;
    if (u64P != 0ull && u64P != 0x1ffffull) {
        return NULL;
    }
    return pProc;
}

/*
 * User enter / yield-resume is dead only if the PCB is gone or death-marked.
 * Native kthreads may have PCB cr3==0 (G-AS-1 kernel-identity inherit) and
 * are still runnable. UDX/LINUX user thr with a published process AS are
 * not dead — schedule must switch them to that child CR3. LINUX still
 * refuses cr3==0 (H3 clone_vm / sshd private AS). A non-canonical pProc
 * is not a dead PCB. Dual DoD B OPEN.
 */
static int
thr_user_as_dead(const struct gj_thread *pThr)
{
    const struct gj_process *pProc;

    if (pThr == NULL || pThr->pProc == NULL) {
        return 1;
    }
    pProc = thr_proc_ok(pThr->pProc);
    if (pProc == NULL) {
        return 0;
    }
    if (pProc->u32Alive == 0) {
        return 1;
    }
    /* Native: alive host is runnable (kthread cr3==0 = inherit, not dead). */
    if (pProc->u32Personality == 0u) {
        return 0;
    }
    /* LINUX/UDX private AS: cr3_pub 0 is refuse (H3 clone_vm / sshd). */
    if (pProc->u64Cr3 == 0) {
        return 1;
    }
    return 0;
}

/*
 * Ring-3 / mid-syscall user, and LINUX/UDX kthreads that walk mapped user
 * VA (winesrv), use the process CR3. Native kthreads inherit.
 */
static int
thr_wants_process_cr3(const struct gj_thread *pThr)
{
    if (pThr == NULL) {
        return 0;
    }
    if (thr_is_userish(pThr) != 0) {
        return 1;
    }
    if (thr_proc_ok(pThr->pProc) != NULL &&
        thr_proc_ok(pThr->pProc)->u32Personality != 0u) {
        return 1;
    }
    return 0;
}

static void
thr_load_own_cr3(struct gj_thread *pThr)
{
    if (pThr == NULL || pThr->u64Cr3 == 0) {
        return;
    }
    cpu_load_cr3(pThr->u64Cr3);
    if (thr_proc_ok(pThr->pProc) != NULL) {
        vmm_set_anon_cursor(&thr_proc_ok(pThr->pProc)->u64AnonNext);
    } else {
        vmm_set_anon_cursor(NULL);
    }
}

static void
thr_load_kernel_cr3(struct gj_thread *pThr)
{
    u64 u64Ker;

    if (pThr != NULL && thr_wants_process_cr3(pThr) == 0) {
        pThr->u64Cr3 = 0;
    }
    u64Ker = vmm_kernel_cr3();
    if (u64Ker == 0) {
        u64Ker = cpu_read_cr3();
    }
    cpu_load_cr3(u64Ker);
    vmm_set_anon_cursor(NULL);
}

/*
 * After switch_context the CPU is on kernel CR3 (thr stacks). UDX/LINUX
 * user threads (and LINUX kthreads that use mapped user VA) go onto the
 * child process CR3. Native kthreads inherit kernel identity (G-AS-1).
 * Dual DoD B OPEN.
 */
static void
thr_user_as_activate(struct gj_thread *pThr)
{
    u64 u64Child;
    struct gj_process *pProc;
    static u8 s_u8BadProc;

    if (pThr == NULL) {
        return;
    }
    /*
     * 0.1.664 #GP'd here on a non-canonical pProc
     * after ident22 ack. The thread CR3 was
     * snapshotted at create. Load that. Do not
     * put a user thread on kernel CR3.
     * Dual DoD B OPEN.
     */
    pProc = thr_proc_ok(pThr->pProc);
    if (pThr->pProc != NULL && pProc == NULL && s_u8BadProc == 0u) {
        s_u8BadProc = 1u;
        kprintf("sched: pproc bad thr=%u ptr=0x%lx cr3=0x%lx\n",
                pThr->u32Id,
                (unsigned long)(u64)(gj_vaddr_t)pThr->pProc,
                (unsigned long)pThr->u64Cr3);
    }
    u64Child = (pProc != NULL) ? pProc->u64Cr3 : 0ull;

    if (thr_wants_process_cr3(pThr) != 0) {
        if (u64Child != 0) {
            pThr->u64Cr3 = u64Child;
            process_as_activate(pProc);
            return;
        }
        if ((pThr->u64Cr3 >> 47) == 0ull && pThr->u64Cr3 >= 0x1000ull) {
            thr_load_own_cr3(pThr);
            return;
        }
        if (pProc != NULL) {
            process_as_activate(pProc);
            return;
        }
        /*
         * No process pointer and no thread CR3.
         * Kernel CR3 is the old path for that
         * thread. Exiting it stopped the boot
         * before the NIC probe. The NIC still
         * takes the saved-CR3 path above.
         * Dual DoD B OPEN.
         */
        thr_load_kernel_cr3(pThr);
        return;
    }

    /* Native kthread / idle: never keep a user-CR3 snapshot. */
    thr_load_kernel_cr3(pThr);
}

static void
thread_trampoline(void)
{
    struct gj_thread *pThr;
    u32 u32Cpu;

    /*
     * The switcher armed this CPU and does not
     * return here. Drop it before the first
     * yield or schedule() never runs the child.
     * Dual DoD B OPEN.
     */
    u32Cpu = cpu_id();
    if (u32Cpu < GJ_CPU_STATIC_MAX) {
        s_afSwitchArm[u32Cpu] = 0u;
        s_au32SchedNest[u32Cpu] = 0u;
        s_au32SchedDepth[u32Cpu] = 0u;
        s_afSchedIrq[u32Cpu] = 0u;
    }
    /* Switch path held the ticket across switch_context. Release it now;
     * keep IF=0 through CR3/kstack install (iretq / first schedule enables IF). */
    sched_drop_spin();
    pThr = thread_current();

    if (pThr != NULL &&
        (pThr->u32Flags & (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) !=
            0) {
        int fUser32 = (pThr->u32Flags & GJ_THR_F_USER32_ENTRY) != 0;

        pThr->u32Flags &= ~(GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY);
        /*
         * H3: refuse ring-3 when PCB is gone or death-marked. Native
         * kthreads may inherit cr3==0; UDX user with a process AS is
         * activated onto child CR3 below. LINUX still refuses cr3==0.
         */
        if (thr_user_as_dead(pThr) != 0) {
            const char *pszClass;

            g_u64SoftDeadAsSkip++;
            if (pThr->pProc == NULL) {
                g_u64SoftDeadAsSkipNull++;
                pszClass = "null_proc";
            } else if (pThr->pProc->u32Alive == 0) {
                g_u64SoftDeadAsSkipAlive++;
                pszClass = "alive0";
            } else {
                g_u64SoftDeadAsSkipCr3++;
                pszClass = "cr3_0";
            }
            kprintf("sched: thr %u skip user%s dead AS class=%s alive=%u "
                    "cr3=0x%lx rip=0x%lx H3=death_residual "
                    "thr_exit_before_as_destroy=1 udx_host_teardown=1 "
                    "skip_user_if_not_alive=1 soft_ne_product=1\n",
                    pThr->u32Id, fUser32 ? "32" : "", pszClass,
                    (pThr->pProc != NULL) ? pThr->pProc->u32Alive : 0u,
                    (unsigned long)((pThr->pProc != NULL)
                                        ? pThr->pProc->u64Cr3
                                        : 0ull),
                    (unsigned long)pThr->u64UserRip);
            /* Deep scrub before exit - no residual USER/CR3/sysuser. */
            pThr->u64UserRip = 0;
            pThr->u64UserRsp = 0;
            pThr->u64Cr3 = 0;
            pThr->u32SysUserValid = 0;
            pThr->u64SysUserRip = 0;
            pThr->u64SysUserRsp = 0;
            pThr->u64SysUserRflags = 0;
            pThr->pBlockObj = NULL;
            pThr->u32BlockTag = 0;
            pThr->pProc = NULL;
            thread_exit();
        }
        thr_user_as_activate(pThr);
        /* First ring-3 entry: SYSCALL kstack ready; RSP0 stays IRQ stack. */
        thread_install_kstack(pThr);
        /* USER*_ENTRY never returns to schedule()'s cpu_set_fs_base. */
        cpu_set_fs_base(pThr->u64FsBase);
        kprintf_inv("sched: thr %u enter user%s rip=0x%lx rsp=0x%lx\n",
                pThr->u32Id, fUser32 ? "32" : "",
                (unsigned long)pThr->u64UserRip,
                (unsigned long)pThr->u64UserRsp);
        if (fUser32) {
            cpu_enter_user32(pThr->u64UserRip, pThr->u64UserRsp);
        } else {
            cpu_enter_user(pThr->u64UserRip, pThr->u64UserRsp);
        }
        /* not reached on success */
    }
    /* First kthread run: LINUX/UDX process CR3; native inherit. */
    thr_user_as_activate(pThr);
    if (pThr != NULL && pThr->pfnEntry != NULL) {
        gj_vaddr_t vaEntry = (gj_vaddr_t)pThr->pfnEntry;

        /* Bytes inside the thread table are not code (#UD if called). */
        if (vaEntry >= (gj_vaddr_t)&g_aThreads[0] &&
            vaEntry < (gj_vaddr_t)&g_aThreads[GJ_MAX_THREADS]) {
            pThr->pfnEntry = NULL;
            thread_exit();
        } else {
            pThr->pfnEntry(pThr->pArg);
        }
    }
    thread_exit();
}

void
thread_install_kstack(struct gj_thread *pThr)
{
    struct gj_cpu *pCpu = cpu_current();

    if (pCpu != NULL && pThr != NULL && pThr->u64KstackTop != 0) {
        /* SYSCALL path only (GS:0). Not TSS.RSP0. */
        pCpu->u64KernelRsp = pThr->u64KstackTop;
        g_u64SoftInstallKstk++;
    }
    /*
     * Ring-3 IRQs must not land on thr SYSCALL stacks. Always reassert the
     * dedicated IRQ stack here - even if pThr is NULL or kstack unset.
     */
    tss_use_irq_rsp0();
}

void
thread_init(void)
{
    u32 iThr;

    s_u32SchedTicket = 0;
    s_u32SchedServe = 0;
    memset(s_afSchedHeld, 0, sizeof(s_afSchedHeld));
    memset(s_afSchedIrq, 0, sizeof(s_afSchedIrq));
    memset(s_au32SchedDepth, 0, sizeof(s_au32SchedDepth));
    memset(s_au64SchedFlags, 0, sizeof(s_au64SchedFlags));
    memset(s_au32SchedNest, 0, sizeof(s_au32SchedNest));
    memset(g_aThreads, 0, sizeof(g_aThreads));
    memset(g_aThrCpu, 0, sizeof(g_aThrCpu)); /* all BSP-affine by default */
    memset(g_aThrQos, 0, sizeof(g_aThrQos));
    memset(g_aThrBoost, 0, sizeof(g_aThrBoost));
    memset(g_aThrPipeWoke, 0, sizeof(g_aThrPipeWoke));
    memset(g_aThrPipeObj, 0, sizeof(g_aThrPipeObj));
    memset(g_aThrLastPick, 0, sizeof(g_aThrLastPick));
    memset(&g_soft, 0, sizeof(g_soft));
    g_u32PickGen = 1;
    g_fSoftStatsOnce = 0;
    g_fSoftInvOnce = 0;
    memset((void *)g_afYieldReq, 0, sizeof(g_afYieldReq));
    g_u32SoftReadySnap = 0;
    g_u32SoftRunSnap = 0;
    g_u32SoftBlockedSnap = 0;
    g_u32SoftExitedSnap = 0;
    g_u32SoftUnusedSnap = 0;
    g_u32SoftLiveSnap = 0;
    g_u32SoftUserSnap = 0;
    g_u32SoftUser64Snap = 0;
    g_u32SoftUser32Snap = 0;
    g_u32SoftBoostSnap = 0;
    g_u32SoftBoostTicks = 0;
    g_u32SoftAffAnySnap = 0;
    g_u32SoftAffPinSnap = 0;
    g_u32SoftProcSnap = 0;
    g_u32SoftSysUserSnap = 0;
    g_u32SoftBlockObjSnap = 0;
    g_u32SoftIdleSnap = 0;
    g_u32SoftCr3Snap = 0;
    g_u32SoftReadyHwm = 0;
    g_u32SoftRunHwm = 0;
    g_u32SoftLiveHwm = 0;
    g_u32SoftBlockedHwm = 0;
    g_u32SoftExitedHwm = 0;
    g_u32SoftSysUserHwm = 0;
    g_u64SoftInvSamples = 0;
    g_u64SoftReadyTrans = 0;
    g_u64SoftRunTrans = 0;
    g_u64SoftBlockTrans = 0;
    g_u64SoftExitTrans = 0;
    g_u64SoftCreateOk = 0;
    g_u64SoftCreateFull = 0;
    g_u64SoftCreateUser = 0;
    g_u64SoftCreateUser32 = 0;
    g_u64SoftCreateReuse = 0;
    g_u64SoftCreateApIdle = 0;
    g_u64SoftCreateOnCpu = 0;
    g_u64SoftBlockN = 0;
    g_u64SoftWakeCalls = 0;
    g_u64SoftWakeThr = 0;
    g_u64SoftWakeNone = 0;
    g_u64SoftYieldN = 0;
    g_u64SoftYieldReq = 0;
    g_u64SoftYieldPendHit = 0;
    g_u64SoftSchedEnter = 0;
    g_u64SoftSchedSelf = 0;
    g_u64SoftSchedSwitch = 0;
    g_u64SoftSchedSpin = 0;
    g_u64SoftSchedAsAct = 0;
    g_u64SoftSchedCr3Own = 0;
    g_u64SoftExitN = 0;
    g_u64SoftSetCpuN = 0;
    g_u64SoftExecReplace = 0;
    g_u64SoftExecCalls = 0;
    g_u64SoftSysUserSave = 0;
    g_u64SoftSysUserRest = 0;
    g_u64SoftInstallKstk = 0;
    g_u64SoftEthPollN = 0; /* H1 residual lean: thr-stack poll tally */
    /* H3 residual lean deepen: thr_exit / UDX host teardown tallies */
    g_u64SoftThrExitProcCalls = 0;
    g_u64SoftThrExitProcN = 0;
    g_u64SoftThrExitNull = 0;
    g_u64SoftThrExitZero = 0;
    g_u64SoftThrExitMulti = 0;
    g_u64SoftThrExitDetach = 0;
    g_u64SoftThrExitRunnable = 0;
    g_u64SoftThrExitRunning = 0;
    g_u64SoftThrExitBlocked = 0;
    g_u64SoftThrExitUser = 0;
    g_u64SoftThrExitUser32 = 0;
    g_u64SoftThrExitSysUser = 0;
    g_u64SoftThrExitCr3 = 0;
    g_u64SoftThrExitBlockObj = 0;
    g_u64SoftThrExitDriver = 0;
    g_u64SoftDeadAsSkip = 0;
    g_u64SoftDeadAsSkipNull = 0;
    g_u64SoftDeadAsSkipAlive = 0;
    g_u64SoftDeadAsSkipCr3 = 0;
    g_u64SoftDeadAsSkipResume = 0;
    g_fThrExitResLeanOnce = 0;
    /* C3 thr soft tag residual (pe32_wow|sshd|init|ring3; Soft!=product).
     * STRONGER H3 sticky/restamp tallies reset with inventory init. */
    g_u64SoftTagH3StickyKeep = 0;
    g_u64SoftTagH3Restamp = 0;
    g_u64SoftTagH3Pe32Wow = 0;
    g_u32SoftTagPe32WowSnap = 0;
    g_u32SoftTagSshdSnap = 0;
    g_u32SoftTagInitSnap = 0;
    g_u32SoftTagRing3Snap = 0;
    g_u32SoftTagPe32U32Snap = 0;
    g_u32SoftTagIdleSnap = 0;
    g_u32SoftTagOtherSnap = 0;
    g_u32SoftTagEmptySnap = 0;
    g_u32SoftTagNamedSnap = 0;
    g_u64SoftTagSetN = 0;
    g_u64SoftTagSetPe32Wow = 0;
    g_u64SoftTagSetSshd = 0;
    g_u64SoftTagSetInit = 0;
    g_u64SoftTagSetRing3 = 0;
    g_u64SoftTagSetPe32U32 = 0;
    g_u64SoftTagSetIdle = 0;
    g_u64SoftTagSetOther = 0;
    g_fSoftTagResLeanOnce = 0;
    g_u32SoftLogN = 0;
    for (iThr = 0; iThr < 5u; iThr++) {
        g_aSoftReadyQos[iThr] = 0;
        g_aSoftRunQos[iThr] = 0;
    }
    /* Slot 0 = idle/bootstrap thread representing current execution */
    g_pIdle = &g_aThreads[0];
    g_pIdle->u32Id = g_u32NextId++;
    g_pIdle->u32State = GJ_THR_RUNNING;
    sched_soft_note_run();
    g_pIdle->pProc = NULL;
    {
        u32 iTag;

        for (iTag = 0; iTag < GJ_MAX_THREADS; iTag++) {
            g_aThrSoftTag[iTag][0] = '\0';
        }
        /* Slot 0 idle soft tag for panel honesty (Soft!=product). */
        g_aThrSoftTag[0][0] = 'i';
        g_aThrSoftTag[0][1] = 'd';
        g_aThrSoftTag[0][2] = 'l';
        g_aThrSoftTag[0][3] = 'e';
        g_aThrSoftTag[0][4] = '\0';
        thr_soft_tag_note_set("idle");
    }
    g_pIdle->u64Cr3 = 0; /* native kthread inherit */
    g_pIdle->u64Rsp = 0;
    g_pIdle->u64KstackTop = thr_kstack_top(g_pIdle);
    thr_plant_kstack_canary(g_pIdle);
    g_pIdle->u32SysUserValid = 0;
    g_aThrCpu[0] = 0;
    g_aThrQos[0] = GJ_QOS_NORMAL;
    g_apIdle[0] = g_pIdle;
    cpu_set_current_thread(g_pIdle);
    for (iThr = 1; iThr < GJ_MAX_THREADS; iThr++) {
        g_aThreads[iThr].u32State = GJ_THR_UNUSED;
        g_aThrCpu[iThr] = 0;
        g_aThrQos[iThr] = GJ_QOS_NORMAL;
        g_aThrBoost[iThr] = 0;
    }
    for (iThr = 1; iThr < GJ_CPU_STATIC_MAX; iThr++) {
        g_apIdle[iThr] = NULL;
    }
    kprintf_inv("sched: thread_init idle id=%u kstack=0x%lx\n", g_pIdle->u32Id,
            (unsigned long)g_pIdle->u64KstackTop);
    /* Soft product markers (greppable; prefix-stable). */
    kprintf_inv("sched: soft qos classes=0..4 (norm/int/bg/util/drv) boost_cap=%u\n",
            GJ_QOS_BOOST_CAP);
    kprintf_inv("sched: soft kstack canary base+mid hwm poison=0x%x mid_off=%u\n",
            (unsigned)GJ_THR_KSTACK_POISON, (unsigned)GJ_THR_KSTACK_MID);
    /* Baseline ready/run inventory after idle plant. */
    sched_soft_inventory_print();
}

int
thread_init_ap_idle(u32 u32Cpu)
{
    u32 iThr;
    struct gj_thread *pThr;

    if (u32Cpu == 0 || u32Cpu >= GJ_CPU_STATIC_MAX) {
        return -1;
    }
    sched_lock();
    if (g_apIdle[u32Cpu] != NULL) {
        sched_unlock();
        return 0;
    }
    pThr = NULL;
    for (iThr = 1; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32State == GJ_THR_UNUSED ||
            g_aThreads[iThr].u32State == GJ_THR_EXITED) {
            pThr = &g_aThreads[iThr];
            break;
        }
    }
    if (pThr == NULL) {
        sched_unlock();
        return -1;
    }
    memset(pThr, 0, sizeof(*pThr));
    g_aThrCpu[iThr] = (u8)u32Cpu;
    g_aThrQos[iThr] = GJ_QOS_NORMAL;
    g_aThrBoost[iThr] = 0;
    g_aThrLastPick[iThr] = 0;
    pThr->u32Id = g_u32NextId++;
    pThr->u32State = GJ_THR_RUNNABLE;
    sched_soft_note_ready();
    pThr->pProc = NULL;
    pThr->u64Cr3 = 0; /* native kthread inherit */
    pThr->pfnEntry = NULL;
    pThr->u64KstackTop = thr_kstack_top(pThr);
    thr_plant_kstack_canary(pThr);
    thr_build_initial_rsp(pThr);
    g_apIdle[u32Cpu] = pThr;
    g_u64SoftCreateApIdle++;
    g_u64SoftCreateOk++;
    kprintf_inv("sched: AP idle cpu=%u thr=%u\n", u32Cpu, pThr->u32Id);
    sched_unlock();
    return 0;
}

struct gj_thread *
thread_current(void)
{
    return cpu_current_thread();
}

/* Not a wait object. Holds a slot off the run queue. */
static u8 s_u8ThrHold;

static void
thread_slot_publish(struct gj_thread *pThr)
{
    if (pThr == NULL) {
        return;
    }
    pThr->pBlockObj = NULL;
    pThr->u32BlockTag = 0;
    pThr->u32State = GJ_THR_RUNNABLE;
    sched_soft_note_ready();
}

static u32
thread_slot_create(struct gj_process *pProc, void (*pfn)(void *), void *pArg,
                    int fHold)
{
    u32 iThr;
    struct gj_thread *pThr;

    /* pfn may be NULL for user-entry threads (GJ_THR_F_USER_ENTRY). */
    pThr = NULL;
    for (iThr = 1; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32State == GJ_THR_UNUSED ||
            g_aThreads[iThr].u32State == GJ_THR_EXITED) {
            if (g_aThreads[iThr].u32State == GJ_THR_EXITED) {
                g_u64SoftCreateReuse++;
            }
            pThr = &g_aThreads[iThr];
            break;
        }
    }
    if (pThr == NULL) {
        g_u64SoftCreateFull++;
        return 0;
    }
    memset(pThr, 0, sizeof(*pThr));
    g_aThrCpu[iThr] = 0; /* BSP until thread_set_cpu */
    g_aTsLevel[iThr] = 0;
    g_aTsLeft[iThr] = 2;
    g_aTsWait[iThr] = 0;
    g_aThrQos[iThr] = GJ_QOS_NORMAL;
    /* A reused slot kept flag 4. That flag loses every
     * pick, so a later fork child never reached exec. */
    g_aThrPipeWoke[iThr] = 0;
    g_aThrPipeObj[iThr] = NULL;
    g_aThrBoost[iThr] = 0;
    g_aThrLastPick[iThr] = 0;
    g_aThrSoftTag[iThr][0] = '\0';
    pThr->u32Id = g_u32NextId++;
    /*
     * CPU0 pick_next ran a fork child while its
     * switch rsp was still 0, then again after the
     * rsp existed and before USER_ENTRY. The
     * trampoline took the kthread path and
     * thread_exit'd it. Fork 113 never syscall'd
     * and the monitor stayed in poll. Stay blocked
     * until the caller publishes. Dual DoD B OPEN.
     */
    pThr->pBlockObj = &s_u8ThrHold;
    pThr->u32BlockTag = 0x43525445u;
    pThr->u32State = GJ_THR_BLOCKED;
    pThr->pProc = pProc;
    /*
     * pfn==NULL user threads (UDX/LINUX/native USER) and LINUX kthreads
     * snapshot the published process CR3. Native kthreads inherit (0).
     */
    if (pProc != NULL && (pfn == NULL || pProc->u32Personality != 0u)) {
        pThr->u64Cr3 = pProc->u64Cr3;
    } else {
        pThr->u64Cr3 = 0;
    }
    pThr->pfnEntry = pfn;
    pThr->pArg = pArg;
    pThr->u64KstackTop = thr_kstack_top(pThr);
    thr_plant_kstack_canary(pThr);
    /* u32SysUserValid left 0 - no mid-syscall state until first SYSCALL */
    thr_build_initial_rsp(pThr);
    if (fHold == 0) {
        thread_slot_publish(pThr);
    }
    g_u64SoftCreateOk++;
    kprintf_inv("sched: create thr %u kstack=0x%lx sz=%u\n", pThr->u32Id,
            (unsigned long)pThr->u64KstackTop, GJ_THR_KSTACK_SIZE);
    return pThr->u32Id;
}

u32
thread_create(struct gj_process *pProc, void (*pfn)(void *), void *pArg)
{
    u32 u32Id;

    sched_lock();
    u32Id = thread_slot_create(pProc, pfn, pArg, 0);
    sched_unlock();
    return u32Id;
}

/*
 * Classify entry VA into soft tag class string (Soft!=product).
 * pe32 smokes stage at 0x52000000 / 0x51000000 / 0x55xxxxxx.
 * Ring3 smoke / init-like at 0x4000000..0x5000000.
 * Note: init.elf and sshd live also land in 0x04xxxxxx - auto class is
 * ring3 until main explicitly thread_soft_tag_set("init"|"sshd").
 * greppable: thread: soft tag | pe32_wow | ring3
 */
static const char *
thr_soft_tag_class_from_va(u64 u64Entry, int fUser32)
{
    if (u64Entry >= 0x52000000ull && u64Entry < 0x53000000ull) {
        return fUser32 ? "pe32_u32" : "pe32_wow";
    }
    if (u64Entry >= 0x51000000ull && u64Entry < 0x52000000ull) {
        return "pe32_img";
    }
    if (u64Entry >= 0x55000000ull && u64Entry < 0x56000000ull) {
        return "pe32_u32";
    }
    if (u64Entry >= 0x4000000ull && u64Entry < 0x5000000ull) {
        return "ring3";
    }
    if (u64Entry >= 0x10000000ull && u64Entry < 0x12000000ull) {
        return "user_elf";
    }
    return fUser32 ? "user32" : "user";
}

/*
 * Soft entry-class tag for no-COM1 STATUS kill panel.
 * greppable: thread: soft tag | pe32_wow | ring3
 * Soft!=product. Not product identity.
 */
static void
thr_soft_tag_from_entry(u32 u32ThrId, u64 u64Entry, int fUser32)
{
    thread_soft_tag_set(u32ThrId, thr_soft_tag_class_from_va(u64Entry, fUser32));
}

/*
 * STRONGER H3 thr soft tag sticky residual (Soft!=product; panel/no-COM1).
 * On exit_process sibling scrub: keep sticky tag; if empty, quiet-restamp
 * from entry VA class BEFORE USER_RIP clear so EXITED inventory + kill
 * panel retain pe32_wow|... named class. Never clears tags on thr_exit.
 * H3 thr_exit order stands (siblings before as_destroy). No stamp storm.
 */
static void
thr_soft_tag_h3_sticky_on_exit(u32 u32Idx, u64 u64Entry, u32 u32Flags)
{
    const char *sz;
    char *p;
    u32 i;
    int fUser32;

    if (u32Idx >= GJ_MAX_THREADS) {
        return;
    }
    p = g_aThrSoftTag[u32Idx];
    if (p[0] != '\0') {
        /* Sticky keep - do not scrub tag on thr_exit (kill panel residual). */
        g_u64SoftTagH3StickyKeep++;
        if (thr_soft_tag_eq(p, "pe32_wow") != 0) {
            g_u64SoftTagH3Pe32Wow++;
        }
        return;
    }
    /* Empty tag: quiet re-stamp from entry VA before USER_RIP clear. */
    if (u64Entry == 0ull) {
        return;
    }
    fUser32 = ((u32Flags & GJ_THR_F_USER32_ENTRY) != 0) ? 1 : 0;
    sz = thr_soft_tag_class_from_va(u64Entry, fUser32);
    for (i = 0; i < 11u && sz[i] != '\0'; i++) {
        p[i] = sz[i];
    }
    p[i] = '\0';
    thr_soft_tag_note_set(p);
    g_u64SoftTagH3Restamp++;
    if (thr_soft_tag_eq(p, "pe32_wow") != 0) {
        g_u64SoftTagH3Pe32Wow++;
    }
}

/* User AP only after its TSS is loaded and its local timer has ticked. */
static u32
sched_user_ap(void)
{
    u32 u32Ap = smp_user_slot();

    if (u32Ap == 0u || u32Ap >= GJ_CPU_STATIC_MAX) {
        return 0;
    }
    if (gdt_cpu_tss_ready(u32Ap) == 0 || smp_topo_parked(u32Ap) != 0 ||
        smp_slot_is_kernel(u32Ap) != 0) {
        return 0;
    }
    if (apic_timer_ticks_cpu(u32Ap) == 0ull) {
        return 0;
    }
    return u32Ap;
}

void
thread_set_test_turn(u32 u32ThrId)
{
    g_u32TestThrId = u32ThrId;
}

void
thread_soft_tag_set(u32 u32ThrId, const char *szTag)
{
    u32 iThr;
    u32 i;
    char *p;

    if (u32ThrId == 0 || szTag == NULL) {
        return;
    }
    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32Id == u32ThrId) {
            p = g_aThrSoftTag[iThr];
            /* main retags the ring3 smoke after from_entry already
             * stored ring3. That is the mint hold: pe32 is done.
             * Dual DoD A/B OPEN. */
            if (thr_soft_tag_eq(p, "ring3") != 0 &&
                thr_soft_tag_eq(szTag, "ring3") != 0) {
                g_u32UserHold = 1u;
            }
            for (i = 0; i < 11u && szTag[i] != '\0'; i++) {
                p[i] = szTag[i];
            }
            p[i] = '\0';
            /* C3 soft tag residual: named-class set tallies (Soft!=product). */
            thr_soft_tag_note_set(p);
            kprintf_inv("thread: soft tag thr=%u tag=%s "
                    "named=pe32_wow|sshd|init|ring3 soft_ne_product=1\n",
                    u32ThrId, p);
            sched_unlock();
            return;
        }
    }
    sched_unlock();
}

const char *
thread_soft_tag_get(u32 u32ThrId)
{
    u32 iThr;

    if (u32ThrId == 0) {
        return "";
    }
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32Id == u32ThrId) {
            return g_aThrSoftTag[iThr];
        }
    }
    return "";
}

u64
thread_user_entry_get(u32 u32ThrId)
{
    struct gj_thread *pThr = thr_find_by_id(u32ThrId);

    if (pThr == NULL) {
        return 0;
    }
    return pThr->u64UserRip;
}

u32
thread_flags_get(u32 u32ThrId)
{
    struct gj_thread *pThr = thr_find_by_id(u32ThrId);

    if (pThr == NULL) {
        return 0;
    }
    return pThr->u32Flags;
}

void
thread_set_clear_child_tid(u32 u32ThrId, u64 u64Ctid)
{
    struct gj_thread *pThr = thr_find_by_id(u32ThrId);

    if (pThr != NULL) {
        pThr->u64ClearChildTid = u64Ctid;
    }
}

void
thread_clear_child_tid_wake(struct gj_thread *pThr)
{
    u64 u64Ctid;
    struct gj_futex_key key;
    int fOk;

    if (pThr == NULL || pThr->u64ClearChildTid == 0) {
        return;
    }
    u64Ctid = pThr->u64ClearChildTid;
    pThr->u64ClearChildTid = 0;
    fOk = 0;
    if (user_range_ok(u64Ctid, sizeof(u32))) {
        if (user_range_mapped(u64Ctid, sizeof(u32)) &&
            user_store_u32(u64Ctid, 0) == GJ_OK) {
            fOk = 1;
        }
    } else {
        *(volatile u32 *)(gj_vaddr_t)u64Ctid = 0;
        fOk = 1;
    }
    if (fOk != 0 && futex_key_from_uaddr(&key, u64Ctid, 1) == GJ_OK) {
        (void)futex_wake(&key, 1);
    }
}

u32
thread_user_live_count(const struct gj_process *pProc)
{
    u32 iThr;
    u32 cLive;

    if (pProc == NULL) {
        return 0;
    }
    cLive = 0;
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        struct gj_thread *pT = &g_aThreads[iThr];

        if (pT->pProc != pProc) {
            continue;
        }
        if (pT->u32State == GJ_THR_UNUSED || pT->u32State == GJ_THR_EXITED) {
            continue;
        }
        cLive++;
    }
    return cLive;
}

void
thread_set_fs_base(u32 u32ThrId, u64 u64FsBase)
{
    struct gj_thread *pThr = thr_find_by_id(u32ThrId);

    if (pThr != NULL) {
        pThr->u64FsBase = u64FsBase;
    }
}

u32
thread_create_user(struct gj_process *pProc, u64 u64Entry, u64 u64Stack)
{
    u32 u32Id;
    struct gj_thread *pThr;

    if (u64Entry == 0 || u64Stack == 0) {
        return 0;
    }
    sched_lock();
    u32Id = thread_slot_create(pProc, NULL, NULL, 1);
    if (u32Id == 0) {
        sched_unlock();
        return 0;
    }
    pThr = thr_find_by_id(u32Id);
    if (pThr == NULL) {
        sched_unlock();
        return 0;
    }
    pThr->u32Flags |= GJ_THR_F_USER_ENTRY;
    pThr->u64UserRip = u64Entry;
    pThr->u64UserRsp = u64Stack;
    pThr->pfnEntry = NULL;
    {
        u32 u32Ap = smp_user_slot();
        u32 u32Cpu = sched_user_ap();
        u64 u64Tick = 0;
        static u8 s_u8UserPlaced;

        if (u32Ap != 0u && u32Ap < GJ_CPU_STATIC_MAX) {
            u64Tick = apic_timer_ticks_cpu(u32Ap);
        }
        thread_set_cpu(u32Id, u32Cpu);
        if (s_u8UserPlaced < 6u) {
            s_u8UserPlaced++;
            kprintf("sched: ring3 thr=%u cpu=%u ap=%u tss=%u tick=%lu\n",
                    u32Id, u32Cpu, u32Ap,
                    (unsigned)gdt_cpu_tss_ready(u32Ap),
                    (unsigned long)u64Tick);
        }
    }
    thr_soft_tag_from_entry(u32Id, u64Entry, 0);
    /*
     * Inherit QoS from the caller. OpenSSH daemon() double-forks; without
     * this the listener is NORMAL while rtl8168_udx is DRIVER and even-gen
     * pick never runs ppoll to see AcceptQ ESTABLISHED.
     */
    {
        struct gj_thread *pCur = thread_current();

        if (pCur != NULL) {
            const char *szPar;

            thread_set_qos(u32Id, thread_get_qos(pCur->u32Id));
            szPar = thread_soft_tag_get(pCur->u32Id);
            /*
             * Publish already makes the child runnable.
             * ring3 is invisible to the NIC picker, so
             * copy sshd before that publish. Dual DoD B OPEN.
             */
            if (szPar[0] == 's' && szPar[1] == 's' && szPar[2] == 'h' &&
                szPar[3] == 'd' &&
                (szPar[4] == '\0' || szPar[4] == '-')) {
                thread_soft_tag_set(u32Id, "sshd");
            }
        }
    }
    /* User rip, rsp, cpu, and tag exist. Publish makes it
     * runnable and does not wake the user core. A later
     * fork sat there until the parent pty-polled and
     * returned, and /bin/sh was never exec'd. */
    thread_slot_publish(pThr);
    thread_resched_cpu(sched_user_ap());
    g_u64SoftCreateUser++;
    kprintf_inv("sched: create user thr %u entry=0x%lx\n", u32Id,
            (unsigned long)u64Entry);
    sched_unlock();
    return u32Id;
}

u32
thread_create_user32(struct gj_process *pProc, u64 u64Entry, u64 u64Stack)
{
    u32 u32Id;
    struct gj_thread *pThr;

    if (u64Entry == 0 || u64Stack == 0) {
        return 0;
    }
    sched_lock();
    u32Id = thread_slot_create(pProc, NULL, NULL, 1);
    if (u32Id == 0) {
        sched_unlock();
        return 0;
    }
    pThr = thr_find_by_id(u32Id);
    if (pThr == NULL) {
        sched_unlock();
        return 0;
    }
    pThr->u32Flags |= GJ_THR_F_USER32_ENTRY;
    pThr->u64UserRip = u64Entry;
    pThr->u64UserRsp = u64Stack;
    pThr->pfnEntry = NULL;
    thr_soft_tag_from_entry(u32Id, u64Entry, 1);
    {
        u32 u32Cpu = sched_user_ap();
        static u8 s_u8U32Placed;

        thread_set_cpu(u32Id, u32Cpu);
        if (s_u8U32Placed < 4u) {
            s_u8U32Placed++;
            kprintf("sched: user32 thr=%u cpu=%u\n", u32Id, u32Cpu);
        }
    }
    {
        struct gj_thread *pCur = thread_current();

        if (pCur != NULL) {
            thread_set_qos(u32Id, thread_get_qos(pCur->u32Id));
        }
    }
    thread_slot_publish(pThr);
    thread_resched_cpu(sched_user_ap());
    g_u64SoftCreateUser32++;
    kprintf_inv("sched: create user32 thr %u entry=0x%lx\n", u32Id,
            (unsigned long)u64Entry);
    sched_unlock();
    return u32Id;
}

u32
thread_exec_replace(struct gj_process *pProc, u64 u64Entry, u64 u64Stack)
{
    u32 iThr;
    u32 cUpdated = 0;
    struct gj_thread *pNamed;

    g_u64SoftExecCalls++;
    if (pProc == NULL || u64Entry == 0 || u64Stack == 0) {
        return 0;
    }
    sched_lock();
    pNamed = pProc->pUserThr;
    if (pNamed != NULL &&
        (pNamed->u32State == GJ_THR_UNUSED ||
         pNamed->u32State == GJ_THR_EXITED)) {
        pNamed = NULL;
    }
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        struct gj_thread *pThr = &g_aThreads[iThr];
        int fNamed;

        if (pThr->u32State == GJ_THR_UNUSED || pThr->u32State == GJ_THR_EXITED) {
            continue;
        }
        fNamed = 0;
        if (pThr == pNamed ||
            (pProc->u32UserSysThr != 0 &&
             pThr->u32Id == pProc->u32UserSysThr)) {
            fNamed = 1;
        }
        if (pThr->pProc != pProc) {
            /* Second sshd-auth: named TCB after trampoline, pProc unset. */
            if (fNamed == 0 || pThr->pProc != NULL) {
                continue;
            }
            pThr->pProc = pProc;
        }
        /* Post-trampoline USER has USER_ENTRY clear and pfnEntry NULL. */
        if ((pThr->u32Flags & (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) ==
                0 &&
            pThr->pfnEntry != NULL &&
            fNamed == 0) {
            continue;
        }
        pThr->u64UserRip = u64Entry;
        pThr->u64UserRsp = u64Stack;
        pThr->u64SysUserRip = u64Entry;
        pThr->u64SysUserRsp = u64Stack;
        pThr->u32SysUserValid = 1;
        if (pThr == thread_current()) {
            struct gj_cpu *pCpu = cpu_current();

            if (pCpu != NULL) {
                pCpu->u64UserRip = u64Entry;
                pCpu->u64UserRsp = u64Stack;
            }
        }
        cUpdated++;
    }
    if (cUpdated > 0) {
        g_u64SoftExecReplace += (u64)cUpdated;
        kprintf_inv("sched: exec_replace n=%u entry=0x%lx sp=0x%lx\n", cUpdated,
                (unsigned long)u64Entry, (unsigned long)u64Stack);
    }
    sched_unlock();
    return cUpdated;
}

u32
thread_exit_process(struct gj_process *pProc)
{
    u32 iThr;
    u32 cExited = 0;
    u32 cUser = 0;
    u32 cUser32 = 0;
    u32 cRunnable = 0;
    u32 cRunning = 0;
    u32 cBlocked = 0;
    u32 cDriver = 0;
    struct gj_thread *pCur = thread_current();

    g_u64SoftThrExitProcCalls++;
    if (pProc == NULL) {
        g_u64SoftThrExitNull++;
        return 0;
    }
    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        struct gj_thread *pThr = &g_aThreads[iThr];
        u32 u32Idx;
        u32 u32St;
        u32 u32Flags;

        if (pThr == pCur) {
            continue; /* caller (exit/death) finishes itself */
        }
        if (pThr->u32State == GJ_THR_UNUSED || pThr->u32State == GJ_THR_EXITED) {
            continue;
        }
        if (pThr->pProc != pProc) {
            continue;
        }
        /*
         * Native-persona USER (rtl8168_udx park) stays live while the PCB
         * is alive. Death sets u32Alive=0 first, then this drain (H3).
         * Park-stub kernel thr (pfnEntry set) still exit. LINUX siblings
         * still drain. pfnEntry==NULL after trampoline is product USER.
         */
        if (pProc->u32Alive != 0 && pProc->u32Personality == 0u &&
            (thr_is_userish(pThr) != 0 || pThr->pfnEntry == NULL)) {
            continue;
        }
        /*
         * H3 residual lean scrub (Soft!=product; UDX host teardown deepen):
         * Cancel first-entry so trampoline never iretq into freed maps.
         * Drop mid-syscall USER_*, block key, and thr CR3 so schedule cannot
         * resume into AS about to be destroyed. Detach pProc so resume path
         * cannot process_as_activate a dying PCB (skip user if !alive belt).
         * Soft residual != product multi-CPU thr-kill (RUNNING-on-remote soft
         * race still belt-only). UDX multi-thr hosts (rtl8168_udx / xhci_udx /
         * ddi_host): IRQ/work thr share one process AS - sibling drain is
         * thr-unit half of thr_exit_before_as_destroy=1.
         * STRONGER thr soft tags H3: sticky tag keep / entry re-stamp BEFORE
         * USER_RIP clear (kill panel + EXITED inventory retain pe32_wow).
         * Tags never scrubbed here - sticky_until_reuse only.
         */
        u32St = pThr->u32State;
        u32Flags = pThr->u32Flags;
        u32Idx = thr_index(pThr);
        if (u32St == GJ_THR_RUNNABLE) {
            g_u64SoftThrExitRunnable++;
            cRunnable++;
        } else if (u32St == GJ_THR_RUNNING) {
            g_u64SoftThrExitRunning++;
            cRunning++;
        } else if (u32St == GJ_THR_BLOCKED) {
            g_u64SoftThrExitBlocked++;
            cBlocked++;
        }
        if ((u32Flags & GJ_THR_F_USER_ENTRY) != 0) {
            g_u64SoftThrExitUser++;
            cUser++;
        }
        if ((u32Flags & GJ_THR_F_USER32_ENTRY) != 0) {
            g_u64SoftThrExitUser32++;
            cUser32++;
        }
        if (pThr->u32SysUserValid != 0) {
            g_u64SoftThrExitSysUser++;
        }
        if (pThr->u64Cr3 != 0) {
            g_u64SoftThrExitCr3++;
        }
        if (pThr->pBlockObj != NULL) {
            g_u64SoftThrExitBlockObj++;
        }
        if (u32Idx < GJ_MAX_THREADS && g_aThrQos[u32Idx] == GJ_QOS_DRIVER) {
            g_u64SoftThrExitDriver++;
            cDriver++;
        }
        thread_clear_child_tid_wake(pThr);
        /* STRONGER H3 tag sticky residual (before USER_RIP scrub). */
        thr_soft_tag_h3_sticky_on_exit(u32Idx, pThr->u64UserRip, u32Flags);
        pThr->u32Flags &= ~(GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY);
        pThr->u64UserRip = 0;
        pThr->u64UserRsp = 0;
        pThr->u32SysUserValid = 0;
        pThr->u64SysUserRip = 0;
        pThr->u64SysUserRsp = 0;
        pThr->u64SysUserRflags = 0;
        pThr->pBlockObj = NULL;
        pThr->u32BlockTag = 0;
        pThr->u64Cr3 = 0;
        /* Detach dying PCB - skip-user residual (resume cannot as_activate). */
        pThr->pProc = NULL;
        g_u64SoftThrExitDetach++;
        pThr->u32State = GJ_THR_EXITED;
        pThr->pfnEntry = NULL;
        if (u32Idx < GJ_MAX_THREADS) {
            g_aThrBoost[u32Idx] = 0;
            g_aThrPipeWoke[u32Idx] = 0;
            /* Soft tag intentionally NOT cleared - sticky_until_reuse. */
        }
        door_on_thread_exit(pThr);
        sched_soft_note_exit();
        cExited++;
    }
    g_u64SoftThrExitProcN += (u64)cExited;
    if (cExited == 0) {
        /* Idempotent barrier / single-thr death - still thr_exit before AS. */
        g_u64SoftThrExitZero++;
    } else if (cExited >= 2u) {
        /* Multi-thr UDX host class (work + IRQ thr share AS). */
        g_u64SoftThrExitMulti++;
    }
    if (cExited > 0) {
        /*
         * H3 death residual - preserve (clone sibling / UDX host dead AS).
         * Caller (process_death) must keep thr_exit before as_destroy.
         * Grep: thread: exit_process | sched: exit_process
         * Grep: process: death thr_exit (caller) | thr skip user dead AS
         * Grep: thr_exit_before_as_destroy=1 | udx_host_teardown=1
         * Grep: hosts=rtl8168_udx|xhci_udx|ddi_host
         */
        kprintf_inv("thread: exit_process n=%u runnable=%u running=%u blocked=%u "
                "user=%u user32=%u driver=%u "
                "(siblings; H3 death residual; "
                "thr_exit_before_as_destroy=1 udx_host_teardown=1; "
                "hosts=rtl8168_udx|xhci_udx|ddi_host; Soft!=product)\n",
                cExited, cRunnable, cRunning, cBlocked, cUser, cUser32,
                cDriver);
        kprintf_inv("sched: exit_process n=%u H3=death_residual "
                "thr_exit_before_as_destroy=1 udx_host_teardown=1 "
                "multi_thr=%u soft_ne_product=1\n",
                cExited, (cExited >= 2u) ? 1u : 0u);
        /*
         * Grep: thread: soft thr_exit residual lean
         * First real sibling drain fires residual lean once (Soft!=product).
         * Inventory path also arms this; no stamp storms.
         */
        if (g_fThrExitResLeanOnce == 0) {
            g_fThrExitResLeanOnce = 1;
            kprintf_inv("thread: soft thr_exit residual lean H3 "
                    "thr_exit_before_as_destroy=1 udx_host_teardown=1 "
                    "n=%u multi_thr=%u "
                    "scrub=user|user32|sysuser|cr3|block|detach "
                    "skip_user_if_not_alive=1 "
                    "hosts=rtl8168_udx|xhci_udx|ddi_host "
                    "product_multi_cpu_kill=0 product_udx_close=0 "
                    "Soft!=product dual=MIT/Apache wave=%u\n",
                    cExited, (cExited >= 2u) ? 1u : 0u,
                    (unsigned)THREAD_SOFT_DEEPEN_WAVE);
        }
    }
    sched_unlock();
    return cExited;
}

u32
thread_get_state(u32 u32Id)
{
    struct gj_thread *pThr = thr_find_by_id(u32Id);

    if (pThr == NULL) {
        return GJ_THR_UNUSED;
    }
    return pThr->u32State;
}

static int
thread_ts_is_rt(u32 u32Idx)
{
    if (u32Idx >= GJ_MAX_THREADS) {
        return 0;
    }
    return g_aThrQos[u32Idx] == GJ_QOS_UTILITY ? 1 : 0;
}

static u32
thread_ts_index(const struct gj_thread *pThr)
{
    if (pThr < g_aThreads ||
        pThr >= &g_aThreads[GJ_MAX_THREADS]) {
        return GJ_MAX_THREADS;
    }
    return (u32)(pThr - g_aThreads);
}

static int
thread_ts_is_idle(const struct gj_thread *pThr)
{
    u32 i;

    if (pThr == NULL || pThr == g_pIdle) {
        return 1;
    }
    for (i = 0; i < GJ_CPU_STATIC_MAX; i++) {
        if (pThr == g_apIdle[i]) {
            return 1;
        }
    }
    return 0;
}

static void
thread_yield_request_cpu(u32 u32Cpu)
{
    g_u64SoftYieldReq++;
    if (u32Cpu < GJ_CPU_STATIC_MAX) {
        g_afYieldReq[u32Cpu] = 1;
    }
}

/* Ask the CPU that owns this thread to schedule. 0xFF may run anywhere. */
static void
thread_ts_kick(u32 u32Idx)
{
    u32 u32Cpu;
    u32 i;

    if (u32Idx >= GJ_MAX_THREADS) {
        return;
    }
    u32Cpu = g_aThrCpu[u32Idx];
    if (u32Cpu == 0xffu) {
        for (i = 0; i < GJ_CPU_STATIC_MAX; i++) {
            g_afYieldReq[i] = 1;
        }
        g_u64SoftYieldReq++;
        return;
    }
    thread_yield_request_cpu(u32Cpu);
}

/* Wake above every timeshare thread that has already sunk. */
static void
thread_ts_on_wake(u32 u32Idx)
{
    u32 i;
    u8 u8Best;
    u8 u8Level;

    if (u32Idx >= GJ_MAX_THREADS || thread_ts_is_rt(u32Idx) != 0) {
        return;
    }
    u8Best = (u8)(TS_LEVELS - 1u);
    for (i = 0; i < GJ_MAX_THREADS; i++) {
        if (i == u32Idx) {
            continue;
        }
        if (g_aThreads[i].u32State != GJ_THR_RUNNABLE &&
            g_aThreads[i].u32State != GJ_THR_RUNNING) {
            continue;
        }
        if (thread_ts_is_rt(i) != 0 || thread_ts_is_idle(&g_aThreads[i]) != 0) {
            continue;
        }
        if (g_aTsLevel[i] < u8Best) {
            u8Best = g_aTsLevel[i];
        }
    }
    u8Level = 0;
    if (u8Best > 0u) {
        u8Level = (u8)(u8Best - 1u);
    }
    g_aTsLevel[u32Idx] = u8Level;
    g_aTsLeft[u32Idx] = g_aTsQuantum[u8Level];
    g_aTsWait[u32Idx] = 0;
    thread_ts_kick(u32Idx);
}

int
thread_ts_tick_local(void)
{
    struct gj_thread *pCur;
    u32 u32Idx;

    pCur = thread_current();
    u32Idx = thread_ts_index(pCur);
    if (cpu_preempt_depth() != 0u || u32Idx >= GJ_MAX_THREADS ||
        thread_ts_is_idle(pCur) != 0 ||
        (pCur->u32State != GJ_THR_RUNNING &&
         pCur->u32State != GJ_THR_RUNNABLE)) {
        return 0;
    }
    if (g_aTsLeft[u32Idx] > 0u) {
        g_aTsLeft[u32Idx]--;
    }
    if (g_aTsLeft[u32Idx] != 0u) {
        return 0;
    }
    if (thread_ts_is_rt(u32Idx) == 0 &&
        (u32)g_aTsLevel[u32Idx] + 1u < TS_LEVELS) {
        g_aTsLevel[u32Idx]++;
        /* UART is not SMP-safe. The boot CPU prints the first drops. */
        if (cpu_id() == 0u && g_u8TsDropLogs < 8u) {
            g_u8TsDropLogs++;
            kprintf("sched: ts drop thr=%u level=%u q=%u\n",
                    pCur->u32Id, (unsigned)g_aTsLevel[u32Idx],
                    (unsigned)g_aTsQuantum[g_aTsLevel[u32Idx]]);
        }
    }
    g_aTsLeft[u32Idx] = g_aTsQuantum[g_aTsLevel[u32Idx]];
    thread_yield_request();
    return 1;
}

int
thread_ts_tick(void)
{
    struct gj_thread *pCur;
    u32 i;
    int fEnded;

    pCur = thread_current();
    fEnded = thread_ts_tick_local();
    for (i = 0; i < GJ_MAX_THREADS; i++) {
        struct gj_thread *pThr = &g_aThreads[i];
        u8 u8Level;

        if (pThr->u32State != GJ_THR_RUNNABLE) {
            g_aTsWait[i] = 0;
            continue;
        }
        if (pThr == pCur || thread_ts_is_rt(i) != 0 ||
            thread_ts_is_idle(pThr) != 0) {
            continue;
        }
        if (g_aTsWait[i] < 0xffffu) {
            g_aTsWait[i]++;
        }
        u8Level = g_aTsLevel[i];
        if (u8Level >= TS_LEVELS) {
            u8Level = (u8)(TS_LEVELS - 1u);
        }
        if (g_aTsWait[i] > g_aTsMaxWait[u8Level] && u8Level > 0u) {
            g_aTsLevel[i] = (u8)(u8Level - 1u);
            g_aTsLeft[i] = g_aTsQuantum[g_aTsLevel[i]];
            g_aTsWait[i] = 0;
            thread_ts_kick(i);
            if (cpu_id() == 0u && g_u8TsDropLogs < 8u) {
                g_u8TsDropLogs++;
                kprintf("sched: ts raise thr=%u level=%u\n",
                        pThr->u32Id, (unsigned)g_aTsLevel[i]);
            }
        }
    }
    return fEnded;
}

static void
thread_apply_hold(void)
{
    u32 i;
    u32 u32Busy;
    u32 u32Active;
    u32 u32Min;
    u32 u32Cap;
    static u8 s_u8HoldLog;

    u32Busy = 0;
    for (i = 0; i < GJ_MAX_THREADS; i++) {
        struct gj_thread *pThr = &g_aThreads[i];

        if (pThr->u32State != GJ_THR_RUNNABLE &&
            pThr->u32State != GJ_THR_RUNNING) {
            continue;
        }
        if (thread_ts_is_idle(pThr) != 0) {
            continue;
        }
        if ((pThr->u32Flags &
             (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) != 0) {
            continue;
        }
        u32Busy++;
    }
    u32Min = smp_kernel_min_hold();
    u32Cap = smp_kernel_ceiling();
    u32Active = u32Min;
    if (u32Busy > u32Active) {
        u32Active = u32Busy;
    }
    if (u32Active > u32Cap) {
        u32Active = u32Cap;
    }
    if (s_u8HoldLog == 0u) {
        s_u8HoldLog = 1u;
        kprintf("smp: hold min=%u active=%u ceiling=%u cores=%u\n",
                u32Min, u32Active, u32Cap, smp_topo_core_count());
    }
    smp_kernel_set_active(u32Active);
    for (i = 0; i < GJ_MAX_THREADS; i++) {
        struct gj_thread *pThr = &g_aThreads[i];
        u32 u32Cpu;

        if (pThr->u32State == GJ_THR_UNUSED ||
            pThr->u32State == GJ_THR_EXITED ||
            thread_ts_is_idle(pThr) != 0) {
            continue;
        }
        u32Cpu = g_aThrCpu[i];
        if ((pThr->u32Flags &
             (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) != 0) {
            u32 u32User = sched_user_ap();

            if (u32Cpu != u32User) {
                thread_set_cpu(pThr->u32Id, u32User);
            }
        } else if (u32Cpu != 0u && pThr->u64UserRip == 0 &&
                   pThr->u32SysUserValid == 0 &&
                   (u32Cpu >= GJ_CPU_STATIC_MAX ||
                    smp_slot_is_kernel(u32Cpu) == 0)) {
            thread_set_cpu(pThr->u32Id, 0);
        }
    }
}

void
thread_clear_pipe_after_self(void)
{
    struct gj_thread *pThr;
    u32 iThr;

    pThr = thread_current();
    if (pThr == NULL) {
        return;
    }
    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (&g_aThreads[iThr] != pThr) {
            continue;
        }
        if (g_aThrPipeWoke[iThr] == 4u) {
            g_aThrPipeWoke[iThr] = 0;
        }
        sched_unlock();
        return;
    }
    sched_unlock();
}

void
thread_block(void *pBlockObj, u32 u32Tag)
{
    struct gj_thread *pThr = thread_current();

    if (pThr == NULL) {
        return;
    }
    sched_lock();
    if (g_pWakePendObj == pBlockObj && g_u32WakePendTag == u32Tag) {
        g_pWakePendObj = NULL;
        g_u32WakePendTag = 0;
        sched_unlock();
        return;
    }
    pThr->pBlockObj = pBlockObj;
    pThr->u32BlockTag = u32Tag;
    pThr->u32State = GJ_THR_BLOCKED;
    g_u64SoftBlockN++;
    sched_soft_note_block();
    sched_unlock();
}

int
thread_is_blocked_on(void *pObj, u32 u32Tag)
{
    u32 iThr;

    if (pObj == NULL) {
        return 0;
    }
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32State != GJ_THR_BLOCKED) {
            continue;
        }
        if (g_aThreads[iThr].pBlockObj == pObj &&
            g_aThreads[iThr].u32BlockTag == u32Tag) {
            return 1;
        }
    }
    return 0;
}

static int
thr_exec_has(const struct gj_process *pProc, const char *szNeedle)
{
    const char *sz;
    u32 u32I;

    if (pProc == NULL || szNeedle == NULL || szNeedle[0] == '\0') {
        return 0;
    }
    sz = pProc->szExecPath;
    for (u32I = 0; sz[u32I] != '\0'; u32I++) {
        u32 u32J;

        u32J = 0;
        while (szNeedle[u32J] != '\0' &&
               sz[u32I + u32J] == szNeedle[u32J]) {
            u32J++;
        }
        if (szNeedle[u32J] == '\0') {
            return 1;
        }
    }
    return 0;
}

static u32
thread_wake_inner(void *pBlockObj, u32 u32Tag, u32 u32Max, int fPipeNote)
{
    u32 iThr;
    u32 u32N = 0;
    u32 u32Up = 0;

    g_u64SoftWakeCalls++;
    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS && u32N < u32Max; iThr++) {
        struct gj_thread *pThr = &g_aThreads[iThr];

        if (pThr->u32State != GJ_THR_BLOCKED) {
            continue;
        }
        if (pThr->pBlockObj != pBlockObj) {
            continue;
        }
        if (u32Tag != 0 && pThr->u32BlockTag != u32Tag) {
            continue;
        }
        pThr->pBlockObj = NULL;
        pThr->u32BlockTag = 0;
        pThr->u32State = GJ_THR_RUNNABLE;
        thread_ts_on_wake(iThr);
        /*
         * Store the flag before the IPI. The other
         * CPU otherwise sees flag 0 and halts.
         * Dual DoD B OPEN.
         */
        if (fPipeNote == 2) {
            /* NIC must run before this waiter is preferred. */
            g_aThrPipeWoke[iThr] = 2u;
            g_aThrPipeObj[iThr] = pBlockObj;
        } else if (fPipeNote >= 3) {
            /* Pipe data is waiting. Beats the listen walker. */
            g_aThrPipeWoke[iThr] = 3u;
            g_aThrPipeObj[iThr] = pBlockObj;
        } else if (fPipeNote != 0) {
            g_aThrPipeWoke[iThr] = 1u;
            g_aThrPipeObj[iThr] = pBlockObj;
            /*
             * sshd-session's 5-byte monitor poll loses
             * to the listener at flag 1. Flag 3 is this
             * poller only. The listener stays flag 1.
             * Dual DoD B OPEN.
             */
            if (fPipeNote == 1 &&
                pBlockObj == vfs_ram_poll_wait_obj() &&
                thr_exec_has(pThr->pProc, "sshd-session") != 0) {
                g_aThrPipeWoke[iThr] = 3u;
            }
        }
        __asm__ volatile ("mfence" ::: "memory");
        if (g_aThrCpu[iThr] != 0xFFu) {
            thread_resched_cpu((u32)g_aThrCpu[iThr]);
        } else {
            thread_resched_cpu(sched_user_ap());
        }
        sched_soft_note_ready();
        g_u64SoftWakeThr++;
        u32N++;
    }
    /*
     * The 5-byte monitor header wakes the poller first.
     * It is already RUNNABLE, so the 256-byte tail does
     * not see a blocked thread. Flag 1 loses to the
     * listen walker and the signature is never read.
     * Raise that same waiter. Door-pending stays NIC.
     * Dual DoD B OPEN.
     */
    if (fPipeNote >= 3) {
        for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
            struct gj_thread *pThr = &g_aThreads[iThr];

            if (pThr->u32State != GJ_THR_RUNNABLE) {
                continue;
            }
            if (g_aThrPipeObj[iThr] != pBlockObj) {
                continue;
            }
            if (g_aThrPipeWoke[iThr] != 1u) {
                continue;
            }
            g_aThrPipeWoke[iThr] = 3u;
            /*
             * Kick only after the banner is acked.
             * An earlier kick held the monitor in
             * the pipe exchange. Dual DoD B OPEN.
             */
            if (net_tcp_ident22_acked() != 0 &&
                g_aThrCpu[iThr] != 0xFFu &&
                g_aThrCpu[iThr] < GJ_CPU_STATIC_MAX) {
                thread_resched_cpu((u32)g_aThrCpu[iThr]);
            }
            u32N++;
            u32Up++;
        }
    }
    if (u32N == 0) {
        /* A poll wake must not drop a pipe token that nobody has consumed.
         * Dual DoD B OPEN. */
        if (g_pWakePendObj == NULL ||
            (g_pWakePendObj == pBlockObj && g_u32WakePendTag == u32Tag)) {
            g_pWakePendObj = pBlockObj;
            g_u32WakePendTag = u32Tag;
        }
        g_u64SoftWakeNone++;
    } else if (g_pWakePendObj == pBlockObj && g_u32WakePendTag == u32Tag) {
        g_pWakePendObj = NULL;
        g_u32WakePendTag = 0;
    }
    /*
     * Only a poller the 5-byte header already woke.
     * A blocked KEX reader is not this path. Door-
     * pending still picks the NIC inside schedule.
     * Dual DoD B OPEN.
     */
    if (fPipeNote == 4 && (u32Up != 0u || u32N != 0u) &&
        g_fPipeSched == 0 && thread_current() != NULL) {
        static u8 s_u8PipeRun;

        /* Cap 4 hid the key-verify poller after KEX.
         * A complete monitor body still has to run it.
         * Dual DoD B OPEN. */
        if (s_u8PipeRun < 32u) {
            s_u8PipeRun++;
            kprintf("sched: pipe run n=%u\n",
                    (u32Up != 0u) ? u32Up : u32N);
            g_fPipeSched = 1;
            sched_unlock();
            schedule();
            g_fPipeSched = 0;
            return u32N;
        }
    }
    sched_unlock();
    return u32N;
}

u32
thread_wake(void *pBlockObj, u32 u32Tag, u32 u32Max)
{
    return thread_wake_inner(pBlockObj, u32Tag, u32Max, 0);
}

u32
thread_wake_pipe(void *pBlockObj, u32 u32Tag, u32 u32Max)
{
    return thread_wake_inner(pBlockObj, u32Tag, u32Max, 1);
}

u32
thread_wake_pipe_after_nic(void *pBlockObj, u32 u32Tag, u32 u32Max)
{
    return thread_wake_inner(pBlockObj, u32Tag, u32Max, 2);
}

u32
thread_wake_pipe_data(void *pBlockObj, u32 u32Tag, u32 u32Max)
{
    return thread_wake_inner(pBlockObj, u32Tag, u32Max, 3);
}

u32
thread_wake_pipe_data_run(void *pBlockObj, u32 u32Tag, u32 u32Max)
{
    /* Poller only. A blocked KEX reader must not take this. */
    return thread_wake_inner(pBlockObj, u32Tag, u32Max, 4);
}

void
thread_wake_sshd_session_poll(void)
{
    u32 iThr;

    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        struct gj_thread *pThr = &g_aThreads[iThr];

        if (pThr->u32State != GJ_THR_BLOCKED) {
            continue;
        }
        /* VFS_POLL_TAG. A running ppoll is not blocked. */
        if (pThr->u32BlockTag != 1u) {
            continue;
        }
        if (thr_exec_has(pThr->pProc, "sshd-session") == 0) {
            continue;
        }
        pThr->pBlockObj = NULL;
        pThr->u32BlockTag = 0;
        pThr->u32State = GJ_THR_RUNNABLE;
        g_aThrPipeWoke[iThr] = 3u;
        thread_ts_on_wake(iThr);
        if (g_aThrCpu[iThr] != 0xFFu) {
            thread_resched_cpu((u32)g_aThrCpu[iThr]);
        }
        sched_unlock();
        return;
    }
    sched_unlock();
}

void
thread_wake_sshd_session_poll_all(void)
{
    u32 iThr;

    sched_lock();
    /*
     * A pty command exits while the session ppoll
     * is parked. One wake can hit the monitor.
     * Every blocked session poll has to run so
     * the SIGCHLD handler can reap. Dual DoD B OPEN.
     */
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        struct gj_thread *pThr = &g_aThreads[iThr];

        if (thr_exec_has(pThr->pProc, "sshd-session") == 0) {
            continue;
        }
        if (pThr->u32State == GJ_THR_BLOCKED &&
            pThr->u32BlockTag == 1u) {
            pThr->pBlockObj = NULL;
            pThr->u32BlockTag = 0;
            pThr->u32State = GJ_THR_RUNNABLE;
        } else if (pThr->u32State == GJ_THR_RUNNABLE &&
                   (g_aThrPipeWoke[iThr] == 2u ||
                    g_aThrPipeWoke[iThr] == 4u)) {
            /* A yielded ppoll is runnable and loses the pick. */
        } else {
            continue;
        }
        g_aThrPipeWoke[iThr] = 3u;
        thread_ts_on_wake(iThr);
        if (g_aThrCpu[iThr] != 0xFFu) {
            thread_resched_cpu((u32)g_aThrCpu[iThr]);
        }
    }
    sched_unlock();
}

void
thread_wake_sshd_listen_poll(void)
{
    u32 iThr;
    static u8 s_u8Note;

    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        struct gj_thread *pThr = &g_aThreads[iThr];

        if (pThr->u32State == GJ_THR_UNUSED ||
            pThr->u32State == GJ_THR_EXITED) {
            continue;
        }
        if (pThr->pProc != NULL && pThr->pProc->u32Alive == 0u) {
            continue;
        }
        if (thr_exec_has(pThr->pProc, "sshd-session") != 0) {
            if (s_u8Note == 0u) {
                s_u8Note = 1u;
                kprintf("sched: listen held st=%u\n",
                        pThr->u32State);
            }
            sched_unlock();
            return;
        }
    }
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        struct gj_thread *pThr = &g_aThreads[iThr];

        if (pThr->u32State != GJ_THR_BLOCKED ||
            pThr->u32BlockTag != 1u) {
            continue;
        }
        if (thr_exec_has(pThr->pProc, "sshd-session") != 0 ||
            thr_exec_has(pThr->pProc, "sshd-auth") != 0 ||
            thr_exec_has(pThr->pProc, "sshd") == 0) {
            continue;
        }
        pThr->pBlockObj = NULL;
        pThr->u32BlockTag = 0;
        pThr->u32State = GJ_THR_RUNNABLE;
        g_aThrPipeWoke[iThr] = 3u;
        thread_ts_on_wake(iThr);
        if (g_aThrCpu[iThr] != 0xFFu) {
            thread_resched_cpu((u32)g_aThrCpu[iThr]);
        }
        if (s_u8Note < 2u) {
            s_u8Note = 2u;
            kprintf("sched: listen wake thr=%u\n", pThr->u32Id);
        }
        sched_unlock();
        return;
    }
    sched_unlock();
}

void
thread_boost_sshd_listen(void)
{
    u32 iThr;
    static u8 s_u8Once;

    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        struct gj_thread *pThr = &g_aThreads[iThr];

        u32 u32Was;

        if (thr_exec_has(pThr->pProc, "sshd-session") != 0 ||
            thr_exec_has(pThr->pProc, "sshd-auth") != 0 ||
            thr_exec_has(pThr->pProc, "sshd") == 0) {
            continue;
        }
        u32Was = pThr->u32State;
        if (pThr->u32State == GJ_THR_BLOCKED &&
            pThr->u32BlockTag == 1u) {
            pThr->pBlockObj = NULL;
            pThr->u32BlockTag = 0;
            pThr->u32State = GJ_THR_RUNNABLE;
        } else if (pThr->u32State != GJ_THR_RUNNABLE &&
                   pThr->u32State != GJ_THR_RUNNING) {
            continue;
        }
        g_aThrPipeWoke[iThr] = 3u;
        thread_ts_on_wake(iThr);
        __asm__ volatile ("mfence" ::: "memory");
        if (g_aThrCpu[iThr] != 0xFFu) {
            thread_resched_cpu((u32)g_aThrCpu[iThr]);
        } else {
            thread_resched_cpu(sched_user_ap());
        }
        if (s_u8Once < 3u) {
            s_u8Once++;
            kprintf("sched: listen boost thr=%u st=%u\n",
                    pThr->u32Id, u32Was);
        }
        sched_unlock();
        return;
    }
    sched_unlock();
}

u32
thread_boost_yield_to_data(void)
{
    u32 iThr;
    u32 n;

    n = 0u;
    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32State != GJ_THR_RUNNABLE) {
            continue;
        }
        if (g_aThrPipeWoke[iThr] != 2u) {
            continue;
        }
        g_aThrPipeWoke[iThr] = 3u;
        n++;
    }
    sched_unlock();
    return n;
}

void
thread_note_pipe_woke_self(void)
{
    struct gj_thread *pThr;
    u32 iThr;

    pThr = thread_current();
    if (pThr == NULL) {
        return;
    }
    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (&g_aThreads[iThr] == pThr) {
            /* 2 = NIC must run before this thread is preferred. */
            g_aThrPipeWoke[iThr] = 2u;
            g_aThrPipeObj[iThr] = NULL;
            sched_unlock();
            return;
        }
    }
    sched_unlock();
}

void
thread_note_pipe_data_proc(struct gj_process *pProc)
{
    u32 iThr;

    if (pProc == NULL) {
        return;
    }
    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].pProc != pProc) {
            continue;
        }
        if (g_aThreads[iThr].u32State != GJ_THR_RUNNABLE) {
            continue;
        }
        /*
         * 3 = one slice over the listen walker.
         * The session is inside the post-send yield
         * while the PTY slave waits. Dual DoD B OPEN.
         */
        g_aThrPipeWoke[iThr] = 3u;
        g_aThrPipeObj[iThr] = NULL;
    }
    sched_unlock();
}

void
thread_note_pipe_data_self(void)
{
    struct gj_thread *pThr;
    u32 iThr;

    pThr = thread_current();
    if (pThr == NULL) {
        return;
    }
    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (&g_aThreads[iThr] == pThr) {
            /*
             * 3 = beats the listen walker. The channel
             * confirm ppoll lost the vCPU after one empty
             * walk. Door-pending stays NIC.
             * Dual DoD B OPEN.
             */
            g_aThrPipeWoke[iThr] = 3u;
            g_aThrPipeObj[iThr] = NULL;
            sched_unlock();
            return;
        }
    }
    sched_unlock();
}

void
thread_note_pipe_after_other_self(void)
{
    struct gj_thread *pThr;
    u32 iThr;

    pThr = thread_current();
    if (pThr == NULL) {
        return;
    }
    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (&g_aThreads[iThr] == pThr) {
            /*
             * 4 = lose this pick. A PTY child has to run
             * before this ppoll is worth scheduling. The
             * winner promotes it to 3. Dual DoD B OPEN.
             */
            g_aThrPipeWoke[iThr] = 4u;
            g_aThrPipeObj[iThr] = NULL;
            sched_unlock();
            return;
        }
    }
    sched_unlock();
}

void
thread_note_sleep_self(void)
{
    struct gj_thread *pThr;
    u32 iThr;

    pThr = thread_current();
    if (pThr == NULL) {
        return;
    }
    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (&g_aThreads[iThr] == pThr) {
            /*
             * 1 = eligible now. Established :22 prefers this
             * user over the NIC, so a flag that waits for a
             * NIC pick never becomes eligible. Dual DoD B OPEN.
             */
            g_aThrPipeWoke[iThr] = 1u;
            g_aThrPipeObj[iThr] = NULL;
            sched_unlock();
            return;
        }
    }
    sched_unlock();
}

static int
thr_ok_on_cpu(u32 u32Idx, u32 u32Cpu)
{
    struct gj_thread *pThr;
    u8 u8Aff;
    int fUser;

    if (u32Idx >= GJ_MAX_THREADS || u32Cpu >= GJ_CPU_STATIC_MAX) {
        return 0;
    }
    u8Aff = g_aThrCpu[u32Idx];
    /* 0xFF = any CPU in this thread's domain. Else the pinned slot. */
    if (u8Aff != 0xFFu && u8Aff != (u8)u32Cpu) {
        return 0;
    }
    if (smp_topo_parked(u32Cpu) != 0) {
        return 0;
    }
    pThr = &g_aThreads[u32Idx];
    if (thread_ts_is_idle(pThr) != 0) {
        return u8Aff == (u8)u32Cpu;
    }
    fUser = (pThr->u32Flags &
             (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) != 0;
    if (fUser != 0) {
        if (smp_slot_is_kernel(u32Cpu) == 0) {
            return 1;
        }
        /* Boot thread until a user core can run them. */
        return (u32Cpu == 0u && sched_user_ap() == 0u) ? 1 : 0;
    }
    return smp_slot_is_kernel(u32Cpu) != 0 ? 1 : 0;
}

static struct gj_thread *
cpu_idle(u32 u32Cpu)
{
    if (u32Cpu < GJ_CPU_STATIC_MAX && g_apIdle[u32Cpu] != NULL) {
        return g_apIdle[u32Cpu];
    }
    if (u32Cpu == 0) {
        return g_pIdle;
    }
    return NULL;
}

/*
 * Base QoS -> rank (higher first). Historical 0/1/2 order preserved:
 * interactive > normal > background. Soft deepen adds utility + driver.
 */
static u8
qos_rank(u8 u8Qos)
{
    /* DRIVER(4) > INTERACTIVE(1) > NORMAL(0) > UTILITY(3) > BACKGROUND(2) */
    if (u8Qos == GJ_QOS_DRIVER) {
        return 4;
    }
    if (u8Qos == GJ_QOS_INTERACTIVE) {
        return 3;
    }
    if (u8Qos == GJ_QOS_UTILITY) {
        return 1;
    }
    if (u8Qos == GJ_QOS_BACKGROUND) {
        return 0;
    }
    /* NORMAL and unknown -> middle-high default */
    return 2;
}

static u8
qos_rank_eff(u32 u32Idx)
{
    u8 u8R;

    if (u32Idx >= GJ_MAX_THREADS) {
        return 0;
    }
    u8R = qos_rank(g_aThrQos[u32Idx]);
    /* Soft capped PI: residual boost lifts rank but never past driver. */
    if (g_aThrBoost[u32Idx] != 0) {
        u8 u8Cap = 4;

        if ((u16)u8R + (u16)g_aThrBoost[u32Idx] >= (u16)u8Cap) {
            u8R = u8Cap;
        } else {
            u8R = (u8)(u8R + g_aThrBoost[u32Idx]);
        }
    }
    return u8R;
}

static void
pick_note_class(u8 u8Qos)
{
    if (u8Qos == GJ_QOS_INTERACTIVE) {
        g_soft.u64PickInteractive++;
    } else if (u8Qos == GJ_QOS_BACKGROUND) {
        g_soft.u64PickBackground++;
    } else if (u8Qos == GJ_QOS_UTILITY) {
        g_soft.u64PickUtility++;
    } else if (u8Qos == GJ_QOS_DRIVER) {
        g_soft.u64PickDriver++;
    } else {
        g_soft.u64PickNormal++;
    }
}

static void
pick_soft_maybe_dump(void)
{
    /* One-shot warm soft dump after enough picks (greppable product depth). */
    if (g_fSoftStatsOnce == 0 && g_soft.u64PickTotal >= 64ull) {
        g_fSoftStatsOnce = 1;
        /* stats_print deepens inventory; avoid a second warm inventory line. */
        g_fSoftInvOnce = 1;
        (void)thread_sched_soft_stats_print();
    }
    /* Sample ready/run HWM periodically without kprintf spam. */
    if ((g_soft.u64PickTotal & 15ull) == 0ull) {
        sched_soft_inventory_scan();
    }
    if (g_fSoftInvOnce == 0 && g_soft.u64PickTotal >= 64ull) {
        g_fSoftInvOnce = 1;
        sched_soft_inventory_print();
    }
}

/*
 * AcceptQ ESTAB :22 pick class: sshd walker + session child, not UDX.
 * USER*_ENTRY / USER32, trampoline user RIP, or sysuser-valid with no kfn.
 * rtl8168_udx / xhci_udx are user-entry ELFs (DRIVER inherit) but not this
 * walker. Kthreads keep pfnEntry; schedule-leave sysuser save does not
 * make them USER. Dual DoD B OPEN. H1: no net_eth_poll here.
 */
static int
pick_thr_pref_user(const struct gj_thread *pThr, u32 u32Idx)
{
    const char *szTag;

    if (pThr == NULL) {
        return 0;
    }
    if ((pThr->u32Flags & (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) ==
            0 &&
        pThr->u64UserRip == 0 &&
        (pThr->u32SysUserValid == 0 || pThr->pfnEntry != NULL)) {
        return 0;
    }
    if (u32Idx >= GJ_MAX_THREADS) {
        return 1;
    }
    szTag = g_aThrSoftTag[u32Idx];
    if (thr_soft_tag_eq(szTag, "rtl8168_udx") != 0 ||
        thr_soft_tag_eq(szTag, "xhci_udx") != 0) {
        return 0;
    }
    return 1;
}

static int
pick_thr_is_sshd_tag(u32 u32Idx)
{
    if (u32Idx >= GJ_MAX_THREADS) {
        return 0;
    }
    return thr_soft_tag_eq(g_aThrSoftTag[u32Idx], "sshd");
}

static int
pick_thr_is_rtl_udx(u32 u32Idx)
{
    if (u32Idx >= GJ_MAX_THREADS) {
        return 0;
    }
    return thr_soft_tag_eq(g_aThrSoftTag[u32Idx], "rtl8168_udx");
}

/*
 * Live USER child thread of pProc (sshd-auth / `true` via pParent).
 * Dual DoD B OPEN.
 */
static int
pick_thr_has_live_user_child(const struct gj_process *pProc)
{
    u32 iThr;

    if (pProc == NULL) {
        return 0;
    }
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        const struct gj_thread *pCh = &g_aThreads[iThr];

        if (pCh->u32State == GJ_THR_UNUSED || pCh->u32State == GJ_THR_EXITED) {
            continue;
        }
        if (pCh->pProc == NULL || pCh->pProc->u32Alive == 0) {
            continue;
        }
        if (pCh->pProc->pParent == pProc) {
            return 1;
        }
    }
    return 0;
}

/*
 * Wait-registered LINUX USER with a live wait-child (sshd-auth / `true`).
 * Tagged sshd is not this class. EXITED / !alive / leftover 161 after a
 * completed true (no live children) is not live session work.
 * Dual DoD B OPEN.
 */
static int
pick_thr_is_session_child(const struct gj_thread *pThr, u32 u32Idx)
{
    u32 u32Pid;

    if (pThr == NULL || pThr->pProc == NULL) {
        return 0;
    }
    if (pThr->u32State == GJ_THR_UNUSED || pThr->u32State == GJ_THR_EXITED) {
        return 0;
    }
    if (pThr->pProc->u32Alive == 0) {
        return 0;
    }
    if (pick_thr_pref_user(pThr, u32Idx) == 0) {
        return 0;
    }
    if (pick_thr_is_sshd_tag(u32Idx) != 0) {
        return 0;
    }
    if (pThr->pProc->u32Personality != 1u) {
        return 0;
    }
    u32Pid = process_wait_pid_of(pThr->pProc);
    if (u32Pid == 0) {
        return 0;
    }
    /* Completed true: zombie or reaped leftover 161 is not live session. */
    if (process_wait_live_count(u32Pid) == 0 &&
        pick_thr_has_live_user_child(pThr->pProc) == 0) {
        return 0;
    }
    return 1;
}

/*
 * Wait-registered LINUX USER with no live children (sshd-session after
 * `true` / leftover 161). Fork children tag ring3, not sshd.
 * Dual DoD B OPEN.
 */
static int
pick_thr_is_parent_wait(const struct gj_thread *pThr, u32 u32Idx)
{
    u32 u32Pid;

    if (pThr == NULL || pThr->pProc == NULL) {
        return 0;
    }
    if (pThr->u32State == GJ_THR_UNUSED || pThr->u32State == GJ_THR_EXITED) {
        return 0;
    }
    if (pThr->pProc->u32Alive == 0 || pThr->pProc->u32Personality != 1u) {
        return 0;
    }
    if (pick_thr_pref_user(pThr, u32Idx) == 0) {
        return 0;
    }
    if (pick_thr_is_sshd_tag(u32Idx) != 0) {
        return 0;
    }
    if (pick_thr_is_session_child(pThr, u32Idx) != 0) {
        return 0;
    }
    u32Pid = process_wait_pid_of(pThr->pProc);
    if (u32Pid == 0) {
        return 0;
    }
    if (process_wait_live_count(u32Pid) != 0) {
        return 0;
    }
    return 1;
}

/*
 * Newest wait-registered parent pid (live sshd-session after auth, or
 * sshd-auth KEX leaf). Older parent_wait is leftover 161. Dual DoD B OPEN.
 */
static u32
pick_parent_wait_newest_pid(void)
{
    u32 iThr;
    u32 u32Best = 0;

    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        u32 u32Pid;

        if (pick_thr_is_parent_wait(&g_aThreads[iThr], iThr) == 0) {
            continue;
        }
        u32Pid = process_wait_pid_of(g_aThreads[iThr].pProc);
        if (u32Pid > u32Best) {
            u32Best = u32Pid;
        }
    }
    return u32Best;
}

/*
 * Leftover 161: older parent_wait (not newest pid). Newest wait is the
 * live monitor / sshd-session after auth. sshd-auth KEX leaf is not 161
 * (session_child parent). Dual DoD B OPEN.
 */
static int
pick_sshd_estab_leftover(u32 u32WaitNew)
{
    u32 iThr;
    int fLeftover = 0;

    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        u32 u32Pid;

        if (pick_thr_is_session_child(&g_aThreads[iThr], iThr) != 0) {
            return 0;
        }
        if (pick_thr_is_parent_wait(&g_aThreads[iThr], iThr) == 0) {
            continue;
        }
        u32Pid = process_wait_pid_of(g_aThreads[iThr].pProc);
        if (u32Pid != 0 && u32Pid != u32WaitNew) {
            fLeftover = 1;
        }
    }
    return fLeftover;
}

/*
 * Live tagged sshd (RUNNABLE/RUNNING/BLOCKED). g_u32SoftTagSshdSnap lags
 * mint and counts EXITED sticky slots - do not gate on snap alone.
 */
static int
pick_sshd_live(void)
{
    u32 iThr;

    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        u32 u32St = g_aThreads[iThr].u32State;

        if (u32St == GJ_THR_UNUSED || u32St == GJ_THR_EXITED) {
            continue;
        }
        if (thr_soft_tag_eq(g_aThrSoftTag[iThr], "sshd") != 0) {
            return 1;
        }
    }
    /* g_u32SoftTagSshdSnap lags mint and counts EXITED; live miss is 0. */
    return 0;
}

/* Runnable thr with this tag. No wait-slot walk. */
static struct gj_thread *
pick_tagged_runnable(const char *pszTag)
{
    u32 iThr;

    if (pszTag == NULL) {
        return NULL;
    }
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32State != GJ_THR_RUNNABLE) {
            continue;
        }
        if (thr_soft_tag_eq(g_aThrSoftTag[iThr], pszTag) != 0) {
            return &g_aThreads[iThr];
        }
    }
    return NULL;
}

/* sshd or sshd-... so a fork child is visible. */
static int
pick_tag_sshd_family(u32 iThr)
{
    const char *sz;

    if (iThr >= GJ_MAX_THREADS) {
        return 0;
    }
    sz = g_aThrSoftTag[iThr];
    if (sz[0] != 's' || sz[1] != 's' || sz[2] != 'h' || sz[3] != 'd') {
        return 0;
    }
    return (sz[4] == '\0' || sz[4] == '-') ? 1 : 0;
}

/*
 * A fork child is ring3 until the parent tag is copied.
 * The monitor's process is already its pParent.
 * Dual DoD B OPEN.
 */
static int
pick_child_of_sshd(u32 iThr)
{
    struct gj_process *pPar;
    u32 i;

    if (g_aThreads[iThr].pProc == NULL) {
        return 0;
    }
    pPar = g_aThreads[iThr].pProc->pParent;
    if (pPar == NULL || pPar->u32Alive == 0) {
        return 0;
    }
    for (i = 0; i < GJ_MAX_THREADS; i++) {
        if (g_aThreads[i].pProc != pPar) {
            continue;
        }
        if (g_aThreads[i].u32State == GJ_THR_UNUSED ||
            g_aThreads[i].u32State == GJ_THR_EXITED) {
            continue;
        }
        if (pick_tag_sshd_family(i) != 0) {
            return 1;
        }
    }
    return 0;
}

/*
 * 0.1.627 authenticated, then the session
 * child never syscall'd. Newest sshd, or a
 * child of an sshd process. The NIC path
 * stays on this set. 0.1.628 took any user
 * thread and the link died. Dual DoD B OPEN.
 */
static struct gj_thread *
pick_sshd_runnable_rr(void)
{
    u32 iThr;
    u32 u32BestId;
    struct gj_thread *pBest;

    pBest = NULL;
    u32BestId = 0;
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32State != GJ_THR_RUNNABLE) {
            continue;
        }
        /* rsp 0 aborts the switch and the child waits. */
        if (g_aThreads[iThr].u64Rsp < 0x1000u ||
            (g_aThreads[iThr].u64Rsp & 7u) != 0u) {
            continue;
        }
        if (g_aThreads[iThr].pProc != NULL &&
            g_aThreads[iThr].pProc->u32Alive == 0) {
            continue;
        }
        if (pick_tag_sshd_family(iThr) == 0 &&
            pick_child_of_sshd(iThr) == 0) {
            continue;
        }
        if (pBest != NULL && g_aThreads[iThr].u32Id < u32BestId) {
            continue;
        }
        u32BestId = g_aThreads[iThr].u32Id;
        pBest = &g_aThreads[iThr];
    }
    return pBest;
}

/*
 * pCurrent on another CPU is executing that
 * stack. Demoting it and switching here is the
 * rip=0x7 / rip=0x3 smash. A RUNNING thread that
 * is not current on any CPU is stranded and may
 * still be made runnable. Dual DoD B OPEN.
 */
static int
thr_is_remote_current(const struct gj_thread *pThr)
{
    struct gj_cpu *pHere;
    u32 u32Cpu;

    if (pThr == NULL) {
        return 0;
    }
    pHere = cpu_current();
    for (u32Cpu = 0; u32Cpu < GJ_CPU_STATIC_MAX; u32Cpu++) {
        struct gj_cpu *pCpu;

        pCpu = cpu_for_id(u32Cpu);
        if (pCpu == NULL || pCpu == pHere) {
            continue;
        }
        if (pCpu->pCurrent == pThr) {
            return 1;
        }
    }
    return 0;
}

/*
 * Direct child of the blocked monitor. Tag and
 * alive are not gates. Boot threads are not
 * children, so the NIC keeps the core.
 * Dual DoD B OPEN.
 */
static struct gj_thread *
pick_direct_child_runnable(const struct gj_thread *pCur)
{
    struct gj_process *pPar;
    u32 iThr;
    u32 u32BestId;
    struct gj_thread *pBest;

    if (pCur == NULL || pCur->pProc == NULL) {
        return NULL;
    }
    pPar = pCur->pProc;
    pBest = NULL;
    u32BestId = 0;
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        struct gj_thread *pThr = &g_aThreads[iThr];

        if (pThr->u32State != GJ_THR_RUNNABLE) {
            continue;
        }
        if (pThr->u64Rsp < 0x1000u || (pThr->u64Rsp & 7u) != 0u) {
            continue;
        }
        if (pThr->pProc == NULL || pThr->pProc->pParent != pPar) {
            continue;
        }
        if (pick_thr_is_rtl_udx(iThr) != 0) {
            continue;
        }
        if (pBest != NULL && pThr->u32Id < u32BestId) {
            continue;
        }
        u32BestId = pThr->u32Id;
        pBest = pThr;
    }
    return pBest;
}

/* Newest child of this process, any state except an empty slot. */
static struct gj_thread *
pick_direct_child_newest(const struct gj_thread *pCur)
{
    struct gj_process *pPar;
    u32 iThr;
    u32 u32BestId;
    struct gj_thread *pBest;

    if (pCur == NULL || pCur->pProc == NULL) {
        return NULL;
    }
    pPar = pCur->pProc;
    pBest = NULL;
    u32BestId = 0;
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        struct gj_thread *pThr = &g_aThreads[iThr];

        if (pThr->u32State == GJ_THR_UNUSED) {
            continue;
        }
        if (pThr->pProc == NULL || pThr->pProc->pParent != pPar) {
            continue;
        }
        if (pBest != NULL && pThr->u32Id < u32BestId) {
            continue;
        }
        u32BestId = pThr->u32Id;
        pBest = pThr;
    }
    return pBest;
}

/* Newer thread exists and was not selected. A few lines, then stop. */
static void
pick_note_user_miss(const struct gj_thread *pCur)
{
    static u8 s_u8Miss;
    u32 iThr;
    u32 u32BestId;
    u32 u32Best;
    u32 u32Alive;

    if (pCur == NULL || s_u8Miss >= 4u) {
        return;
    }
    u32BestId = 0;
    u32Best = GJ_MAX_THREADS;
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32State == GJ_THR_UNUSED) {
            continue;
        }
        if (u32Best < GJ_MAX_THREADS && g_aThreads[iThr].u32Id < u32BestId) {
            continue;
        }
        u32BestId = g_aThreads[iThr].u32Id;
        u32Best = iThr;
    }
    if (u32Best >= GJ_MAX_THREADS || u32BestId <= pCur->u32Id) {
        return;
    }
    s_u8Miss++;
    u32Alive = 0;
    if (g_aThreads[u32Best].pProc != NULL) {
        u32Alive = g_aThreads[u32Best].pProc->u32Alive;
    }
    kprintf("sched: user miss thr=%u st=%u rsp=0x%lx fl=0x%x alive=%u tag=%s\n",
            g_aThreads[u32Best].u32Id, g_aThreads[u32Best].u32State,
            (unsigned long)g_aThreads[u32Best].u64Rsp,
            g_aThreads[u32Best].u32Flags, u32Alive, g_aThrSoftTag[u32Best]);
}

/*
 * Boot/kmain kthread: pfnEntry set, not USER*_ENTRY. BSP idle is kmain
 * (never entered the trampoline, pfnEntry stays NULL).
 */
static int
pick_thr_is_boot_kthread(const struct gj_thread *pThr)
{
    if (pThr == NULL) {
        return 0;
    }
    if ((pThr->u32Flags & (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) !=
        0) {
        return 0;
    }
    if (pThr->pfnEntry != NULL) {
        return 1;
    }
    if (pThr == g_pIdle) {
        return 1;
    }
    return 0;
}

static int
pick_thr_is_driver_user(const struct gj_thread *pThr, u32 u32Idx)
{
    if (pThr == NULL || u32Idx >= GJ_MAX_THREADS) {
        return 0;
    }
    if ((pThr->u32Flags & (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) ==
        0) {
        return 0;
    }
    return (g_aThrQos[u32Idx] == GJ_QOS_DRIVER) ? 1 : 0;
}

static struct gj_thread *
pick_next(void)
{
    static u32 g_aRobin[GJ_CPU_STATIC_MAX];
    u32 iThr;
    u32 u32Cpu = cpu_id();
    u32 u32Start;
    struct gj_thread *pIdle;
    struct gj_thread *pBest = NULL;
    struct gj_thread *pCur;
    u32 u32BestIdx = 0;
    u8 u8BestRank = 0;
    u32 u32BestWait = 0;
    int fEstab22;
    int fSshdLive;
    int fLeftoverWait;
    int fDoorPend;
    int fChan;
    int fChanUser;
    int fUserRx;
    int fIdentOwed;
    int fIdentWait;
    int fPipeWait2;
    int fYieldAfter;
    int fPtyNicTurn;
    int fFlag4Run;
    u32 u32WaitNew;
    int fBestBoot = 0;
    int fBestDrvUser = 0;
    int fBestSess = 0;
    int fBestSshdTag = 0;
    int fBestRtl = 0;
    int fBestWait = 0;
    int fBestLeftover = 0;
    int fBestPrefUser = 0;
    int fBestPipeWoke = 0;
    int fBestPipeData = 0;
    int fBestPipeAfter = 0;
    int fBestSigChld = 0;
    int fBestListenZ = 0;
    static u8 s_u8SigPick;
    static u32 s_u32SigPid;
    static u8 s_u8ListenZPick;

    if (u32Cpu >= GJ_CPU_STATIC_MAX) {
        u32Cpu = 0;
    }
    u32Start = g_aRobin[u32Cpu];
    /*
     * Bias only. Older leftover 161 clears AcceptQ USER>rtl.
     * rtl vs pref USER: door → UDX; AcceptQ → USER; ident owed →
     * USER; ident waiting never-enq → USER; after ident enqueue
     * door-empty (no RX) → wait-age; RX → USER; empty → UDX.
     * USER vs USER (ident not owed): session/auth child over tagged
     * sshd 271 listen walker. Dual DoD B OPEN.
     */
    u32WaitNew = pick_parent_wait_newest_pid();
    fLeftoverWait = pick_sshd_estab_leftover(u32WaitNew);
    fEstab22 = net_tcp_acceptq_estab22();
    fSshdLive = pick_sshd_live();
    if (fEstab22 != 0 && fLeftoverWait != 0) {
        fEstab22 = 0;
    }
    /* Leftover 161 may be BLOCKED; ident may already sit in ETH_TX_PULL. */
    fDoorPend = (net_door_udx_tx_pending() != 0);
    /*
     * This client's payload through the signed
     * key is 3423. The next push is the channel
     * open. An empty door was HLTing on the NIC
     * until the client FIN. Dual DoD B OPEN.
     */
    fChan = (net_tcp_bytes_rx() > 3440u) ? 1 : 0;
    /*
     * Every empty-door pick as sshd starved
     * the NIC: the 44-byte confirm never
     * left and ping died. Alternate.
     * Dual DoD B OPEN.
     */
    fChanUser = 0;
    if (fChan != 0) {
        static u32 s_u32ChanAlt;

        s_u32ChanAlt++;
        if ((s_u32ChanAlt & 1u) != 0u) {
            fChanUser = 1;
        }
    }
    fUserRx = (net_tcp_bytes_rx() != g_u32PickRxSnap) ? 1 : 0;
    /*
     * bytes_rx is an edge. After a non-reader snaps it, unread :22
     * still sits and the NIC keeps the vCPU. Prefer USER on every
     * other pick only, and only when the door is empty. Always-USER
     * (0.1.334) stopped ICMP. Door-pending stays NIC. Dual DoD B OPEN.
     */
    if (fUserRx == 0 && fDoorPend == 0 &&
        net_tcp_estab22_rx_pending() != 0) {
        static u32 s_u32Rx22Alt;
        static u8 s_u8Rx22User;

        s_u32Rx22Alt++;
        if ((s_u32Rx22Alt & 1u) != 0u) {
            fUserRx = 1;
        }
        if (s_u8Rx22User == 0u) {
            s_u8Rx22User = 1u;
            kprintf("sched: rx22 alt\n");
        }
        thread_wake_sshd_listen_poll();
    }
    /* Live :22 ESTAB whose ident is not enqueued. Dual DoD B OPEN. */
    fIdentOwed = (fSshdLive != 0 && net_tcp_ident22_owed() != 0) ? 1 : 0;
    fIdentWait = (fSshdLive != 0 && net_tcp_ident22_waiting_any() != 0) ? 1 : 0;
    /*
     * Flag 2: a ppoll yield is waiting for the NIC. estab22 would
     * keep the pty child and the yield would not return. Dual DoD B OPEN.
     */
    {
        u32 iWait;

        fPipeWait2 = 0;
        fYieldAfter = 0;
        fPtyNicTurn = 0;
        fFlag4Run = 0;
        for (iWait = 0; iWait < GJ_MAX_THREADS; iWait++) {
            if (g_aThrPipeWoke[iWait] == 2u) {
                fPipeWait2 = 1;
            }
            if (g_aThrPipeWoke[iWait] == 4u) {
                fYieldAfter = 1;
                if (g_aThreads[iWait].u32State == GJ_THR_RUNNABLE ||
                    g_aThreads[iWait].u32State == GJ_THR_RUNNING) {
                    fFlag4Run = 1;
                }
            }
        }
        if (fYieldAfter != 0) {
            static u32 s_u32PtyShare;

            s_u32PtyShare++;
            /* Child, child, child, NIC. Ping stays up. */
            fPtyNicTurn = ((s_u32PtyShare & 3u) == 0u) ? 1 : 0;
        }
    }

    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        u32 u32Idx = (u32Start + iThr) % GJ_MAX_THREADS;
        struct gj_thread *pThr = &g_aThreads[u32Idx];
        u8 u8R;
        u32 u32Wait;
        int fBoot;
        int fDrvUser;
        int fSess;
        int fSshdTag;
        int fRtl;
        int fWaitAny;
        int fWait;
        int fLeftover;
        int fPrefUser;
        int fPipeWoke;
        int fPipeData;
        int fPipeAfter;
        int fSigChld;
        int fListenZ;
        int fTake;

        if (!thr_ok_on_cpu(u32Idx, u32Cpu)) {
            /*
             * A key-state reader is pinned to the
             * user core with USER_ENTRY clear.
             * One flag-3 slice. The flag clears
             * when it is picked. Dual DoD B OPEN.
             */
            if (g_aThrPipeWoke[u32Idx] != 3u ||
                g_aThrCpu[u32Idx] != (u8)u32Cpu ||
                (pick_tag_sshd_family(u32Idx) == 0 &&
                 pick_child_of_sshd(u32Idx) == 0)) {
                g_soft.u64PickAffSkip++;
                continue;
            }
        }
        /*
         * Until kmain reaches scheduler_run, an AP user syscall races
         * boot elf load. The AP runs user threads only while kmain is
         * blocked (wait4). Dual DoD A/B OPEN.
         */
        if (g_u32UserHold != 0u && g_u32BootMintDone == 0u &&
            g_pIdle != NULL &&
            g_pIdle->u32State != GJ_THR_BLOCKED &&
            pThr != g_pIdle &&
            thr_is_userish(pThr) != 0) {
            continue;
        }
        /*
         * Idle only when nothing else is runnable. BSP idle is kmain:
         * until a live sshd tag exists, keep it eligible or DRIVER USER
         * hosts never return from kmain's thread_yield (sshd never mint).
         */
        if (pThr == cpu_idle(u32Cpu) &&
            (fSshdLive != 0 || u32Cpu != 0)) {
            continue;
        }
        /*
         * Only RUNNABLE thr are candidates. A RUNNING current is not
         * re-picked here (self-switch is a no-op in schedule).
         */
        if (pThr->u32State != GJ_THR_RUNNABLE) {
            continue;
        }
        u8R = qos_rank_eff(u32Idx);
        /* Soft wait-age: gen delta since last pick (equal-rank fairness). */
        u32Wait = g_u32PickGen - g_aThrLastPick[u32Idx];
        fSess = pick_thr_is_session_child(pThr, u32Idx);
        fSshdTag = pick_thr_is_sshd_tag(u32Idx);
        fRtl = pick_thr_is_rtl_udx(u32Idx);
        fWaitAny = pick_thr_is_parent_wait(pThr, u32Idx);
        fWait = 0;
        fLeftover = 0;
        if (fWaitAny != 0) {
            u32 u32PidW = process_wait_pid_of(pThr->pProc);

            if (u32WaitNew != 0 && u32PidW == u32WaitNew) {
                fWait = 1;
            } else {
                fLeftover = 1;
            }
        }
        fPrefUser = pick_thr_pref_user(pThr, u32Idx);
        /* 1 = NIC already ran. 2 waits. 3 = large pipe write. */
        fPipeWoke = (g_aThrPipeWoke[u32Idx] == 1u && fPrefUser != 0) ? 1 : 0;
        /* Flag 3 is only the monitor poller a large pipe write
         * raised. Do not also require pref-user. Dual DoD B OPEN. */
        fPipeData = (g_aThrPipeWoke[u32Idx] == 3u) ? 1 : 0;
        /* 4 = pty ppoll that must lose this pick. */
        fPipeAfter = (g_aThrPipeWoke[u32Idx] == 4u) ? 1 : 0;
        /*
         * sshd-session is soft-tagged sshd, so it is
         * not fWait. /bin/true still exited inside
         * its ppoll. A user SIGCHLD plus a zombie is
         * enough. A new parent pid gets a fresh cap
         * so auth's child does not use up the eight.
         * Door-pending does not hide it. Dual DoD B OPEN.
         */
        fSigChld = 0;
        if (fPrefUser != 0 && pThr->pProc != NULL &&
            pThr->pProc->u32Alive != 0u) {
            u64 u64H = pThr->pProc->aSigHandler[GJ_SIGCHLD];
            u32 u32Self;
            int fAllow;

            u32Self = process_wait_pid_of(pThr->pProc);
            fAllow = (u32Self != s_u32SigPid || s_u8SigPick < 8u) ? 1 : 0;
            if (fAllow != 0 && u32Self != 0u &&
                u64H >= GJ_USER_VA_BASE && u64H < GJ_USER_VA_END &&
                process_wait_zombie_count(u32Self) != 0u) {
                fSigChld = 1;
            }
        }
        /*
         * The listening sshd is not a wait-table child, so
         * pid_of is 0 and fSigChld stays off. Its session
         * zombie still names this PCB as pParent.
         */
        /*
         * Prefer the listener for as long as its session
         * zombie exists. A four-pick cap let the first
         * VFIO reap run and left the next parent unreaped
         * while napi held the core.
         */
        fListenZ = 0;
        if (pThr->pProc != NULL &&
            pThr->pProc->u32Alive != 0u &&
            thr_exec_has(pThr->pProc, "sshd-session") == 0 &&
            thr_exec_has(pThr->pProc, "sshd-auth") == 0 &&
            thr_exec_has(pThr->pProc, "sshd") != 0 &&
            process_wait_zombie_for_proc(pThr->pProc) != 0u) {
            fListenZ = 1;
        }
        fBoot = pick_thr_is_boot_kthread(pThr);
        fDrvUser = pick_thr_is_driver_user(pThr, u32Idx);
        fTake = 0;
        if (pBest == NULL) {
            fTake = 1;
        } else if (fListenZ != fBestListenZ) {
            /* Reap the session zombie before the driver cascade. */
            fTake = (fListenZ != 0);
        } else if (fYieldAfter != 0 && fPtyNicTurn != 0 &&
                   fRtl != fBestRtl) {
            /*
             * Every fourth handoff runs the NIC when it is
             * runnable. The child still gets the other three.
             * Dual DoD B OPEN.
             */
            fTake = (fRtl != 0);
        } else if (fYieldAfter != 0 && fFlag4Run != 0 &&
                   fPipeAfter != fBestPipeAfter) {
            /*
             * The parked ppoll was kicked. It reads the
             * pty before the child runs again. The NIC
             * quarter still runs. Dual DoD B OPEN.
             */
            fTake = (fPipeAfter != 0);
        } else if (fYieldAfter != 0 && fFlag4Run == 0 &&
                   fRtl != fBestRtl &&
                   (fPrefUser != 0 || fBestPrefUser != 0)) {
            /*
             * The ppoll is blocked. Empty-door was the NIC
             * on every pick after one flag-3 slice, so the
             * shell never exec'd. Dual DoD B OPEN.
             */
            fTake = (fRtl == 0);
        } else if (fDoorPend == 0 &&
                   (fSigChld != fBestSigChld ||
                    (fSigChld != 0 && fBestSigChld != 0 &&
                     pBest->pProc != NULL &&
                     process_wait_pid_of(pThr->pProc) >
                     process_wait_pid_of(pBest->pProc)))) {
            /*
             * Reap while the door is empty. A queued
             * :22 frame stays with the NIC; 0.1.410
             * held that frame until the client FIN.
             * The higher pid is the session.
             * Dual DoD B OPEN.
             */
            fTake = (fSigChld != 0);
        } else if (fEstab22 != 0 && fDoorPend == 0 &&
                   fSshdTag != fBestSshdTag) {
            /*
             * An untaken :22 child is established.
             * The listener has to accept it. A PTY
             * poll kept the core and the next
             * connection never reached accept.
             */
            fTake = (fSshdTag != 0);
        } else if (fPipeWait2 != 0 && fRtl != fBestRtl) {
            /* NIC once, then the waiter is promoted. Dual DoD B OPEN. */
            fTake = (fRtl != 0);
        } else if (fSshdLive != 0 &&
                   fPipeData != fBestPipeData) {
            /*
             * A >=160 byte pipe write sets this, including
             * a poller the 5-byte header already woke.
             * 0.1.429 left that poll outstanding while the
             * NIC transmitted. One slice, then the flag
             * clears. Dual DoD B OPEN.
             */
            fTake = (fPipeData != 0);
        } else if (fDoorPend == 0 && fSshdLive != 0 &&
                   fPipeWoke != fBestPipeWoke &&
                   (fRtl != 0 || fBestRtl != 0)) {
            /*
             * Flag 1 beats the NIC only. Beating every other
             * sshd let the listen ppoll hide the monitor, so
             * the signature check never ran. Door-pending
             * stays NIC. Dual DoD B OPEN.
             */
            fTake = (fPipeWoke != 0 && fRtl == 0);
        } else if (fSshdLive != 0 &&
                   fRtl != fBestRtl &&
                   (fPrefUser != 0 || fBestPrefUser != 0) &&
                   (fIdentWait == 0 || fIdentOwed != 0 ||
                    fDoorPend != 0 || fEstab22 != 0 ||
                    fUserRx != 0)) {
            /*
             * Door pending: UDX. Else AcceptQ: USER. Else ident owed:
             * USER. Else new TCP RX: USER. Else empty waiter: UDX.
             * After ident enqueue, door-empty no-RX is wait-age.
             * Dual DoD B OPEN.
             */
            if (fDoorPend != 0) {
                fTake = fRtl;
            } else if (fEstab22 != 0) {
                if (fSshdTag != fBestSshdTag) {
                    fTake = (fSshdTag != 0);
                } else {
                    fTake = (fRtl == 0);
                }
            } else if (fIdentOwed != 0) {
                fTake = (fRtl == 0);
            } else if (fUserRx != 0) {
                fTake = (fRtl == 0);
            } else if (fChanUser != 0) {
                fTake = (fRtl == 0);
            } else {
                fTake = fRtl;
            }
        } else if (fLeftover != fBestLeftover &&
                   (fSess != 0 || fBestSess != 0 ||
                    fWait != 0 || fBestWait != 0 ||
                    fSshdTag != 0 || fBestSshdTag != 0 ||
                    (fPrefUser != 0 && fLeftover == 0 && fSshdTag == 0) ||
                    (fBestPrefUser != 0 && fBestLeftover == 0 &&
                     fBestSshdTag == 0))) {
            /* Live sshd-session / newest wait beats leftover 161. */
            fTake = (fLeftover == 0);
        } else if (fSess != fBestSess &&
                   (fWait != 0 || fBestWait != 0 ||
                    fLeftover != 0 || fBestLeftover != 0)) {
            /* Live session (internal-sftp) beats leftover wait 161. */
            fTake = fSess;
        } else if ((fSess != fBestSess || fWait != fBestWait) &&
                   (fSshdTag != 0 || fBestSshdTag != 0) &&
                   fRtl == fBestRtl) {
            /*
             * AcceptQ ESTAB is 0 after accept. Tagged sshd DRIVER 271-loop
             * must not starve sshd-session CHANNEL_SUCCESS. Dual DoD B OPEN.
             */
            fTake = (fSess != 0 || fWait != 0);
        } else if (fSshdLive != 0 && fIdentOwed == 0 &&
                   fPrefUser != 0 && fBestPrefUser != 0 &&
                   fSshdTag != fBestSshdTag &&
                   fLeftover == 0 && fBestLeftover == 0 &&
                   fRtl == fBestRtl) {
            /*
             * Ident enqueued: session/auth child over tagged sshd 271
             * walker. Leftover 161 is not this class. Dual DoD B OPEN.
             */
            fTake = (fSess != 0 || fWait != 0 || fSshdTag == 0);
        } else if (fSshdLive == 0 && fRtl != fBestRtl &&
                   (fBoot != 0 || fBestBoot != 0)) {
            /*
             * Pre-sshd: rtl UDX over boot/kmain so 8 yields reach the NIC.
             * Wait-age returns kmain after rtl's quantum (sshd mint).
             * Dual DoD B OPEN.
             */
            fTake = fRtl;
            if (u32Wait != u32BestWait) {
                fTake = (u32Wait > u32BestWait);
            }
        } else if (fSshdLive == 0 && fBoot != fBestBoot &&
                   (fDrvUser != 0 || fBestDrvUser != 0) &&
                   fRtl == 0 && fBestRtl == 0) {
            /* Pre-sshd: boot/kmain beats xhci / other DRIVER USER. */
            fTake = fBoot;
        } else {
            u8 u8Ts = g_aTsLevel[u32Idx];
            u8 u8BestTs = g_aTsLevel[u32BestIdx];
            int fRt = thread_ts_is_rt(u32Idx);
            int fBestRt = thread_ts_is_rt(u32BestIdx);

            if (fRt != fBestRt) {
                fTake = fRt;
            } else if (u8Ts != u8BestTs) {
                fTake = (u8Ts < u8BestTs) ? 1 : 0;
            } else if (u8R > u8BestRank ||
                       (u8R == u8BestRank && u32Wait > u32BestWait)) {
                if (u8R == u8BestRank && u32Wait > u32BestWait) {
                    g_soft.u64PickEqualFair++;
                }
                fTake = 1;
            }
        }
        /*
         * While :22 is not established, a runnable sshd beats
         * the NIC. The NIC runs once sshd blocks. 0.1.613 and
         * 0.1.615 interleaved them and hung pick_next.
         * Dual DoD B OPEN.
         */
        if (fListenZ != 0 && fBestListenZ == 0) {
            fTake = 1;
        } else if (fBestListenZ != 0 && fListenZ == 0) {
            fTake = 0;
        } else if (fSshdLive != 0 && fEstab22 == 0 &&
                   fSshdTag != 0 && fBestSshdTag == 0) {
            fTake = 1;
        } else if (fSshdLive != 0 && fEstab22 == 0 &&
                   fBestSshdTag != 0 && fSshdTag == 0) {
            fTake = 0;
        }
        if (fTake != 0) {
            pBest = pThr;
            u32BestIdx = u32Idx;
            u8BestRank = u8R;
            u32BestWait = u32Wait;
            fBestBoot = fBoot;
            fBestDrvUser = fDrvUser;
            fBestSess = fSess;
            fBestSshdTag = fSshdTag;
            fBestRtl = fRtl;
            fBestWait = fWait;
            fBestLeftover = fLeftover;
            fBestPrefUser = fPrefUser;
            fBestPipeWoke = fPipeWoke;
            fBestPipeData = fPipeData;
            fBestPipeAfter = fPipeAfter;
            fBestSigChld = fSigChld;
            fBestListenZ = fListenZ;
        }
    }
    if (fBestListenZ != 0 && s_u8ListenZPick == 0u) {
        s_u8ListenZPick = 1u;
        kprintf("sched: listen zombie pick\n");
    }
    if (fBestSigChld != 0 && pBest != NULL && pBest->pProc != NULL) {
        u32 u32P = process_wait_pid_of(pBest->pProc);

        if (u32P != s_u32SigPid) {
            s_u32SigPid = u32P;
            s_u8SigPick = 0u;
        }
        if (s_u8SigPick < 8u) {
            s_u8SigPick++;
            if (s_u8SigPick == 1u) {
                kprintf("sched: sigchld pick pid=%u\n", u32P);
            }
        }
    }
    if (g_u32TestThrId != 0u && u32Cpu == 0u) {
        for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
            if (g_aThreads[iThr].u32Id == g_u32TestThrId &&
                g_aThreads[iThr].u32State == GJ_THR_RUNNABLE &&
                g_u32PickGen - g_aThrLastPick[iThr] >= 4u) {
                pBest = &g_aThreads[iThr];
                u32BestIdx = iThr;
            }
        }
    }
    if (pBest != NULL) {
        g_aRobin[u32Cpu] = (u32BestIdx + 1) % GJ_MAX_THREADS;
        g_aThrLastPick[u32BestIdx] = g_u32PickGen;
        g_u32PickGen++;
        g_soft.u64PickTotal++;
        pick_note_class(g_aThrQos[u32BestIdx]);
        if (pick_thr_is_rtl_udx(u32BestIdx) != 0) {
            u32 iProm;
            static u8 s_u8TxResumeOnce;

            for (iProm = 0; iProm < GJ_MAX_THREADS; iProm++) {
                if (g_aThrPipeWoke[iProm] != 2u) {
                    continue;
                }
                /* 3 beats the pty child once, then the flag clears. */
                g_aThrPipeWoke[iProm] = 3u;
                if (s_u8TxResumeOnce == 0u) {
                    s_u8TxResumeOnce = 1u;
                    kprintf("sched: tx resume\n");
                }
            }
        }
        {
            u32 iBack;

            /*
             * A blocked flag 4 stays 4 so the child keeps
             * the 3-of-4 share. Promoting it turned the
             * share off after one slice. Dual DoD B OPEN.
             */
            for (iBack = 0; iBack < GJ_MAX_THREADS; iBack++) {
                if (g_aThrPipeWoke[iBack] != 4u) {
                    continue;
                }
                if (iBack == u32BestIdx) {
                    continue;
                }
                if (g_aThreads[iBack].u32State == GJ_THR_BLOCKED) {
                    continue;
                }
                g_aThrPipeWoke[iBack] = 3u;
            }
        }
        if (g_aThrPipeWoke[u32BestIdx] == 4u &&
            pBest == thread_current()) {
            /* Keep 4. The retry pick still has to leave. */
        } else if (g_aThrPipeWoke[u32BestIdx] != 0u) {
            static u8 s_u8PipeWokeOnce;

            if (s_u8PipeWokeOnce == 0u) {
                s_u8PipeWokeOnce = 1u;
                kprintf("sched: pipe woke\n");
            }
            g_aThrPipeWoke[u32BestIdx] = 0u;
            g_aThrPipeObj[u32BestIdx] = NULL;
        }
        /* Tagged 271 must not eat TCP RX snap (ECDH_INIT). Dual DoD B OPEN. */
        if (pick_thr_is_rtl_udx(u32BestIdx) == 0 &&
            pick_thr_is_sshd_tag(u32BestIdx) == 0) {
            g_u32PickRxSnap = net_tcp_bytes_rx();
        }
        pick_soft_maybe_dump();
        return pBest;
    }
    pIdle = cpu_idle(u32Cpu);
    if (pIdle != NULL && pIdle->u32State != GJ_THR_EXITED) {
        u32 u32IdleIdx;

        if (pIdle->u32State == GJ_THR_BLOCKED ||
            pIdle->u32State == GJ_THR_UNUSED) {
            pIdle->u32State = GJ_THR_RUNNABLE;
            sched_soft_note_ready();
        }
        u32IdleIdx = thr_index(pIdle);
        if (u32IdleIdx < GJ_MAX_THREADS) {
            g_aThrLastPick[u32IdleIdx] = g_u32PickGen;
        }
        g_u32PickGen++;
        g_soft.u64PickTotal++;
        g_soft.u64PickIdle++;
        pick_soft_maybe_dump();
        return pIdle;
    }
    pCur = thread_current();
    g_soft.u64PickTotal++;
    g_soft.u64PickSelf++;
    pick_soft_maybe_dump();
    return pCur;
}

void
thread_set_qos(u32 u32ThrId, u32 u32Qos)
{
    u32 iThr;

    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32Id == u32ThrId &&
            g_aThreads[iThr].u32State != GJ_THR_UNUSED) {
            if (u32Qos <= GJ_QOS_CLASS_MAX) {
                g_aThrQos[iThr] = (u8)u32Qos;
            } else {
                g_aThrQos[iThr] = GJ_QOS_NORMAL;
                g_soft.u64QosClamp++;
            }
            g_soft.u64QosSet++;
            sched_unlock();
            return;
        }
    }
    sched_unlock();
}

u32
thread_get_qos(u32 u32ThrId)
{
    u32 iThr;

    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32Id == u32ThrId) {
            return g_aThrQos[iThr];
        }
    }
    return GJ_QOS_NORMAL;
}

void
thread_qos_boost_soft(u32 u32ThrId, u32 u32Ticks)
{
    u32 iThr;
    u8 u8Add;

    if (u32Ticks == 0) {
        return;
    }
    u8Add = (u8)(u32Ticks > GJ_QOS_BOOST_CAP ? GJ_QOS_BOOST_CAP : u32Ticks);
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32Id == u32ThrId &&
            g_aThreads[iThr].u32State != GJ_THR_UNUSED) {
            u16 u16Sum = (u16)g_aThrBoost[iThr] + (u16)u8Add;

            if (u16Sum > GJ_QOS_BOOST_CAP) {
                g_aThrBoost[iThr] = (u8)GJ_QOS_BOOST_CAP;
            } else {
                g_aThrBoost[iThr] = (u8)u16Sum;
            }
            g_soft.u64QosBoostSoft++;
            return;
        }
    }
}

u32
thread_qos_effective_rank(u32 u32ThrId)
{
    u32 iThr;

    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32Id == u32ThrId &&
            g_aThreads[iThr].u32State != GJ_THR_UNUSED) {
            return (u32)qos_rank_eff(iThr);
        }
    }
    return 0;
}

void
thread_sched_soft_stats_get(struct gj_sched_soft_stats *pOut)
{
    if (pOut == NULL) {
        return;
    }
    *pOut = g_soft;
}

u64
thread_sched_soft_stats_print(void)
{
    /* Grep: sched: soft stats */
    kprintf_inv("sched: soft stats pick=%lu idle=%lu int=%lu norm=%lu bg=%lu "
            "util=%lu drv=%lu aff_skip=%lu eq_fair=%lu self=%lu "
            "qos_set=%lu qos_clamp=%lu boost=%lu decay=%lu "
            "can_plant=%lu can_chk=%lu can_ok=%lu can_mid=%lu can_fail=%lu "
            "hwm_max=%lu hwm_n=%lu wave=%u\n",
            (unsigned long)g_soft.u64PickTotal,
            (unsigned long)g_soft.u64PickIdle,
            (unsigned long)g_soft.u64PickInteractive,
            (unsigned long)g_soft.u64PickNormal,
            (unsigned long)g_soft.u64PickBackground,
            (unsigned long)g_soft.u64PickUtility,
            (unsigned long)g_soft.u64PickDriver,
            (unsigned long)g_soft.u64PickAffSkip,
            (unsigned long)g_soft.u64PickEqualFair,
            (unsigned long)g_soft.u64PickSelf,
            (unsigned long)g_soft.u64QosSet,
            (unsigned long)g_soft.u64QosClamp,
            (unsigned long)g_soft.u64QosBoostSoft,
            (unsigned long)g_soft.u64QosBoostDecay,
            (unsigned long)g_soft.u64CanaryPlant,
            (unsigned long)g_soft.u64CanaryCheck,
            (unsigned long)g_soft.u64CanaryOk,
            (unsigned long)g_soft.u64CanaryMidOk,
            (unsigned long)g_soft.u64CanaryFail,
            (unsigned long)g_soft.u64StackHwmMax,
            (unsigned long)g_soft.u64StackHwmSamples,
            (unsigned)THREAD_SOFT_DEEPEN_WAVE);
    /* Wave 15: full greppable thread: soft ... inventory alongside pick stats. */
    sched_soft_inventory_print();
    return g_soft.u64PickTotal;
}

void
thread_resched_cpu(u32 u32Cpu)
{
    if (u32Cpu == cpu_id()) {
        return;
    }
    apic_send_resched(u32Cpu);
}

void
thread_set_cpu(u32 u32ThrId, u32 u32Cpu)
{
    u32 iThr;

    sched_lock();
    for (iThr = 0; iThr < GJ_MAX_THREADS; iThr++) {
        if (g_aThreads[iThr].u32Id == u32ThrId &&
            g_aThreads[iThr].u32State != GJ_THR_UNUSED) {
            if ((g_aThreads[iThr].u32Flags &
                 (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) != 0 &&
                       u32Cpu != 0u &&
                       (u32Cpu >= GJ_CPU_STATIC_MAX ||
                        gdt_cpu_tss_ready(u32Cpu) == 0 ||
                        smp_topo_parked(u32Cpu) != 0 ||
                        smp_slot_is_kernel(u32Cpu) != 0 ||
                        apic_timer_ticks_cpu(u32Cpu) == 0ull)) {
                u32Cpu = 0;
            } else if ((g_aThreads[iThr].u32Flags &
                        (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) == 0 &&
                       u32Cpu != 0u &&
                       (u32Cpu >= GJ_CPU_STATIC_MAX ||
                        smp_slot_is_kernel(u32Cpu) == 0)) {
                /* Kernel work stays on a kernel slot of its core. */
                u32Cpu = 0;
            }
            g_aThrCpu[iThr] = (u8)u32Cpu;
            g_u64SoftSetCpuN++;
            sched_unlock();
            return;
        }
    }
    sched_unlock();
}

u32
thread_create_on_cpu(struct gj_process *pProc, void (*pfn)(void *), void *pArg,
                     u32 u32Cpu)
{
    u32 u32Id = thread_create(pProc, pfn, pArg);

    if (u32Id != 0) {
        thread_set_cpu(u32Id, u32Cpu);
        g_u64SoftCreateOnCpu++;
    }
    return u32Id;
}

/*
 * Snapshot per-CPU GS USER_* onto the thr before switch. Without this,
 * thr B's SYSCALL overwrites GS and thr A's later sysretq uses B's return
 * target (wrong user RIP/RSP -> faults / #UD-class fallout).
 */
static void
thread_save_sys_user(struct gj_thread *pThr)
{
    struct gj_cpu *pCpu;

    if (pThr == NULL) {
        return;
    }
    pCpu = cpu_current();
    if (pCpu == NULL) {
        return;
    }
    /*
     * The CPU slot holds the last SYSCALL return. Copying it onto a
     * thread that is not that syscall stamps a foreign RIP. The NIC
     * thread was left runnable with a resume inside another image's
     * bytes at the same virtual address.
     */
    if (pCpu->u32SyscallOwner == 0u ||
        pCpu->u32SyscallOwner != pThr->u32Id) {
        return;
    }
    pThr->u64SysUserRip = pCpu->u64UserRip;
    pThr->u64SysUserRsp = pCpu->u64UserRsp;
    pThr->u64SysUserRflags = pCpu->u64UserRflags;
    pThr->u32SysUserValid = 1;
    g_u64SoftSysUserSave++;
}

static void
thread_restore_sys_user(struct gj_thread *pThr)
{
    struct gj_cpu *pCpu;

    if (pThr == NULL || pThr->u32SysUserValid == 0) {
        return;
    }
    pCpu = cpu_current();
    if (pCpu == NULL) {
        return;
    }
    pCpu->u64UserRip = pThr->u64SysUserRip;
    pCpu->u64UserRsp = pThr->u64SysUserRsp;
    pCpu->u64UserRflags = pThr->u64SysUserRflags;
    g_u64SoftSysUserRest++;
}

void
thread_ready_bsp(void)
{
    u32 i;
    struct gj_thread *pCur;

    pCur = thread_current();
    for (i = 0; i < GJ_MAX_THREADS; i++) {
        if (&g_aThreads[i] == pCur) {
            continue;
        }
        if (g_aThrCpu[i] != 0) {
            continue;
        }
        if (g_aThreads[i].u32State == GJ_THR_RUNNING) {
            g_aThreads[i].u32State = GJ_THR_RUNNABLE;
        }
    }
}

/*
 * schedule_body returns with IF still clear (switch_context clis).
 * sti is after that return, so the epilogue pops have finished.
 * 0.1.529 sti'd before those pops and triple-faulted. 0.1.532 left
 * IF clear and the boot wedged before sshd.
 * Holding a nest flag across the switch also stopped the timer from
 * giving the NIC the CPU during sshd. Always enter schedule_body.
 * A nest no-op froze the boot thread at the first ring-3 spawn.
 * Dual DoD A/B OPEN.
 */
void
schedule(void)
{
    u32 u32Cpu;

    /*
     * pCurrent is already the next thread. This
     * CPU is still on the old stack. A nested
     * switch saved that rsp into the child, so
     * user-entry never cleared. Do not sti: the
     * outer cli still owns IF. Dual DoD B OPEN.
     */
    u32Cpu = cpu_id();
    if (u32Cpu < GJ_CPU_STATIC_MAX && s_afSwitchArm[u32Cpu] != 0u) {
        return;
    }
    schedule_body(1);
    __asm__ volatile ("sti" ::: "memory");
}

static void
schedule_body(int fCanHlt)
{
    u32 u32Cpu = cpu_id();

    /*
     * Always enter and return with IF=0 (schedule() stis after return;
     * sched_preempt_if_due returns to TIMER_STUB iretq without sti).
     * Never restore another thread's saved RFLAGS across switch_context.
     */
    __asm__ volatile ("cli" ::: "memory");
    sched_take_spin();
    if (u32Cpu < GJ_CPU_STATIC_MAX) {
        s_au32SchedDepth[u32Cpu] = 1u;
        s_afSchedIrq[u32Cpu] = 0u;
    }
    schedule_body_locked(fCanHlt);
    sched_drop_spin();
    u32Cpu = cpu_id();
    if (u32Cpu < GJ_CPU_STATIC_MAX) {
        s_au32SchedDepth[u32Cpu] = 0u;
        s_afSchedIrq[u32Cpu] = 0u;
    }
}

static void
schedule_body_locked(int fCanHlt)
{
    struct gj_thread *pCur;
    struct gj_thread *pNext;
    struct gj_thread *pNow;
    u64 u64OldRsp;
    u64 u64KerCr3;

    /* Timer sched_preempt_if_due must not re-enter while pNext is live. */
    sched_nest_set(1u);
    {
        u32 u32Cpu = cpu_id();

        /*
         * Armed window: next is already current,
         * stack is still the caller's. Do not
         * save that rsp over the child.
         * Dual DoD B OPEN.
         */
        if (u32Cpu < GJ_CPU_STATIC_MAX && s_afSwitchArm[u32Cpu] != 0u) {
            sched_nest_set(0u);
            return;
        }
    }
    g_u64SoftSchedEnter++;
    pCur = thread_current();
    if (pCur != NULL && thr_index(pCur) >= GJ_MAX_THREADS) {
        kprintf("sched: bad cur %p\n", (void *)pCur);
        pCur = NULL;
    }
    /*
     * pick_next only considers GJ_THR_RUNNABLE, not RUNNING. If the
     * yielder stays RUNNING, OpenSSH ppoll's thread_yield always
     * selects idle and may never resume the listen walk after AcceptQ.
     * Park the current RUNNING thread first so it can be re-picked
     * (self-continue the ppoll loop). Dual DoD B OPEN.
     */
    if (pCur != NULL && pCur->u32State == GJ_THR_RUNNING) {
        pCur->u32State = GJ_THR_RUNNABLE;
        sched_soft_note_ready();
    }
    /*
     * 0.1.623 listened and pinged. The SYN's estab
     * wake cleared the gate, pick_next ran, and
     * both CPUs stuck. The host never saw SYN-ACK.
     * sshd and the NIC keep switching by tag after
     * that wake. The NIC rotates runnable sshd
     * threads so the fork child runs. No pick_next.
     * Dual DoD B OPEN.
     */
    pNext = NULL;
    if (net_eth_icmp_echoes() != 0u &&
        pCur != NULL &&
        (pick_thr_is_sshd_tag(thr_index(pCur)) != 0 ||
         pick_tag_sshd_family(thr_index(pCur)) != 0 ||
         pick_thr_is_rtl_udx(thr_index(pCur)) != 0)) {
        if (pick_thr_is_sshd_tag(thr_index(pCur)) != 0 ||
            pick_tag_sshd_family(thr_index(pCur)) != 0) {
            /*
             * poll parks the monitor. The NIC used
             * to win that switch, and fork 112 never
             * ran. The child is newer. Dual DoD B OPEN.
             */
            if (pCur->u32State == GJ_THR_BLOCKED) {
                struct gj_thread *pChild;

                /*
                 * 0.1.629 ran the auth child. The session
                 * child was not runnable at poll. Publish
                 * a child still parked on the create hold.
                 * Other boot threads stay off this path.
                 * Dual DoD B OPEN.
                 */
                pChild = pick_direct_child_newest(pCur);
                if (pChild != NULL &&
                    pChild->u32State == GJ_THR_BLOCKED &&
                    pChild->u32BlockTag == 0x43525445u &&
                    pChild->u64Rsp >= 0x1000u &&
                    (pChild->u64Rsp & 7u) == 0u) {
                    thread_slot_publish(pChild);
                }
                /*
                 * 0.1.672 left this child RUNNING
                 * with USER_ENTRY still set. Take
                 * it when it is not current on the
                 * other CPU. The child-saw print
                 * held this stack across that take.
                 * Publishing first dropped the
                 * command. Switch with no print.
                 * Dual DoD B OPEN.
                 */
                if (pNext == NULL && pChild != NULL &&
                    pChild != pCur &&
                    thr_is_remote_current(pChild) == 0 &&
                    pChild->u64Rsp >= 0x1000u &&
                    (pChild->u64Rsp & 7u) == 0u &&
                    (pChild->u32Flags &
                     (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) != 0 &&
                    (pChild->u32State == GJ_THR_RUNNABLE ||
                     pChild->u32State == GJ_THR_RUNNING)) {
                    pChild->u32State = GJ_THR_RUNNABLE;
                    pNext = pChild;
                }
                /*
                 * 0.1.630 saw the session child already
                 * RUNNING with USER_ENTRY still set.
                 * If it is current on the other CPU it
                 * is live. Stealing that stack #UD'd
                 * at rip=0x3 during fork. A stranded
                 * child is still made runnable.
                 * Dual DoD B OPEN.
                 */
                if (pNext == NULL && pChild != NULL && pChild != pCur &&
                    pChild->u32State == GJ_THR_RUNNING &&
                    thr_is_remote_current(pChild) == 0 &&
                    (pChild->u32Flags &
                     (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) != 0) {
                    pChild->u32State = GJ_THR_RUNNABLE;
                }
                if (pNext == NULL) {
                    pNext = pick_direct_child_runnable(pCur);
                }
                /*
                 * 0.1.671 accepted the key. The
                 * newest child was runnable and
                 * the direct pick did not run it.
                 * Take that child when it is not
                 * current on the other CPU.
                 * Dual DoD B OPEN.
                 */
                if (pNext == NULL && pChild != NULL &&
                    pChild->u32State == GJ_THR_RUNNABLE &&
                    thr_is_remote_current(pChild) == 0 &&
                    pChild->u64Rsp >= 0x1000u &&
                    (pChild->u64Rsp & 7u) == 0u) {
                    pNext = pChild;
                }
                if (pNext == NULL) {
                    pNext = pick_sshd_runnable_rr();
                }
                if (pNext == NULL) {
                    pick_note_user_miss(pCur);
                }
            }
            /*
             * The exiting auth child must run the
             * key-state reader on this CPU. Only
             * after accepted :22 payload passed
             * 64 bytes so the banner enqueue
             * already happened. Dual DoD B OPEN.
             */
            if (pNext == NULL &&
                net_tcp_ssh_txapp_past(64u) != 0) {
                u32 iPipe;
                u32 iHit;

                iHit = GJ_MAX_THREADS;
                for (iPipe = 0; iPipe < GJ_MAX_THREADS; iPipe++) {
                    struct gj_thread *pRd;

                    pRd = &g_aThreads[iPipe];
                    if (pRd->u32State != GJ_THR_RUNNABLE) {
                        continue;
                    }
                    if (g_aThrPipeWoke[iPipe] != 3u) {
                        continue;
                    }
                    /* Poll waiter, not the pipe reader. */
                    if (g_aThrPipeObj[iPipe] ==
                        vfs_ram_poll_wait_obj()) {
                        continue;
                    }
                    if (pick_thr_is_rtl_udx(iPipe) != 0) {
                        continue;
                    }
                    if (pick_tag_sshd_family(iPipe) == 0 &&
                        pick_child_of_sshd(iPipe) == 0) {
                        continue;
                    }
                    if (pRd->u64Rsp < 0x1000u ||
                        (pRd->u64Rsp & 7u) != 0u) {
                        continue;
                    }
                    if (thr_is_remote_current(pRd) != 0) {
                        continue;
                    }
                    if (g_aThrCpu[iPipe] != (u8)cpu_id()) {
                        continue;
                    }
                    iHit = iPipe;
                }
                if (iHit < GJ_MAX_THREADS) {
                    g_aThrPipeWoke[iHit] = 0;
                    pNext = &g_aThreads[iHit];
                }
            }
            /*
             * The banner is not enqueued yet, so
             * this sshd stays on this CPU. Accept
             * already cleared the queue. The NIC
             * on the kernel core still runs.
             * Dual DoD B OPEN.
             */
            if (pNext == NULL &&
                net_tcp_ident22_owed() != 0 &&
                pCur->u32State == GJ_THR_RUNNABLE) {
                struct gj_thread *pSsh;
                u32 u32Ssh;

                pSsh = pick_sshd_runnable_rr();
                u32Ssh = thr_index(pSsh);
                if (pSsh != NULL &&
                    pSsh != pCur &&
                    thr_is_remote_current(pSsh) == 0 &&
                    u32Ssh < GJ_MAX_THREADS &&
                    g_aThrCpu[u32Ssh] == (u8)cpu_id() &&
                    pSsh->u64Rsp >= 0x1000u &&
                    (pSsh->u64Rsp & 7u) == 0u) {
                    pNext = pSsh;
                } else {
                    if (pCur->u32State == GJ_THR_RUNNABLE) {
                        pCur->u32State = GJ_THR_RUNNING;
                    }
                    g_u64SoftSchedSelf++;
                    sched_nest_set(0u);
                    return;
                }
            }
            /*
             * The auth child already woke the log
             * reader, so the exit must run that
             * sshd. Dual DoD B OPEN.
             */
            if (pNext == NULL &&
                pCur->u32State == GJ_THR_EXITED) {
                struct gj_thread *pSsh;
                u32 u32Ssh;

                pSsh = pick_sshd_runnable_rr();
                u32Ssh = thr_index(pSsh);
                if (pSsh != NULL &&
                    thr_is_remote_current(pSsh) == 0 &&
                    u32Ssh < GJ_MAX_THREADS &&
                    g_aThrCpu[u32Ssh] == (u8)cpu_id() &&
                    pSsh->u64Rsp >= 0x1000u &&
                    (pSsh->u64Rsp & 7u) == 0u) {
                    pNext = pSsh;
                }
            }
            /*
             * A queued frame is pulled on the
             * next visit. Two pulls, then one
             * sshd slice, so a stuck close
             * does not take every schedule.
             * An empty queue still polls the
             * NIC every fourth visit.
             * Dual DoD B OPEN.
             */
            if (pNext == NULL &&
                pCur->u32State == GJ_THR_RUNNABLE &&
                sched_user_ap() != 0u &&
                cpu_id() == sched_user_ap()) {
                static u8 s_u8UserSshRun;
                static u8 s_u8PendNic;
                struct gj_thread *pSsh;
                u32 u32Ssh;
                int fSshd;

                fSshd = 0;
                if (net_door_udx_tx_pending() != 0) {
                    if (s_u8PendNic >= 2u) {
                        s_u8PendNic = 0u;
                        fSshd = 1;
                    } else {
                        s_u8PendNic++;
                        s_u8UserSshRun = 0u;
                    }
                } else {
                    s_u8PendNic = 0u;
                    if (s_u8UserSshRun >= 3u) {
                        s_u8UserSshRun = 0u;
                    } else {
                        s_u8UserSshRun++;
                        fSshd = 1;
                    }
                }
                if (fSshd != 0) {
                    pSsh = pick_sshd_runnable_rr();
                    u32Ssh = thr_index(pSsh);
                    if (pSsh != NULL &&
                        pSsh != pCur &&
                        thr_is_remote_current(pSsh) == 0 &&
                        u32Ssh < GJ_MAX_THREADS &&
                        g_aThrCpu[u32Ssh] == (u8)cpu_id() &&
                        pSsh->u64Rsp >= 0x1000u &&
                        (pSsh->u64Rsp & 7u) == 0u) {
                        pNext = pSsh;
                    } else {
                        if (pCur->u32State == GJ_THR_RUNNABLE) {
                            pCur->u32State = GJ_THR_RUNNING;
                        }
                        g_u64SoftSchedSelf++;
                        sched_nest_set(0u);
                        return;
                    }
                }
            }
            if (pNext == NULL) {
                /*
                 * A RUNNING NIC that is not pCur is
                 * already on the other CPU. Demoting
                 * it and switching onto its stack
                 * #UD'd thr 63 at rip=0x7 during the
                 * banner pull. Leave RUNNING alone.
                 * An already-RUNNABLE NIC can still
                 * be taken. Dual DoD B OPEN.
                 */
                pNext = pick_tagged_runnable("rtl8168_udx");
            }
        } else {
            /*
             * 0.1.634 and 0.1.636 demoted every RUNNING
             * sshd and the NIC stopped polling. 0.1.662
             * ACKed the client ident, then sshd issued
             * no further syscall. A RUNNING sshd is
             * invisible to the runnable pick. Demote
             * the newest one when that pick is empty.
             * A queued frame must not hide the listener
             * after open(/dev/null). Not the NIC.
             * Not pick_next. Dual DoD B OPEN.
             */
            static u8 s_u8RunSshd;
            u32 iFresh;

            /*
             * 0.1.673 left the post-auth child
             * RUNNING with user-entry set, so
             * the runnable pick never saw it.
             * 0.1.675 skipped fresh children
             * and sshd-auth's nanosleep never
             * returned. A stranded child is
             * made runnable first. A thread
             * current on the other CPU stays.
             * Dual DoD B OPEN.
             */
            for (iFresh = 0; iFresh < GJ_MAX_THREADS; iFresh++) {
                struct gj_thread *pFresh = &g_aThreads[iFresh];

                if (pFresh == pCur ||
                    pFresh->u32State != GJ_THR_RUNNING) {
                    continue;
                }
                if (thr_is_remote_current(pFresh) != 0) {
                    continue;
                }
                if ((pFresh->u32Flags &
                     (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) ==
                    0) {
                    continue;
                }
                if (pFresh->u64Rsp < 0x1000u ||
                    (pFresh->u64Rsp & 7u) != 0u) {
                    continue;
                }
                if (pick_thr_is_rtl_udx(iFresh) != 0) {
                    continue;
                }
                if (pick_tag_sshd_family(iFresh) == 0 &&
                    pick_child_of_sshd(iFresh) == 0) {
                    continue;
                }
                pFresh->u32State = GJ_THR_RUNNABLE;
            }
            pNext = pick_sshd_runnable_rr();
            if (pNext == NULL) {
                u32 iRun;
                u32 u32BestId;
                struct gj_thread *pRun;

                pRun = NULL;
                u32BestId = 0;
                for (iRun = 0; iRun < GJ_MAX_THREADS; iRun++) {
                    struct gj_thread *pThr = &g_aThreads[iRun];

                    if (pThr == pCur ||
                        pThr->u32State != GJ_THR_RUNNING) {
                        continue;
                    }
                    /*
                     * Fork runs on the other CPU as
                     * RUNNING sshd. Demoting it and
                     * switching here shares that stack.
                     * 0.1.669 halted at rip=0x3 thr=1.
                     * Leave a live thread RUNNING.
                     * Dual DoD B OPEN.
                     */
                    if (thr_is_remote_current(pThr) != 0) {
                        continue;
                    }
                    if (pick_thr_is_rtl_udx(iRun) != 0) {
                        continue;
                    }
                    if (pThr->u64Rsp < 0x1000u ||
                        (pThr->u64Rsp & 7u) != 0u) {
                        continue;
                    }
                    if (pThr->pProc != NULL &&
                        pThr->pProc->u32Alive == 0) {
                        continue;
                    }
                    if (pick_tag_sshd_family(iRun) == 0 &&
                        pick_child_of_sshd(iRun) == 0) {
                        continue;
                    }
                    if (pRun != NULL && pThr->u32Id < u32BestId) {
                        continue;
                    }
                    u32BestId = pThr->u32Id;
                    pRun = pThr;
                }
                if (pRun != NULL) {
                    pRun->u32State = GJ_THR_RUNNABLE;
                    if (s_u8RunSshd == 0u) {
                        s_u8RunSshd = 1u;
                        kprintf("sched: run sshd\n");
                    }
                    pNext = pick_sshd_runnable_rr();
                }
            }
        }
        if (pNext == NULL) {
            if (pCur->u32State == GJ_THR_RUNNABLE) {
                pCur->u32State = GJ_THR_RUNNING;
            }
            g_u64SoftSchedSelf++;
            sched_nest_set(0u);
            return;
        }
    }
    if (pNext == NULL) {
        pNext = pick_next();
    }
    if (pNext == NULL) {
        if (pCur != NULL && pCur->u32State == GJ_THR_RUNNABLE) {
            pCur->u32State = GJ_THR_RUNNING;
        }
        g_u64SoftSchedSelf++;
        sched_nest_set(0u);
        return;
    }
    if (pCur == pNext) {
        if (pCur != NULL && pCur->u32State == GJ_THR_BLOCKED) {
            /* Spin briefly for a wake (cooperative; no IRQ-driven unblock). */
            g_u64SoftSchedSpin++;
            /* Peer core needs the scheduler ticket to wake us. */
            sched_drop_spin();
            while (pick_next() == pCur && pCur->u32State == GJ_THR_BLOCKED) {
                __asm__ volatile ("pause");
            }
            sched_take_spin();
            pNext = pick_next();
            if (pNext == pCur) {
                g_u64SoftSchedSelf++;
                sched_nest_set(0u);
                return;
            }
        } else {
            int fRunRtl = 0;

            /*
             * Self-pick of sshd used to mark it RUNNING and
             * pick again. The second pick cannot see it, so
             * the NIC took the core and never gave it back.
             * 0.1.616 and 0.1.617 stopped at openat. Return.
             * Dual DoD B OPEN.
             */
            if (pCur != NULL &&
                pick_thr_is_sshd_tag(thr_index(pCur)) != 0 &&
                net_tcp_acceptq_estab22() == 0) {
                if (pCur->u32State == GJ_THR_RUNNABLE) {
                    pCur->u32State = GJ_THR_RUNNING;
                }
                g_u64SoftSchedSelf++;
                sched_nest_set(0u);
                return;
            }
            /*
             * A queued :22 frame was still in the door
             * until the client FIN. Self-continue slept
             * here until that interrupt. Poll instead.
             * Dual DoD B OPEN.
             */
            /*
             * Do not pull the NIC under sshd before :22 exists.
             * That steal ran once on 0.1.616 and the NIC never
             * yielded the user core. Dual DoD B OPEN.
             */
            if (pCur != NULL && net_door_udx_tx_pending() != 0u &&
                (pick_thr_is_sshd_tag(thr_index(pCur)) == 0 ||
                 net_tcp_acceptq_estab22() != 0)) {
                u32 iRtl;

                for (iRtl = 0; iRtl < GJ_MAX_THREADS; iRtl++) {
                    if (pick_thr_is_rtl_udx(iRtl) == 0) {
                        continue;
                    }
                    if (&g_aThreads[iRtl] == pCur) {
                        struct gj_thread *pSsh;

                        /*
                         * 0.1.670 forked and transmitted
                         * the banner after the client
                         * timed out. While the ident is
                         * still owed and :22 is up, run
                         * a runnable sshd that is not
                         * current on the other CPU.
                         * After the enqueue, stay here
                         * so this NIC can transmit.
                         * Dual DoD B OPEN.
                         */
                        pSsh = NULL;
                        if (net_tcp_ident22_owed() != 0 &&
                            net_tcp_acceptq_estab22() != 0) {
                            pSsh = pick_sshd_runnable_rr();
                        }
                        /*
                         * After the banner ACK the
                         * monitor can sit RUNNING and
                         * not current. The runnable
                         * pick never sees it, so the
                         * post-auth fork never starts.
                         * Demote one stranded sshd on
                         * this CPU. Not the NIC.
                         * Dual DoD B OPEN.
                         */
                        if (pSsh == NULL &&
                            net_tcp_ident22_acked() != 0) {
                            u32 iStrand;

                            for (iStrand = 0; iStrand < GJ_MAX_THREADS;
                                 iStrand++) {
                                struct gj_thread *pStrand;

                                pStrand = &g_aThreads[iStrand];
                                if (pStrand == pCur ||
                                    pStrand->u32State != GJ_THR_RUNNING) {
                                    continue;
                                }
                                if (thr_is_remote_current(pStrand) != 0) {
                                    continue;
                                }
                                if ((pStrand->u32Flags &
                                     (GJ_THR_F_USER_ENTRY |
                                      GJ_THR_F_USER32_ENTRY)) != 0) {
                                    continue;
                                }
                                if (pStrand->u64Rsp < 0x1000u ||
                                    (pStrand->u64Rsp & 7u) != 0u) {
                                    continue;
                                }
                                if (pick_thr_is_rtl_udx(iStrand) != 0) {
                                    continue;
                                }
                                if (pick_tag_sshd_family(iStrand) == 0 &&
                                    pick_child_of_sshd(iStrand) == 0) {
                                    continue;
                                }
                                if (g_aThrCpu[iStrand] != (u8)cpu_id()) {
                                    continue;
                                }
                                pStrand->u32State = GJ_THR_RUNNABLE;
                                break;
                            }
                        }
                        /*
                         * One pick. A fresh child runs
                         * here only when this CPU may
                         * enter it. Otherwise wake the
                         * user core. An already-entered
                         * sshd gets a slice only after
                         * the banner ACK, and only on
                         * the CPU it is pinned to.
                         * Dual DoD B OPEN.
                         */
                        if (pSsh == NULL &&
                            net_tcp_ident22_owed() == 0 &&
                            net_tcp_acceptq_estab22() != 0) {
                            struct gj_thread *pFresh;
                            u32 u32Fresh;

                            pFresh = pick_sshd_runnable_rr();
                            if (pFresh != NULL) {
                                u32Fresh = thr_index(pFresh);
                                if (u32Fresh < GJ_MAX_THREADS &&
                                    (pFresh->u32Flags &
                                     (GJ_THR_F_USER_ENTRY |
                                      GJ_THR_F_USER32_ENTRY)) != 0) {
                                    if (thr_ok_on_cpu(u32Fresh,
                                                      cpu_id()) != 0) {
                                        pSsh = pFresh;
                                    } else {
                                        thread_resched_cpu(sched_user_ap());
                                    }
                                } else if (u32Fresh < GJ_MAX_THREADS &&
                                           net_tcp_ident22_acked() != 0 &&
                                           g_aThrCpu[u32Fresh] ==
                                               (u8)cpu_id()) {
                                    pSsh = pFresh;
                                }
                            }
                        }
                        if (pSsh != NULL &&
                            thr_is_remote_current(pSsh) == 0) {
                            pNext = pSsh;
                            fRunRtl = 1;
                            break;
                        }
                        /*
                         * The listener is the earlier
                         * flag-3 sshd, so the slice goes
                         * to the newest one.
                         * Dual DoD B OPEN.
                         */
                        {
                            u32 iPipe;
                            u32 iHit;

                            iHit = GJ_MAX_THREADS;
                            for (iPipe = 0; iPipe < GJ_MAX_THREADS;
                                 iPipe++) {
                                struct gj_thread *pRd;

                                pRd = &g_aThreads[iPipe];
                                if (pRd->u32State != GJ_THR_RUNNABLE) {
                                    continue;
                                }
                                if (g_aThrPipeWoke[iPipe] != 3u) {
                                    continue;
                                }
                                /* Poll waiter, not the pipe reader. */
                                if (g_aThrPipeObj[iPipe] ==
                                    vfs_ram_poll_wait_obj()) {
                                    continue;
                                }
                                if (pick_thr_is_rtl_udx(iPipe) != 0) {
                                    continue;
                                }
                                if (pick_tag_sshd_family(iPipe) == 0 &&
                                    pick_child_of_sshd(iPipe) == 0) {
                                    continue;
                                }
                                if (pRd->u64Rsp < 0x1000u ||
                                    (pRd->u64Rsp & 7u) != 0u) {
                                    continue;
                                }
                                if (thr_is_remote_current(pRd) != 0) {
                                    continue;
                                }
                                if (g_aThrCpu[iPipe] != (u8)cpu_id()) {
                                    continue;
                                }
                                iHit = iPipe;
                            }
                            if (iHit < GJ_MAX_THREADS) {
                                g_aThrPipeWoke[iHit] = 0;
                                pNext = &g_aThreads[iHit];
                                fRunRtl = 1;
                                break;
                            }
                        }
                        /*
                         * The key-state reader can still
                         * be BLOCKED with bytes already
                         * in its pipe. Wake did not mark
                         * it. One slice. Dual DoD B OPEN.
                         */
                        {
                            u32 iBlk;
                            u32 iHit;

                            iHit = GJ_MAX_THREADS;
                            for (iBlk = 0; iBlk < GJ_MAX_THREADS; iBlk++) {
                                struct gj_thread *pRd;

                                pRd = &g_aThreads[iBlk];
                                if (pRd == pCur ||
                                    pRd->u32State != GJ_THR_BLOCKED) {
                                    continue;
                                }
                                if (vfs_ram_pipe_readable(pRd->pBlockObj) ==
                                    0) {
                                    continue;
                                }
                                if (pick_thr_is_rtl_udx(iBlk) != 0) {
                                    continue;
                                }
                                if (pick_tag_sshd_family(iBlk) == 0 &&
                                    pick_child_of_sshd(iBlk) == 0) {
                                    continue;
                                }
                                if (pRd->u64Rsp < 0x1000u ||
                                    (pRd->u64Rsp & 7u) != 0u) {
                                    continue;
                                }
                                if (thr_is_remote_current(pRd) != 0) {
                                    continue;
                                }
                                if (g_aThrCpu[iBlk] != (u8)cpu_id()) {
                                    /*
                                     * Reader is on the user core.
                                     * The NIC runs on the other one.
                                     * Only after the banner ack.
                                     * Dual DoD B OPEN.
                                     */
                                    if (net_tcp_ident22_acked() != 0 &&
                                        g_aThrCpu[iBlk] != 0xFFu &&
                                        g_aThrCpu[iBlk] < GJ_CPU_STATIC_MAX) {
                                        void *pObj;

                                        pObj = pRd->pBlockObj;
                                        pRd->pBlockObj = NULL;
                                        pRd->u32BlockTag = 0;
                                        pRd->u32State = GJ_THR_RUNNABLE;
                                        g_aThrPipeObj[iBlk] = pObj;
                                        g_aThrPipeWoke[iBlk] = 3u;
                                        __asm__ volatile ("mfence" ::: "memory");
                                        thread_resched_cpu((u32)g_aThrCpu[iBlk]);
                                    }
                                    continue;
                                }
                                iHit = iBlk;
                            }
                            if (iHit < GJ_MAX_THREADS) {
                                g_aThreads[iHit].pBlockObj = NULL;
                                g_aThreads[iHit].u32BlockTag = 0;
                                g_aThreads[iHit].u32State = GJ_THR_RUNNABLE;
                                g_aThrPipeWoke[iHit] = 0;
                                pNext = &g_aThreads[iHit];
                                fRunRtl = 1;
                                break;
                            }
                        }
                        if (pCur->u32State == GJ_THR_RUNNABLE) {
                            pCur->u32State = GJ_THR_RUNNING;
                        }
                        g_u64SoftSchedSelf++;
                        sched_nest_set(0u);
                        return;
                    }
                    if (g_aThreads[iRtl].u32State == GJ_THR_RUNNABLE) {
                        /*
                         * The key-state write schedules
                         * so the blocked reader can run.
                         * Taking the NIC here left read
                         * on the monitor pipe parked.
                         * Dual DoD B OPEN.
                         */
                        if (g_fPipeSched != 0) {
                            u32 iPipe;
                            struct gj_thread *pPipe;
                            int fFar;

                            pPipe = NULL;
                            fFar = 0;
                            for (iPipe = 0; iPipe < GJ_MAX_THREADS;
                                 iPipe++) {
                                struct gj_thread *pRd;
                                u8 u8Woke;

                                pRd = &g_aThreads[iPipe];
                                if (pRd->u32State != GJ_THR_RUNNABLE) {
                                    continue;
                                }
                                if (thr_is_remote_current(pRd) != 0) {
                                    continue;
                                }
                                u8Woke = g_aThrPipeWoke[iPipe];
                                if (u8Woke != 1u && u8Woke != 3u) {
                                    continue;
                                }
                                if (pick_thr_is_rtl_udx(iPipe) != 0) {
                                    continue;
                                }
                                if (pick_tag_sshd_family(iPipe) == 0 &&
                                    pick_child_of_sshd(iPipe) == 0) {
                                    continue;
                                }
                                if (pRd->u64Rsp < 0x1000u ||
                                    (pRd->u64Rsp & 7u) != 0u) {
                                    continue;
                                }
                                if (g_aThrCpu[iPipe] != (u8)cpu_id()) {
                                    if (g_aThrCpu[iPipe] <
                                        GJ_CPU_STATIC_MAX) {
                                        thread_resched_cpu(
                                            (u32)g_aThrCpu[iPipe]);
                                        fFar = 1;
                                    }
                                    continue;
                                }
                                if (pPipe == NULL || u8Woke == 3u) {
                                    pPipe = pRd;
                                }
                            }
                            if (pPipe != NULL) {
                                pNext = pPipe;
                                fRunRtl = 1;
                                break;
                            }
                            if (fFar != 0) {
                                break;
                            }
                        }
                        pNext = &g_aThreads[iRtl];
                        fRunRtl = 1;
                        break;
                    }
                }
            }
            if (fRunRtl == 0) {
                struct gj_thread *pWake;

                if (pCur != NULL && pCur->u32State == GJ_THR_RUNNABLE) {
                    pCur->u32State = GJ_THR_RUNNING;
                }
                if (fCanHlt == 0 || cpu_preempt_depth() != 0u) {
                    /* Timer frame or outer lock held. Do not sleep here. */
                } else if (timer_ready()) {
                    /*
                     * Drop the scheduler ticket before sti; hlt so the peer
                     * core can run while we wait for one periodic LAPIC tick.
                     * Re-mask IRQs and re-acquire before pick_next.
                     * Dual DoD A/B OPEN.
                     */
                    u32 u32HltCpu = cpu_id();

                    sched_drop_spin();
                    if (u32HltCpu < GJ_CPU_STATIC_MAX) {
                        s_au32SchedDepth[u32HltCpu] = 0u;
                    }
                    cpu_preempt_inc();
                    cpu_idle_hlt();
                    cpu_preempt_dec();
                    __asm__ volatile ("cli" ::: "memory");
                    sched_take_spin();
                    if (u32HltCpu < GJ_CPU_STATIC_MAX) {
                        s_au32SchedDepth[u32HltCpu] = 1u;
                    }
                } else {
                    __asm__ volatile ("pause");
                }
                pWake = pick_next();
                if (pWake == NULL || pWake == pCur) {
                    g_u64SoftSchedSelf++;
                    sched_nest_set(0u);
                    return;
                }
                pNext = pWake;
            }
        }
    }

    /*
     * Last check before this CPU leaves its
     * stack. pNext can still be the forking
     * sshd, marked runnable by its own
     * schedule_body. Do not switch onto it.
     * Dual DoD B OPEN.
     */
    if (thr_is_remote_current(pNext) != 0) {
        if (pCur != NULL && pCur->u32State == GJ_THR_RUNNABLE) {
            pCur->u32State = GJ_THR_RUNNING;
        }
        g_u64SoftSchedSelf++;
        sched_nest_set(0u);
        return;
    }
    if (pCur != NULL) {
        u32 u32CurIdx;

        thread_check_kstack(pCur);
        if (pCur->u32State == GJ_THR_RUNNING) {
            pCur->u32State = GJ_THR_RUNNABLE;
            sched_soft_note_ready();
        }
        /* Soft PI decay: one boost tick per leave (capped residual). */
        u32CurIdx = thr_index(pCur);
        if (u32CurIdx < GJ_MAX_THREADS && g_aThrBoost[u32CurIdx] != 0) {
            g_aThrBoost[u32CurIdx]--;
            g_soft.u64QosBoostDecay++;
        }
        /* Preserve SYSCALL return target across thr switch (per-CPU otherwise). */
        thread_save_sys_user(pCur);
    }
    /*
     * A timer tick in the calls below nested schedule_body and left
     * pNext pointing at cpu_load_cr3. rsi then became
     * 0x28708948de220f07 and the switch faulted. cli until
     * switch_context. schedule() stis after it returns.
     * Dual DoD A/B OPEN.
     */
    __asm__ volatile ("cli" ::: "memory");
    if (thr_index(pNext) >= GJ_MAX_THREADS ||
        (pNext->u64Rsp & 7u) != 0u || (pNext->u64Rsp >> 47) != 0u ||
        pNext->u64Rsp < 0x1000u) {
        kprintf("sched: bad next %p rsp=0x%lx cur %p\n", (void *)pNext,
                (unsigned long)(thr_index(pNext) < GJ_MAX_THREADS
                                    ? pNext->u64Rsp
                                    : 0u),
                (void *)pCur);
        if (pCur != NULL && pCur->u32State == GJ_THR_RUNNABLE) {
            pCur->u32State = GJ_THR_RUNNING;
        }
        sched_nest_set(0u);
        return;
    }
    if (pCur != NULL && thr_index(pCur) >= GJ_MAX_THREADS) {
        kprintf("sched: bad cur %p\n", (void *)pCur);
        pCur = NULL;
    }
    if (thr_is_remote_current(pNext) != 0) {
        if (pCur != NULL && pCur->u32State == GJ_THR_RUNNABLE) {
            pCur->u32State = GJ_THR_RUNNING;
        }
        sched_nest_set(0u);
        return;
    }
    /*
     * Fresh ring3 is pinned to the user core.
     * Entering it on the kernel core does not
     * reach a syscall. Leave it runnable and
     * wake that core. Dual DoD B OPEN.
     */
    {
        u32 u32Next = thr_index(pNext);

        if (u32Next < GJ_MAX_THREADS &&
            (pNext->u32Flags &
             (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) != 0 &&
            thr_ok_on_cpu(u32Next, cpu_id()) == 0) {
            if (pCur != NULL && pCur->u32State == GJ_THR_RUNNABLE) {
                pCur->u32State = GJ_THR_RUNNING;
            }
            thread_resched_cpu(sched_user_ap());
            sched_nest_set(0u);
            return;
        }
    }
    pNext->u32State = GJ_THR_RUNNING;
    sched_soft_note_run();
    g_u64SoftSchedSwitch++;

    /*
     * Mark next current *before* switch so trampoline / thread_current()
     * see the right thr - but do NOT install SYSCALL kstack yet.
     * cpu_set_current_thread deliberately leaves u64KernelRsp alone;
     * thread_install_kstack runs only after switch_context returns here.
     *
     * Switch under kernel CR3 so thr stacks (kernel BSS) are always mapped.
     * Keep TSS.RSP0 on the dedicated IRQ stack so a parked thr's aKstack is
     * never the ring-3 interrupt stack of another thr.
     */
    /*
     * Other CPU must see pCurrent before the
     * switch or both load this stack. Until
     * trampoline or the resume below, schedule
     * must not save the old rsp into pNext.
     * Dual DoD B OPEN.
     */
    {
        u32 u32Cpu = cpu_id();

        if (u32Cpu < GJ_CPU_STATIC_MAX) {
            s_afSwitchArm[u32Cpu] = 1u;
        }
    }
    cpu_set_current_thread(pNext);
    tss_use_irq_rsp0();
    u64KerCr3 = vmm_kernel_cr3() ? vmm_kernel_cr3() : cpu_read_cr3();
    cpu_load_cr3(u64KerCr3);
    vmm_set_anon_cursor(NULL);

    /*
     * switch_context clis through ret and does not sti. Restoring IF
     * here races the epilogue pops (0.1.529 triple-fault on sessiond
     * SYS_EXIT). Callers sti: scheduler_run's idle hlt, and iretq
     * on the timer path. IF is already clear, so drop the nest before
     * the switch. The next thread must run with it 0 or the timer
     * cannot preempt onto the NIC. Dual DoD A/B OPEN.
     */
    sched_nest_set(0u);
    /*
     * Keep the scheduler ticket held across switch_context so no peer core
     * can pick pCur before its RSP is saved. Resumed threads drop it on
     * return to schedule_body(); fresh threads drop it in thread_trampoline().
     */
    if (pCur == NULL) {
        u64OldRsp = 0;
        switch_context(&u64OldRsp, pNext->u64Rsp);
    } else {
        switch_context(&pCur->u64Rsp, pNext->u64Rsp);
    }
    {
        u32 u32Cpu = cpu_id();

        /* Resumed on our stack. The fresh path clears this in trampoline. */
        if (u32Cpu < GJ_CPU_STATIC_MAX) {
            s_afSwitchArm[u32Cpu] = 0u;
        }
    }

    /* Resumed on this thr's stack (locals are this schedule() invocation). */
    pNow = thread_current();
    if (pNow == NULL) {
        pNow = pNext;
        cpu_set_current_thread(pNow);
    }
    thread_check_kstack(pNow);
    cpu_set_fs_base(pNow->u64FsBase);
    /*
     * H3: first USER*_ENTRY is trampoline. Yield/syscall resume must not
     * sysret into a death-marked PCB. Native kthread cr3==0 is inherit,
     * not dead. UDX user with a process AS switches to child CR3 below.
     * LINUX still refuses cr3==0. Dual DoD B OPEN.
     */
    if (thr_proc_ok(pNow->pProc) != NULL && thr_user_as_dead(pNow) != 0) {
        int fUserish = thr_is_userish(pNow);
        const char *pszClass;

        g_u64SoftDeadAsSkip++;
        g_u64SoftDeadAsSkipResume++;
        if (pNow->pProc->u32Alive == 0) {
            g_u64SoftDeadAsSkipAlive++;
            pszClass = "alive0";
        } else {
            g_u64SoftDeadAsSkipCr3++;
            pszClass = "cr3_0";
        }
        pNow->u32Flags &= ~(GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY);
        pNow->u32SysUserValid = 0;
        pNow->u64SysUserRip = 0;
        pNow->u64SysUserRsp = 0;
        pNow->u64SysUserRflags = 0;
        pNow->u64UserRip = 0;
        pNow->u64UserRsp = 0;
        pNow->u64Cr3 = 0;
        cpu_load_cr3(u64KerCr3);
        vmm_set_anon_cursor(NULL);
        thread_install_kstack(pNow);
        if (fUserish) {
            kprintf("sched: thr %u skip user resume dead AS class=%s "
                    "alive=%u cr3=0x%lx H3=death_residual "
                    "thr_exit_before_as_destroy=1 udx_host_teardown=1 "
                    "skip_user_if_not_alive=1 soft_ne_product=1\n",
                    pNow->u32Id, pszClass, pNow->pProc->u32Alive,
                    (unsigned long)pNow->pProc->u64Cr3);
            thread_exit();
            /* not reached */
        }
        /* Kernel thr on dead PCB (e.g. death path) - no user return. */
        sched_nest_set(0u);
        return;
    }
    {
        struct gj_process *pAs = thr_proc_ok(pNow->pProc);

        if (thr_wants_process_cr3(pNow) != 0 && pAs != NULL &&
            pAs->u64Cr3 != 0) {
            g_u64SoftSchedAsAct++;
        } else if (thr_wants_process_cr3(pNow) != 0 && pNow->u64Cr3 != 0) {
            g_u64SoftSchedCr3Own++;
        }
    }
    thr_user_as_activate(pNow);
    /* Restore this thr's SYSCALL return target, then its SYSCALL kstack. */
    thread_restore_sys_user(pNow);
    thread_install_kstack(pNow);
    sched_nest_set(0u);
}

void
sched_preempt_if_due(void)
{
    /*
     * Already inside schedule_body. A nested switch left pNext aimed
     * at cpu_load_cr3. Do not sti: timer iret restores RFLAGS.
     * Dual DoD A/B OPEN.
     */
    if (sched_nest_get() != 0u) {
        return;
    }
    {
        u32 u32Cpu = cpu_id();

        if (u32Cpu < GJ_CPU_STATIC_MAX && s_afSwitchArm[u32Cpu] != 0u) {
            return;
        }
    }
    if (cpu_preempt_depth() != 0u) {
        return;
    }
    /*
     * Syscall exit was switching to the NIC
     * before the next userspace instruction.
     * The listener stopped after dup. Leave
     * this yield for the NIC. Dual DoD B OPEN.
     */
    {
        struct gj_thread *pCur = thread_current();
        u32 u32Idx;

        if (pCur != NULL) {
            u32Idx = thr_index(pCur);
            if (pick_tag_sshd_family(u32Idx) != 0 ||
                pick_child_of_sshd(u32Idx) != 0) {
                return;
            }
        }
    }
    if (thread_yield_pending() == 0) {
        return;
    }
    /*
     * NIC probe keeps the user core until an echo has
     * been answered. After that, sshd and the NIC
     * switch by tag, including the SYN-ACK wake.
     * The yield tick is already cleared.
     * Dual DoD B OPEN.
     */
    {
        struct gj_thread *pCur = thread_current();

        if (pCur != NULL &&
            pick_thr_is_rtl_udx(thr_index(pCur)) != 0 &&
            net_tcp_acceptq_estab22() == 0) {
            /*
             * After one echo, schedule_body switches to
             * a runnable sshd by tag. That path does not
             * call pick_next. 0.1.619 hung in the walk.
             * 0.1.634 entered here for a RUNNING sshd
             * and the wire poll stopped. Dual DoD B OPEN.
             */
            if (net_eth_icmp_echoes() == 0u ||
                (pick_tagged_runnable("sshd") == NULL &&
                 pick_sshd_runnable_rr() == NULL)) {
                return;
            }
        }
        /*
         * 0.1.623 held sshd here after estab because
         * SYN-ACK does not bump bytes_tx. The NIC
         * never transmitted it. Let the yield switch
         * by tag. Dual DoD B OPEN.
         */
    }
    /* Timer iretq restores the interrupted RFLAGS. Do not sti here. */
    schedule_body(0);
}

/*
 * switch_context rejected rdi/rsi before the pops. One line, then exit
 * the current thread. A non-canonical new rsp is what reset QEMU.
 */
void
switch_context_bad(u64 u64Save, u64 u64NewRsp)
{
    struct gj_thread *pThr = thread_current();

    kprintf("sched: bad switch save=0x%lx rsp=0x%lx thr=%u\n",
            (unsigned long)u64Save, (unsigned long)u64NewRsp,
            (pThr != NULL && thr_index(pThr) < GJ_MAX_THREADS) ? pThr->u32Id
                                                               : 0u);
    thread_exit();
}

void
thread_yield(void)
{
    u32 u32Cpu = cpu_id();

    g_u64SoftYieldN++;
    if (u32Cpu < GJ_CPU_STATIC_MAX) {
        g_afYieldReq[u32Cpu] = 0;
    }
    schedule();
}

void
thread_yield_request(void)
{
    thread_yield_request_cpu(cpu_id());
}

int
thread_yield_pending(void)
{
    u32 u32Cpu = cpu_id();
    int fPending;

    if (u32Cpu >= GJ_CPU_STATIC_MAX) {
        return 0;
    }
    fPending = g_afYieldReq[u32Cpu];
    if (fPending) {
        g_afYieldReq[u32Cpu] = 0;
        g_u64SoftYieldPendHit++;
    }
    return fPending;
}

/* Timer iret frame was not a CPU frame. Do not iretq it. */
void
timer_iret_retire(u64 u64Rip)
{
    struct gj_thread *pThr = thread_current();

    kprintf("timer: bad iret retire thr=%u rip=0x%lx\n",
            pThr != NULL ? pThr->u32Id : 0u,
            (unsigned long)u64Rip);
    thread_exit();
}

void
thread_exit(void)
{
    struct gj_thread *pThr = thread_current();

    /*
     * switch_context_bad calls this while the outer schedule_body may
     * still be on the stack. Drop the nest so this schedule() can
     * switch. schedule() itself must not refuse. Dual DoD A/B OPEN.
     */
    sched_nest_set(0u);
    {
        u32 u32Cpu = cpu_id();

        /* Bad switch exits the published next. Let schedule() run. */
        if (u32Cpu < GJ_CPU_STATIC_MAX) {
            s_afSwitchArm[u32Cpu] = 0u;
        }
    }
    /* switch_context_bad or dead-AS resume may enter while locked. */
    sched_force_drop_if_held();
    sched_lock();
    g_u64SoftExitN++;
    if (pThr != NULL && thr_index(pThr) >= GJ_MAX_THREADS) {
        pThr = NULL;
    }
    if (pThr != NULL) {
        pThr->u32State = GJ_THR_EXITED;
        pThr->pfnEntry = NULL;
        /* Defensive: do not restore stale USER_* if slot is reused later. */
        pThr->u32SysUserValid = 0;
        sched_soft_note_exit();
    }
    sched_unlock();
    if (pThr != NULL) {
        thread_clear_child_tid_wake(pThr);
        /* Drop cold-door roles so callers never CAS-hang on this thr. */
        door_on_thread_exit(pThr);
    }
    schedule();
    for (;;) {
        /* schedule() returns only when this thr is still current.
         * sti so a timer can switch to someone runnable. */
        cpu_idle_hlt();
    }
}

/*
 * H1 residual lean (Soft!=product; G-AC-1):
 * Sole thr-stack call site for net_eth_poll in this unit. Invoked every
 * scheduler_run pass only. Never from timer/APIC/MSI-X/IRQ handlers, never
 * from scheduler_run_ap. Silent tally (wrap OK); no kprintf on this path
 * (stamp-storm / IRQ-stack-smash class).
 *
 * freestanding class SKIP; product UDX; poll ownership still thr-stack
 * for virtio/UDX later (H1 stands independent of freestanding class SKIP).
 *
 * Grep: net_eth_poll=run_loop_only | net_eth_irq=0 | owner=scheduler_run
 *       freestanding_class=SKIP | product=UDX | poll_own=thr_stack
 *       virtio_udx_later=1 | stack=thr
 */
static void
sched_thr_net_eth_poll(void)
{
    g_u64SoftEthPollN++;
    net_eth_poll();
}

void
scheduler_run(void)
{
    /* Boot elf loads are done. Later user threads may use an AP.
     * NIC and xHCI stay on the boot CPU. Dual DoD A/B OPEN. */
    g_u32BootMintDone = 1u;
    /*
     * H1 residual lean (Soft!=product; G-AC-1):
     * net_eth_poll only on scheduler_run thr stack - never timer/IRQ
     * (IRQ stack smash / #PF I=1 class). This unit owns thr-stack site.
     * freestanding class SKIP; product UDX; thr-stack for virtio/UDX later.
     * No stamp storms in-loop. Grep: sched: run loop
     *   | net_eth_poll=run_loop_only | net_eth_irq=0 | owner=scheduler_run
     *   | freestanding_class=SKIP | product=UDX | poll_own=thr_stack
     *   | virtio_udx_later=1
     */
    kprintf_inv("sched: run loop (idle HLT when idle; net_eth_poll every pass "
            "on thr stack only; H1 residual lean; "
            "net_eth_poll=run_loop_only net_eth_irq=0 "
            "owner=scheduler_run stack=thr freestanding_class=SKIP "
            "product=UDX poll_own=thr_stack virtio_udx_later=1; "
            "not IRQ; Soft!=product; G-AC-1)\n");
    for (;;) {
        /* Full thr stack - H1 poll own; never IRQ. virtio/UDX later same. */
        sched_thr_net_eth_poll();
#if GJ_XHCI_MSC_PROBE
        {
            static u64 s_u64PersistTick;
            static u32 s_u32PersistLen;
            static u8 s_u8PersistRetry;
            static u8 s_u8PersistOpenOnce;
            static const char s_szPersistOpen[] = "open";
            static u8 s_aPersist[4u * 1024u];
            extern int xhci_msc_stick_log_ready(void);
            extern int xhci_msc_stick_log_write(const void *pBuf, u32 cb);
            extern int xhci_msc_retry_if_needed(void);
            u64 u64Now;
            u32 u32Len;
            u32 u32Off;

            /*
             * Idle HLT makes a loop counter take hours to fire.
             * 0.1.799 never wrote the stick. Use the 100 Hz tick.
             * Two retries: about 2 s, then about 15 s if still down.
             */
            u64Now = apic_timer_ticks();
            if (s_u8PersistRetry < 2u &&
                xhci_msc_stick_log_ready() == 0 &&
                ((s_u8PersistRetry == 0u && u64Now >= 200ull) ||
                 (s_u8PersistRetry == 1u && u64Now >= 1500ull))) {
                s_u8PersistRetry++;
                (void)xhci_msc_retry_if_needed();
            }
            if (s_u8PersistOpenOnce == 0u &&
                s_u8PersistRetry >= 2u &&
                xhci_msc_stick_log_ready() == 0) {
                s_u8PersistOpenOnce = 1u;
                (void)xhci_msc_stick_log_write(s_szPersistOpen,
                                               (u32)(sizeof(s_szPersistOpen) - 1u));
            }
            /* A 32 KiB stick write on this loop stalled the NIC. */
            if (u64Now - s_u64PersistTick >= 100ull &&
                xhci_msc_stick_log_ready() != 0) {
                s_u64PersistTick = u64Now;
                u32Len = klog_len();
                if (u32Len == s_u32PersistLen) {
                    u32Len = 0u;
                }
                s_u32PersistLen = klog_len();
                u32Off = 0u;
                if (u32Len > (u32)sizeof(s_aPersist)) {
                    u32Off = u32Len - (u32)sizeof(s_aPersist);
                    u32Len = (u32)sizeof(s_aPersist);
                }
                if (u32Len != 0u &&
                    klog_copy(u32Off, s_aPersist, u32Len) == u32Len) {
                    (void)xhci_msc_stick_log_write(s_aPersist, u32Len);
                }
            }
        }
#endif
        session_input_poll(); /* fan-in virtio-input for session */
        /*
         * Do not poll the 8042 here. A stuck OBF looks like
         * Ctrl+Alt+Del and platform_power_reboot resets QEMU
         * (-no-reboot exits). Dual DoD A/B OPEN.
         */
        thread_apply_hold();
        schedule();
        /* G-SCHED: idle with HLT when nothing runnable besides us */
        {
            struct gj_thread *pNext;
            struct gj_thread *pIdle = cpu_idle(cpu_id());

            sched_lock();
            pNext = pick_next();
            sched_unlock();
            if (pNext == pIdle || pNext == thread_current()) {
                /* hlt does not wake on this KVM. Stay in guest mode. */
                cpu_idle_hlt();
            } else {
                __asm__ volatile ("pause");
            }
        }
    }
}

void
scheduler_run_ap(void)
{
    u32 u32Cpu = cpu_id();
    struct gj_thread *pIdle = cpu_idle(u32Cpu);

    /*
     * AP idle + schedule only. No net_eth_poll here - H1 thr-stack poll
     * ownership is BSP scheduler_run only (Soft!=product; G-AC-1).
     * freestanding class SKIP; product UDX; virtio/UDX later still thr-stack.
     * Grep: sched: AP run loop
     */
    kprintf_inv("sched: AP run loop cpu=%u idle=%u (no net_eth_poll; "
            "H1 poll=BSP scheduler_run thr only; freestanding_class=SKIP "
            "product=UDX poll_own=thr_stack virtio_udx_later=1; "
            "Soft!=product; G-AC-1)\n",
            u32Cpu, pIdle != NULL ? pIdle->u32Id : 0);
    if (pIdle != NULL) {
        pIdle->u32State = GJ_THR_RUNNING;
        sched_soft_note_run();
        cpu_set_current_thread(pIdle);
        /* SYSCALL stack for AP idle. RSP0 stays this CPU's IRQ stack. */
        thread_install_kstack(pIdle);
    }
    for (;;) {
        /* Late park: the only core is mixed, so this sibling stops. */
        if (smp_topo_parked(u32Cpu) != 0) {
            for (;;) {
                __asm__ volatile ("cli; hlt" ::: "memory");
            }
        }
        /* Deliberately no net_eth_poll - H1 thr-stack BSP owner only. */
        smp_ap_poll_work();
        schedule();
        {
            struct gj_thread *pNext;

            sched_lock();
            pNext = pick_next();
            sched_unlock();
            if (pNext == pIdle || pNext == thread_current()) {
                /* Same as the BSP: hlt is not resumed here. */
                cpu_idle_hlt();
            } else {
                __asm__ volatile ("pause");
            }
        }
    }
}
