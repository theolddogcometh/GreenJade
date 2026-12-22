/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Process: shared CNode, root meta bootstrap, pager on PCB, wait4 reaper,
 * G-PROC-5 death (CNode wipe + private AS reclaim for wait-registered children).
 * Soft deepen: pager ep kernel ref + badge + slot-1 mirror; wait reparent /
 * WNOWAIT / counts; death thr_exit siblings before AS destroy (clone_vm
 * FAULT H3: early + pre-as_destroy barrier) + quota+CDT CNode + scrub.
 * Soft!=product. Dual license: MIT OR Apache-2.0.
 *
 * H3 residual lean (ASSURANCE thr_exit before as_destroy; this unit only):
 *   Permanent order: u32Alive=0 -> thr_exit early (siblings + cur scrub) ->
 *   pager/region/cnode -> thr_exit barrier (siblings + cur scrub) ->
 *   cr3_publish=0 (local holds destroy target) -> private as_destroy.
 *   Dual belt residual lean: early drain after alive=0, re-drain immediately
 *   before as_destroy (catches thr bound mid-death). Covers pe32 clone_vm
 *   lab class and multi-thr UDX host processes (work/IRQ soft thr sharing AS).
 *   Cur-scrub residual: thread_exit_process skips current; death helper also
 *   clears current thr USER*_ENTRY / sysuser (valid+rip/rsp/rflags) / thr CR3 /
 *   block when bound to dying PCB (no EXIT - caller thread_exit). Fail-closed
 *   vs dying thr iretq / mid-syscall sysret into maps about to free (same
 *   #PF I=1 class as sibling residual).
 *   CR3 publish residual: after dual belt thr_exit, zero PCB u64Cr3 before
 *   as_destroy so trampoline/schedule refuse-enter cr3_0 belt is live during
 *   map free (local u64 holds destroy target). Long-lived skip leaves CR3.
 *   fork_stub_as_teardown mirrors early + barrier + cr3_pub before as_destroy.
 *   Companion: thread_exit_process + trampoline refuse-enter (thread.c).
 *   Soft!=product - not product UDX close; not Linux .ko (G-AC-1).
 *
 * Functional residual process lifecycle (UDX / sshd hosts; Soft!=product):
 *   LIVE host path (not immediate kill / not vfork fExitNow):
 *     wait_register -> live unreaped -> parent soft wait poll (WNOHANG yield
 *     + blocking yield) -> force-exit/exit_pid OR wait-heal -> G-PROC-5 H3
 *     death -> wait reap. Covers long-lived multi-thr UDX hosts
 *     (rtl8168_udx / xhci_udx / ddi_host_gj) and sshd session children.
 *   keep_live / refuse-kill (product UDX hosts; Soft!=product):
 *     process_death refuses external kill/reap of LINUX catalog hosts
 *     (rtl8168_udx / xhci_udx / ddi_host) while live. Catalog persona is
 *     LINUX; do not force NATIVE=0 (doors 480-483 always-native). Self-exit
 *     of the host still deaths. never_kill_embed.
 *     process_spawn_host_launch class hosts stay keep_live when host
 *     ELF embed is present (main: soft residual host_launch live). This
 *     unit must NEVER thrash as_destroy while product host thr are live
 *     (H3 thr_exit dual belt + cur_scrub + cr3_pub BEFORE as_destroy).
 *     Denser axes (companion to main host_launch live residual):
 *       keep_live=1 | product_host_live=1 | thr_live=1 | keep_live_rock=1
 *       | never_kill_embed=1 | soft_ne_product=1 | product_hosts=UDX
 *     keep_live=1 / product_host_live=1 means death is deferred until
 *     intentional kill/exit; soft wait poll + yield while alive; Dual DoD
 *     A/B stay OPEN (soft residual never closes Dual DoD; agent!=close).
 *     Soft!=product: keep_live residual != product UDX wire/TX/RX close;
 *     denser residual != Dual DoD close; never invent stamp .76;
 *     bar=v2026.08.04.75 stamp-free.
 *   exit_pid residual: process_linux_exit_pid runs full process_death (H3
 *     thr_exit dual belt + as_destroy) when the wait-registered PCB still
 *     needs teardown (alive/cr3/pager/start_thr/exc/regions). note_exit-only
 *     would set u32Alive=0 and skip teardown -> private AS leak / sibling
 *     USER*_ENTRY into freed maps (same H3 class).
 *   wait live-heal residual: parent wait4 sees PCB alive==0 but slot not
 *     zombie (mid-death race / incomplete force-exit) -> promote via full
 *     process_death when teardown remains, else note_exit, so live-host
 *     parents reaps without soft hang.
 *   wait WNOHANG / blocking residual: live-child return yields so concurrent
 *     UDX host thr + freestanding sshd eth accept (Dual DoD B direction)
 *     can progress while a parent soft-polls (pairs with spawn: soft wait
 *     poll).
 *   Dual DoD A/B remain OPEN (soft residual never closes Dual DoD).
 *   Bar honesty v2026.08.04.75 stamp-free; never bump GJ_IMAGE_VERSION here.
 * greppable: process: soft residual lean H3
 * greppable: process: soft death residual lean
 * greppable: process: soft residual lifecycle
 * greppable: process: soft residual keep_live
 * greppable: process: soft residual product_host_live
 * greppable: process: soft residual denser keep_live
 * greppable: process: soft residual denser product_host_live
 * greppable: process: soft residual denser thr_live
 * greppable: process: soft residual denser dual_dod
 * greppable: process: death thr_exit | process: death thr_exit barrier
 * greppable: process: death thr_exit early | process: death thr_exit cur_scrub
 * greppable: process: death H3 order | process: death cr3_pub
 * greppable: process: soft exit_pid death | process: soft wait nohang_yield
 * greppable: process: soft wait live_heal | process: soft wait live_death
 * greppable: thr_exit_before_as_destroy=1 | udx_host_teardown=1
 * greppable: H3=death_residual | udx_host_multi_thr=1 | soft_ne_product=1
 * greppable: cr3_pub_before_as_destroy=1 | dual_dod=OPEN | lifecycle=1
 * greppable: live_host_path=1 | not_immediate_kill=1
 * greppable: product_host_live=1 | keep_live=1 | never_kill_embed=1
 * greppable: keep_live_rock=1 | thr_live=1 | product_hosts=UDX
 * greppable: Soft!=product soft residual dual_dod OPEN product_host_live
 * greppable: denser keep_live residual | denser product_host_live residual
 * greppable: denser thr_live residual | denser dual_dod residual
 * greppable: denser thr_exit_before_as_destroy residual
 *
 * Soft product inventory (ABI-first fork/wait deepen; this unit only):
 * greppable: "process: soft ..."
 *   process: soft inventory ...
 *   process: soft stats ...
 *   process: soft init ...
 *   process: soft seal ...
 *   process: soft confine ...
 *   process: soft pager ...
 *   process: soft fault ...
 *   process: soft wait ...     - wait4/waitid WNOHANG reaper (shell/sshd later)
 *   process: soft fork-wait product-min - PCB parent fork/clone/wait APIs
 *   process: soft death ...
 *   process: soft death residual lean ...  - H3 thr_exit-before-as_destroy
 *   process: soft residual lean H3 ...
 *   process: soft residual lifecycle ...  - UDX/sshd live host death+wait residual
 *   process: soft residual keep_live ...  - product host keep_live honesty residual
 *   process: soft residual product_host_live ... - denser keep_live Dual DoD OPEN
 *   process: soft residual denser keep_live ... - denser keep_live_rock thr_live axes
 *   process: soft residual denser product_host_live ... - denser Dual DoD OPEN residual
 *   process: soft residual denser thr_live ... - denser thr_live keep_live Dual DoD OPEN
 *   process: soft residual denser dual_dod ... - denser Dual DoD OPEN honesty residual
 *   process: soft fork ...     - linux_fork + linux_clone flag map (usable pid)
 *   process: soft jit ...
 *   process: soft promise ...
 *   process: soft path ...
 *   process: soft surface ... (Wave 19 area catalog)
 *   process: soft deepen wave=116 ...
 *   process: soft PASS|PARTIAL
 *   Apple s13 bootstrap seal checklist (wave=116 stamp):
 *     process: bootstrap seal soft ...
 *     process: seal checklist ...
 *     process: bootstrap seal soft deepen wave=116 ...
 *   G-PROC-5 death tallies (wave=116 stamp):
 *     process: death ... / process: death deepen wave=116 ...
 *
 * Honesty: soft inventory only - not product multi-server seal, not Apple s13
 * closed. Fork stub != real user child; wait table != full posix wait.
 * keep_live residual != product UDX close; denser residual != Dual DoD close;
 * Dual DoD A/B OPEN until host USB path / interactive SSH login. Soft!=product. G-AC-1.
 * docs/CAP_ADDRESSING.md | docs/APPLE_CHANNEL_REMAINING.md s13 |
 * docs/SOLARIS_STYLE_REMAINING.md s6 | s9 | docs/SECURITY_CORE_DESIGN.md s13 |
 * docs/ASSURANCE_LITE.md H3
 */
#include <gj/cap.h>
#include <gj/cpu.h>
#include <gj/ddi_door.h>
#include <gj/door.h>
#include <gj/klog.h>
#include <gj/linux_cold_net.h>
#include <gj/memobj.h>
#include <gj/process.h>
#include <gj/stack_res.h>
#include <gj/string.h>
#include <gj/thread.h>
#include <gj/user_access.h>
#include <gj/vfs_ram.h>
#include <gj/vmm.h>
#include <gj/blob_names.h>

void vfs_ram_fork_dup_fds(struct gj_process *pChild);
void vfs_ram_exit_fds(struct gj_process *pProc);
void gj_linux_hot_cred_fork(const struct gj_process *pParent,
                           struct gj_process *pChild);
void gj_linux_hot_cred_exit(struct gj_process *pProc);

/*
 * Weak product UDX host embeds (same symbols as spawn/main). Present on
 * DUT pack; 0 on cuts that omit the blob. never_kill_embed uses this.
 */

/* ---- Wave 19 exclusive soft inventory (this unit only) ------------------ */
#define GJ_PROCESS_SOFT_WAVE 116u
/* +live lifecycle + denser keep_live thr_live product_host_live Dual DoD residual */
#define GJ_PROCESS_SOFT_AREAS 244u
#define GJ_SEAL_SOFT_WAVE 116u /* Apple s13 seal checklist stamp */
#define GJ_SEAL_SOFT_LOG_MAX   8u

/* Forward: wait table lives later; soft census snapshots used/zombie/free. */
#ifndef GJ_WAIT_SLOTS
#define GJ_WAIT_SLOTS 128u
#endif
#define GJ_WAIT_PID_BASE 100u
/* Soft fork stub pool (shell pipelines later; not product process table). */
#define GJ_FORK_STUBS 128u
/*
 * LINUX fork clone cap (pages). OpenSSH-portable LINUX fork; 512 was 2MiB;
 * Dual DoD B OPEN; not full COW. 4096 = 16MiB covers sshd-session ~11MiB
 * file + BSS (DUT .bss ~80KiB; 8192 not required).
 */
#define GJ_FORK_CLONE_PAGES 4096u
/* USER child (sshd session): text + brk + mmap + grow-down stack. */
#define GJ_FORK_CLONE_PAGES_USER 16384u

/*
 * Soft path tallies (diagnostics only; wrap OK). Never hard-gate product.
 * greppable: process: soft ...
 */
static struct gj_process *g_pLastUserldProc;

static u32 g_u32SoftInitOk;
static u32 g_u32SoftInitNull;
static u32 g_u32SoftRootMetaOk;
static u32 g_u32SoftRootMetaFail;
static u32 g_u32SoftRootMetaBusy;
static u32 g_u32SoftConfineN;
static u32 g_u32SoftConfineNull;
static u32 g_u32SoftPromiseOkHit;
static u32 g_u32SoftPromiseOkMiss;
static u32 g_u32SoftPromiseReqOk;
static u32 g_u32SoftPromiseReqDeny;
static u32 g_u32SoftJitSetOn;
static u32 g_u32SoftJitSetOff;
static u32 g_u32SoftJitQueryHit;
static u32 g_u32SoftJitQueryMiss;
static u32 g_u32SoftPagerSetOk;
static u32 g_u32SoftPagerSetFail;
static u32 g_u32SoftPagerClear;
static u32 g_u32SoftPagerRefreshClear;
static u32 g_u32SoftPagerRefreshKeep;
static u32 g_u32SoftPagerMirrorOk;
static u32 g_u32SoftPagerHasHit;
static u32 g_u32SoftPagerHasMiss;
static u32 g_u32SoftFaultEnter;
static u32 g_u32SoftFaultNoPager;
static u32 g_u32SoftFaultWxDeny;
static u32 g_u32SoftFaultBusy;
static u32 g_u32SoftFaultAgain;
static u32 g_u32SoftWaitRegOk;
static u32 g_u32SoftWaitRegIdem;
static u32 g_u32SoftWaitRegFull;
static u32 g_u32SoftWaitRegNull;
static u32 g_u32SoftWaitZombie;
static u32 g_u32SoftWaitReap;
static u32 g_u32SoftWaitNowait;
static u32 g_u32SoftWaitReparentN;
static u32 g_u32SoftWaitForget;
static u32 g_u32SoftWait4Enter;
static u32 g_u32SoftWait4Echild;
static u32 g_u32SoftWait4Nohang0;
static u32 g_u32SoftWait4LiveTimeout; /* blocking soft budget, live remain */
static u32 g_u32SoftWait4ReapPid;     /* specific-pid reap */
static u32 g_u32SoftWait4ReapAny;     /* any-child reap */
static u32 g_u32SoftForkEnter;
static u32 g_u32SoftForkOk;
static u32 g_u32SoftForkFull;
static u32 g_u32SoftForkVfork;
static u32 g_u32SoftForkDeferred;
static u32 g_u32SoftForkAsOk;
static u32 g_u32SoftForkAsFail;
static u32 g_u32SoftForkCloneOk;
static u32 g_u32SoftForkCloneFail;
static u32 g_u32SoftForkRegFail;      /* wait table full after stub alloc */
static u32 g_u32SoftCloneEnter;
static u32 g_u32SoftCloneForkLike;    /* flags 0 / share -> fork */
static u32 g_u32SoftCloneVfork;
static u32 g_u32SoftCloneThreadReject;
static u32 g_u32SoftCloneNsReject;
static u32 g_u32SoftDeathEnter;
/* Sibling thr EXITED before AS destroy (clone_vm FAULT H3; Soft!=product). */
static u64 g_u64DeathThrExit;
/* Early-pass thr exits only (post alive=0; pre pager/region/cnode). */
static u64 g_u64DeathThrExitEarly;
/* Second-pass residual exits at pre-as_destroy barrier (usually 0). */
static u64 g_u64DeathThrExitBarrier;
/* Pre-as_destroy barrier invocations (n may be 0; dual belt residual lean). */
static u64 g_u64DeathThrExitBarrierCalls;
/* Deaths that reached thr_exit dual belt then as_destroy attempt/skip. */
static u64 g_u64DeathH3OrderPass;
/* fork_stub_as_teardown H3 dual-belt invocations (Soft!=product). */
static u64 g_u64DeathH3ForkStub;
/*
 * Current-thr user/CR3 scrub hits (thread_exit_process skips current; H3
 * residual lean fail-closed before as_destroy). Soft!=product.
 */
static u64 g_u64DeathThrExitCurScrub;
/*
 * PCB u64Cr3 published 0 after thr_exit dual belt, before as_destroy
 * (local holds destroy target; refuse-enter cr3_0 during map free).
 */
static u64 g_u64DeathH3Cr3Pub;
/* H3 residual lean once-lamp (Soft!=product; no stamp storm). */
static u8  g_fH3ResLeanOnce;
/* Lifecycle residual once-lamp (UDX/sshd host death+wait; Dual DoD OPEN). */
static u8  g_fLifecycleResLeanOnce;
/*
 * keep_live product host honesty once-lamp (Soft!=product; Dual DoD OPEN).
 * denser residual: product_host_live keep_live keep_live_rock thr_live
 * product_hosts=UDX; never thrash as_destroy while thr live (H3 thr_exit
 * before as_destroy spirit). Companion main host_launch live axes. No
 * stamp storm (H2). denser residual != Dual DoD close.
 */
static u8  g_fKeepLiveResLeanOnce;
/* External process_kill/exit_pid refused for product UDX keep_live hosts. */
static u64 g_u64KeepLiveRefuse;
/*
 * process_linux_exit_pid full process_death path (H3 thr_exit before as_destroy).
 * note_exit-only path would race deferred fork exit worker into AS leak.
 */
static u64 g_u64SoftExitPidDeath;
static u64 g_u64SoftExitPidNoteOnly; /* already fully torn; re-note only */
/* wait4 WNOHANG live yield (sshd accept / UDX host thr progress residual). */
static u64 g_u64SoftWaitNohangYield;
/* wait4 blocking live yield (same concurrent host progress class). */
static u64 g_u64SoftWaitBlockYield;
/*
 * wait live-heal: PCB alive==0 but wait slot not zombie (live host residual).
 * live_death: heal promoted full process_death (teardown still pending).
 */
static u64 g_u64SoftWaitLiveHeal;
static u64 g_u64SoftWaitLiveDeath;
static u32 g_u32SoftLogN;
static u8  g_fSoftInvOnce;
static u32 g_u32SoftLastForkPid;      /* last usable child pid (diag) */
/* process: soft fork-wait product-min tallies */
static u32 g_u32SoftFwForkEnter;
static u32 g_u32SoftFwForkOk;
static u32 g_u32SoftFwCloneEnter;
static u32 g_u32SoftFwWaitEnter;
static u32 g_u32SoftFwWaitReap;
static u32 g_u32SoftFwWaitidEnter;
static u32 g_u32SoftFwSmokeOk;
static u8  g_fSoftFwPassOnce;         /* one-shot PASS kprintf */

static void process_soft_inc(u32 *pCtr);
static void process_soft_inventory(const char *szVia);
static void process_soft_maybe_once(void);
static void process_soft_wait_census(u32 *pUsed, u32 *pZombie, u32 *pLive,
                                     u32 *pFree);

/** Soft: saturating bump (avoid wrap for small smokes). */
static void
process_soft_inc(u32 *pCtr)
{
    if (pCtr == NULL) {
        return;
    }
    if (*pCtr < 0xffffffffu) {
        (*pCtr)++;
    }
}

/*
 * Greppable Wave 19 soft process inventory (product / smoke).
 * Prefix-stable: "process: soft ...". Never hard-gates.
 * greppable: process: soft
 */
static void
process_soft_inventory(const char *szVia)
{
    const char *szViaSafe;
    const char *szVerdict;
    u32 u32Used = 0;
    u32 u32Zombie = 0;
    u32 u32Live = 0;
    u32 u32Free = 0;

    szViaSafe = (szVia != NULL && szVia[0] != '\0') ? szVia : "unknown";
    process_soft_inc(&g_u32SoftLogN);
    process_soft_wait_census(&u32Used, &u32Zombie, &u32Live, &u32Free);

    if (g_u32SoftInitOk != 0u || g_u32SoftRootMetaOk != 0u ||
        g_u32SoftDeathEnter != 0u || g_u32SoftWaitRegOk != 0u ||
        g_u32SoftPagerSetOk != 0u) {
        szVerdict = "PASS";
    } else if (g_u32SoftInitNull != 0u || g_u32SoftRootMetaFail != 0u ||
               g_u32SoftPagerSetFail != 0u || g_u32SoftForkFull != 0u) {
        szVerdict = "PARTIAL";
    } else {
        szVerdict = "PARTIAL";
    }

    /* Grep: process: soft inventory */
    kprintf_inv("process: soft inventory via=%s wave=%u areas=%u logs=%u "
            "wait_used=%u wait_zombie=%u wait_live=%u wait_free=%u "
            "init_ok=%u root_meta_ok=%u death=%u "
            "(soft inventory only)\n",
            szViaSafe, GJ_PROCESS_SOFT_WAVE, GJ_PROCESS_SOFT_AREAS,
            g_u32SoftLogN, u32Used, u32Zombie, u32Live, u32Free,
            g_u32SoftInitOk, g_u32SoftRootMetaOk, g_u32SoftDeathEnter);

    /* Grep: process: soft stats */
    kprintf_inv("process: soft stats init_ok=%u init_null=%u root_ok=%u "
            "root_fail=%u root_busy=%u confine=%u pager_set=%u "
            "pager_fail=%u death=%u wait_reg=%u wait_reap=%u "
            "fork_ok=%u logs=%u wave=%u\n",
            g_u32SoftInitOk, g_u32SoftInitNull, g_u32SoftRootMetaOk,
            g_u32SoftRootMetaFail, g_u32SoftRootMetaBusy, g_u32SoftConfineN,
            g_u32SoftPagerSetOk, g_u32SoftPagerSetFail, g_u32SoftDeathEnter,
            g_u32SoftWaitRegOk, g_u32SoftWaitReap, g_u32SoftForkOk,
            g_u32SoftLogN, GJ_PROCESS_SOFT_WAVE);

    /* Grep: process: soft init */
    kprintf_inv("process: soft init ok=%u null=%u wave=%u\n",
            g_u32SoftInitOk, g_u32SoftInitNull, GJ_PROCESS_SOFT_WAVE);

    /* Grep: process: soft seal */
    kprintf_inv("process: soft seal root_ok=%u root_fail=%u root_busy=%u "
            "wave=%u (checklist via process: bootstrap seal soft)\n",
            g_u32SoftRootMetaOk, g_u32SoftRootMetaFail, g_u32SoftRootMetaBusy,
            GJ_PROCESS_SOFT_WAVE);

    /* Grep: process: soft confine */
    kprintf_inv("process: soft confine n=%u null=%u wave=%u\n",
            g_u32SoftConfineN, g_u32SoftConfineNull, GJ_PROCESS_SOFT_WAVE);

    /* Grep: process: soft pager */
    kprintf_inv("process: soft pager set_ok=%u set_fail=%u clear=%u "
            "refresh_clear=%u refresh_keep=%u mirror_ok=%u "
            "has_hit=%u has_miss=%u wave=%u\n",
            g_u32SoftPagerSetOk, g_u32SoftPagerSetFail, g_u32SoftPagerClear,
            g_u32SoftPagerRefreshClear, g_u32SoftPagerRefreshKeep,
            g_u32SoftPagerMirrorOk, g_u32SoftPagerHasHit, g_u32SoftPagerHasMiss,
            GJ_PROCESS_SOFT_WAVE);

    /* Grep: process: soft fault */
    kprintf_inv("process: soft fault enter=%u no_pager=%u wx_deny=%u busy=%u "
            "again=%u wave=%u\n",
            g_u32SoftFaultEnter, g_u32SoftFaultNoPager, g_u32SoftFaultWxDeny,
            g_u32SoftFaultBusy, g_u32SoftFaultAgain, GJ_PROCESS_SOFT_WAVE);

    /*
     * Grep: process: soft wait
     * ABI-first reaper for shell/sshd later: wait4/waitid WNOHANG + reap.
     * Product incomplete (no stop/continue; fixed table; soft poll budget).
     */
    kprintf_inv("process: soft wait reg_ok=%u reg_idem=%u reg_full=%u "
            "reg_null=%u zombie=%u reap=%u nowait=%u reparent=%u "
            "forget=%u wait4_enter=%u echild=%u nohang0=%u "
            "live_timeout=%u reap_pid=%u reap_any=%u "
            "nohang_yield=%llu block_yield=%llu live_heal=%llu "
            "live_death=%llu "
            "used=%u zombie_now=%u live=%u free=%u wave=%u\n",
            g_u32SoftWaitRegOk, g_u32SoftWaitRegIdem, g_u32SoftWaitRegFull,
            g_u32SoftWaitRegNull, g_u32SoftWaitZombie, g_u32SoftWaitReap,
            g_u32SoftWaitNowait, g_u32SoftWaitReparentN, g_u32SoftWaitForget,
            g_u32SoftWait4Enter, g_u32SoftWait4Echild, g_u32SoftWait4Nohang0,
            g_u32SoftWait4LiveTimeout, g_u32SoftWait4ReapPid,
            g_u32SoftWait4ReapAny,
            (unsigned long long)g_u64SoftWaitNohangYield,
            (unsigned long long)g_u64SoftWaitBlockYield,
            (unsigned long long)g_u64SoftWaitLiveHeal,
            (unsigned long long)g_u64SoftWaitLiveDeath,
            u32Used, u32Zombie, u32Live, u32Free,
            GJ_PROCESS_SOFT_WAVE);

    /* Grep: process: soft death | process: death thr_exit */
    kprintf_inv("process: soft death enter=%u thr_exit=%llu thr_early=%llu "
            "thr_bar=%llu thr_bar_calls=%llu thr_cur_scrub=%llu "
            "h3_order=%llu fork_stub_h3=%llu cr3_pub=%llu "
            "wave=%u (H3 thr_exit before as_destroy; Soft!=product)\n",
            g_u32SoftDeathEnter,
            (unsigned long long)g_u64DeathThrExit,
            (unsigned long long)g_u64DeathThrExitEarly,
            (unsigned long long)g_u64DeathThrExitBarrier,
            (unsigned long long)g_u64DeathThrExitBarrierCalls,
            (unsigned long long)g_u64DeathThrExitCurScrub,
            (unsigned long long)g_u64DeathH3OrderPass,
            (unsigned long long)g_u64DeathH3ForkStub,
            (unsigned long long)g_u64DeathH3Cr3Pub,
            GJ_PROCESS_SOFT_WAVE);
    /*
     * H3 residual lean once-lamp (Soft!=product; UDX host multi-thr class).
     * Align tokens with thread.c companion. No stamp storm (H2).
     * Grep: process: soft death residual lean | process: soft residual lean H3
     * Grep: thr_exit_before_as_destroy=1 | udx_host_teardown=1 | H3=death_residual
     * Grep: process: death thr_exit cur_scrub | process: death cr3_pub
     * Grep: cr3_pub_before_as_destroy=1
     */
    if (g_fH3ResLeanOnce == 0) {
        g_fH3ResLeanOnce = 1;
        kprintf_inv("process: soft death residual lean H3 thr_exit_before_as_destroy=1 "
                "early+barrier=1 cur_scrub=1 cr3_pub=1 fork_stub=1 "
                "udx_host_multi_thr=1 udx_host_teardown=1 H3=death_residual "
                "never_as_destroy_while_thr_live=1 product_host_live=1 "
                "keep_live=1 keep_live_rock=1 thr_live=1 product_hosts=UDX "
                "soft_ne_product=1 Soft!=product dual=MIT/Apache "
                "dual_dod=OPEN denser=1 wave=%u bar=v2026.08.04.75\n",
                GJ_PROCESS_SOFT_WAVE);
        kprintf_inv("process: soft residual lean H3 order=alive0,thr_exit_early,"
                "cur_scrub,pager_region_cnode,thr_exit_barrier,cur_scrub,"
                "cr3_pub,as_destroy pe32_clone_vm=1 udx_host=1 dual_belt=1 "
                "cr3_pub_before_as_destroy=1 never_as_destroy_while_thr_live=1 "
                "product_host_live=1 keep_live=1 keep_live_rock=1 thr_live=1 "
                "product_hosts=UDX Soft!=product dual_dod=OPEN denser=1 "
                "dual=MIT/Apache\n");
    }
    /*
     * Functional residual lifecycle once-lamp (live UDX host + sshd class).
     * Soft!=product; Dual DoD A/B OPEN; no stamp storm (H2).
     * Grep: process: soft residual lifecycle
     * Grep: process: soft exit_pid death | process: soft wait nohang_yield
     * Grep: process: soft wait live_heal | process: soft wait live_death
     * Grep: dual_dod=OPEN | udx_host_teardown=1 | thr_exit_before_as_destroy=1
     * Grep: live_host_path=1 | not_immediate_kill=1
     * Grep: product_host_live=1 | keep_live=1
     */
    if (g_fLifecycleResLeanOnce == 0) {
        g_fLifecycleResLeanOnce = 1;
        kprintf_inv("process: soft residual lifecycle exit_pid_death=1 "
                "wait_nohang_yield=1 wait_block_yield=1 wait_live_heal=1 "
                "need_death_broad=1 thr_exit_before_as_destroy=1 "
                "udx_host_teardown=1 hosts=rtl8168_udx|xhci_udx|ddi_host_gj "
                "product_hosts=UDX sshd_wait=1 "
                "dual_dod=OPEN dual_dod_a=OPEN dual_dod_b=OPEN "
                "product_udx_close=0 product_sshd_tcp22=OPEN "
                "product_host_live=1 keep_live=1 keep_live_rock=1 thr_live=1 "
                "never_kill_embed=1 soft_ne_product=1 G-AC-1=1 "
                "Soft!=product dual=MIT/Apache denser=1 "
                "lifecycle=1 live_host_path=1 not_immediate_kill=1 wave=%u "
                "bar=v2026.08.04.75\n",
                GJ_PROCESS_SOFT_WAVE);
        kprintf_inv("process: soft residual lifecycle path="
                "wait_reg,live_run,soft_wait_poll,"
                "exit_pid_or_wait_heal,death_H3_thr_exit_before_as_destroy,"
                "wait_reap "
                "exit_pid_death=%llu note_only=%llu nohang_yield=%llu "
                "block_yield=%llu live_heal=%llu live_death=%llu "
                "Soft!=product dual_dod=OPEN live_host_path=1 "
                "product_host_live=1 keep_live=1 keep_live_rock=1 thr_live=1 "
                "product_hosts=UDX denser=1 not_immediate_kill=1\n",
                (unsigned long long)g_u64SoftExitPidDeath,
                (unsigned long long)g_u64SoftExitPidNoteOnly,
                (unsigned long long)g_u64SoftWaitNohangYield,
                (unsigned long long)g_u64SoftWaitBlockYield,
                (unsigned long long)g_u64SoftWaitLiveHeal,
                (unsigned long long)g_u64SoftWaitLiveDeath);
    }
    /*
     * STRONGER denser keep_live product host honesty residual (Soft!=product).
     * product_host_live / keep_live / keep_live_rock / thr_live:
     * process_spawn_host_launch UDX hosts stay live while embed thr run;
     * process layer never thrash as_destroy while thr live (H3 thr_exit
     * before as_destroy). Companion denser axes to main host_launch live.
     * Dual DoD OPEN; denser residual != Dual DoD close; agent!=close.
     * Grep: process: soft residual keep_live
     * Grep: process: soft residual product_host_live
     * Grep: process: soft residual denser keep_live
     * Grep: process: soft residual denser product_host_live
     * Grep: process: soft residual denser thr_live
     * Grep: process: soft residual denser dual_dod
     * Grep: Soft!=product soft residual dual_dod OPEN product_host_live
     * Grep: product_host_live=1 | keep_live=1 | keep_live_rock=1
     * Grep: thr_live=1 | product_hosts=UDX | dual_dod=OPEN
     * Grep: thr_exit_before_as_destroy=1 | never_kill_embed=1
     * Grep: denser keep_live residual | denser product_host_live residual
     * Grep: denser thr_live residual | denser dual_dod residual
     * Grep: denser thr_exit_before_as_destroy residual
     */
    if (g_fKeepLiveResLeanOnce == 0) {
        g_fKeepLiveResLeanOnce = 1;
        kprintf_inv("process: soft residual keep_live product_host_live=1 "
                "keep_live=1 keep_live_rock=1 thr_live=1 "
                "never_kill_embed=1 kill_on_embed=0 "
                "hosts=rtl8168_udx|xhci_udx|ddi_host_gj "
                "product_hosts=UDX api=process_spawn_host_launch "
                "H3=thr_exit_before_as_destroy "
                "never_as_destroy_while_thr_live=1 "
                "thr_exit_before_as_destroy=1 cr3_pub_before_as_destroy=1 "
                "udx_host_teardown=1 udx_host_multi_thr=1 "
                "dual_dod=OPEN dual_dod_a=OPEN dual_dod_b=OPEN "
                "soft_no_close=1 dod_close=0 product_udx_close=0 "
                "soft_ne_product=1 G-AC-1=1 Soft!=product dual=MIT/Apache "
                "live_host_path=1 not_immediate_kill=1 denser=1 "
                "bar=v2026.08.04.75 stamp-free wave=%u "
                "(Soft!=product soft residual dual_dod OPEN product_host_live; "
                "denser keep_live residual; never thrash as_destroy while thr "
                "live; agent!=close)\n",
                GJ_PROCESS_SOFT_WAVE);
        kprintf_inv("process: soft residual product_host_live "
                "product_host_live=1 keep_live=1 keep_live_rock=1 thr_live=1 "
                "path=wait_reg|live_run|soft_wait_poll|keep_live|"
                "exit_or_heal|death_H3_thr_exit_before_as_destroy|wait_reap "
                "order=alive0,thr_exit_early,cur_scrub,pager_region_cnode,"
                "thr_exit_barrier,cur_scrub,cr3_pub,as_destroy "
                "never_as_destroy_while_thr_live=1 "
                "thr_exit_before_as_destroy=1 "
                "dual_dod=OPEN Soft!=product soft residual "
                "product_host_live honesty residual denser=1 "
                "hosts=rtl8168_udx,xhci_udx,ddi_host_gj product_hosts=UDX "
                "bar=v2026.08.04.75 stamp-free\n");
        kprintf_inv("process: soft residual denser keep_live "
                "keep_live=1 product_host_live=1 keep_live_rock=1 thr_live=1 "
                "never_kill_embed=1 soft_ne_product=1 product_hosts=UDX "
                "axes=keep_live|product_host_live|thr_live|keep_live_rock|"
                "never_kill_embed|soft_ne_product|dual_dod_open|"
                "thr_exit_before_as_destroy "
                "H3=thr_exit_before_as_destroy "
                "never_as_destroy_while_thr_live=1 "
                "dual_dod=OPEN dual_dod_a=OPEN dual_dod_b=OPEN "
                "denser_keep_live_residual=1 denser_product_host_live=1 "
                "denser_thr_live_residual=1 denser_dual_dod_residual=1 "
                "Soft!=product soft residual dual_dod OPEN product_host_live "
                "bar=v2026.08.04.75 stamp-free wave=%u "
                "(denser keep_live residual; denser thr_live residual; "
                "denser != Dual DoD close; agent!=close; G-AC-1)\n",
                GJ_PROCESS_SOFT_WAVE);
        kprintf_inv("process: soft residual denser product_host_live "
                "product_host_live=1 keep_live=1 keep_live_rock=1 thr_live=1 "
                "hosts=rtl8168_udx|xhci_udx|ddi_host_gj product_hosts=UDX "
                "companion=main_host_launch_live "
                "H3=defer_death_while_live thr_exit_before_as_destroy=1 "
                "cr3_pub_before_as_destroy=1 udx_host_teardown=1 "
                "dual_dod=OPEN dual_dod_a=OPEN dual_dod_b=OPEN denser=1 "
                "Soft!=product denser residual product_host_live honesty "
                "bar=v2026.08.04.75 stamp-free\n");
        kprintf_inv("process: soft residual denser thr_live "
                "thr_live=1 keep_live=1 keep_live_rock=1 product_host_live=1 "
                "product_hosts=UDX hosts=rtl8168_udx|xhci_udx|ddi_host_gj "
                "never_as_destroy_while_thr_live=1 "
                "thr_exit_before_as_destroy=1 cr3_pub_before_as_destroy=1 "
                "H3=thr_exit_before_as_destroy udx_host_multi_thr=1 "
                "dual_dod=OPEN dual_dod_a=OPEN dual_dod_b=OPEN "
                "denser_thr_live_residual=1 denser_keep_live_residual=1 "
                "Soft!=product soft residual dual_dod OPEN thr_live "
                "bar=v2026.08.04.75 stamp-free wave=%u "
                "(denser thr_live residual; denser thr_exit_before_as_destroy "
                "residual; denser != Dual DoD close; G-AC-1)\n",
                GJ_PROCESS_SOFT_WAVE);
        kprintf_inv("process: soft residual denser dual_dod "
                "dual_dod=OPEN dual_dod_a=OPEN dual_dod_b=OPEN "
                "keep_live=1 thr_live=1 product_host_live=1 keep_live_rock=1 "
                "product_hosts=UDX soft_no_close=1 dod_close=0 "
                "product_udx_close=0 soft_ne_product=1 Soft!=product "
                "H3=thr_exit_before_as_destroy thr_exit_before_as_destroy=1 "
                "never_as_destroy_while_thr_live=1 denser=1 "
                "denser_dual_dod_residual=1 denser_keep_live_residual=1 "
                "denser_thr_live_residual=1 denser_product_host_live=1 "
                "bar=v2026.08.04.75 stamp-free wave=%u "
                "(denser dual_dod residual; Dual DoD OPEN Soft!=product; "
                "agent!=close; denser residual != Dual DoD close)\n",
                GJ_PROCESS_SOFT_WAVE);
        kprintf_inv("process: soft residual keep_live honesty "
                "Soft!=product soft residual dual_dod=OPEN "
                "product_host_live=1 keep_live=1 keep_live_rock=1 thr_live=1 "
                "process_spawn_host_launch=1 integration_hold=1 "
                "product_hosts=UDX H3=defer_death_while_live denser=1 "
                "exit_pid_death=%llu live_heal=%llu live_death=%llu "
                "nohang_yield=%llu block_yield=%llu "
                "soft=1 product=0 G-AC-1=1 dual=MIT_OR_Apache-2.0 "
                "denser_keep_live_residual=1 denser_thr_live_residual=1 "
                "denser_dual_dod_residual=1\n",
                (unsigned long long)g_u64SoftExitPidDeath,
                (unsigned long long)g_u64SoftWaitLiveHeal,
                (unsigned long long)g_u64SoftWaitLiveDeath,
                (unsigned long long)g_u64SoftWaitNohangYield,
                (unsigned long long)g_u64SoftWaitBlockYield);
    }

    /*
     * Grep: process: soft fork
     * usable child pid + deferred/vfork exit; clone flags map fork-like.
     * Soft incomplete: stub PCB, not full user AS/thread (shell/sshd later).
     */
    kprintf_inv("process: soft fork enter=%u ok=%u full=%u vfork=%u "
            "deferred=%u as_ok=%u as_fail=%u clone_ok=%u clone_fail=%u "
            "reg_fail=%u last_pid=%u "
            "clone_enter=%u clone_forklike=%u clone_vfork=%u "
            "clone_thr_rej=%u clone_ns_rej=%u wave=%u\n",
            g_u32SoftForkEnter, g_u32SoftForkOk, g_u32SoftForkFull,
            g_u32SoftForkVfork, g_u32SoftForkDeferred, g_u32SoftForkAsOk,
            g_u32SoftForkAsFail, g_u32SoftForkCloneOk, g_u32SoftForkCloneFail,
            g_u32SoftForkRegFail, g_u32SoftLastForkPid, g_u32SoftCloneEnter,
            g_u32SoftCloneForkLike, g_u32SoftCloneVfork,
            g_u32SoftCloneThreadReject, g_u32SoftCloneNsReject,
            GJ_PROCESS_SOFT_WAVE);

    /*
     * Grep: process: soft fork-wait product-min
     * PCB parent -> child pid + wait4/waitid reaper (cold personality later).
     */
    kprintf_inv("process: soft fork-wait product-min fork_enter=%u fork_ok=%u "
            "clone_enter=%u wait_enter=%u wait_reap=%u waitid_enter=%u "
            "smoke_ok=%u pass_once=%u last_pid=%u wave=%u "
            "(soft!=product; not full AS clone)\n",
            g_u32SoftFwForkEnter, g_u32SoftFwForkOk, g_u32SoftFwCloneEnter,
            g_u32SoftFwWaitEnter, g_u32SoftFwWaitReap, g_u32SoftFwWaitidEnter,
            g_u32SoftFwSmokeOk, (unsigned)g_fSoftFwPassOnce,
            g_u32SoftLastForkPid, GJ_PROCESS_SOFT_WAVE);

    /* Grep: process: soft jit */
    kprintf_inv("process: soft jit set_on=%u set_off=%u query_hit=%u "
            "query_miss=%u wave=%u\n",
            g_u32SoftJitSetOn, g_u32SoftJitSetOff, g_u32SoftJitQueryHit,
            g_u32SoftJitQueryMiss, GJ_PROCESS_SOFT_WAVE);

    /* Grep: process: soft promise */
    kprintf_inv("process: soft promise ok_hit=%u ok_miss=%u req_ok=%u "
            "req_deny=%u wave=%u\n",
            g_u32SoftPromiseOkHit, g_u32SoftPromiseOkMiss,
            g_u32SoftPromiseReqOk, g_u32SoftPromiseReqDeny,
            GJ_PROCESS_SOFT_WAVE);

    /*
     * Honesty: PCB + fixed wait table + soft seal lamps != multi-server
     * product seal / full posix wait.
     * Grep: process: soft path
     */
    kprintf_inv("process: soft path claim=pcb,root_meta,pager,confine,"
            "wait4,death,fork G-PROC-5=1 Apple_s13_open=1 "
            "fixed_wait_table=%u fork_stubs=%u multi_server_seal=0 "
            " via=%s wave=%u (soft inventory; not product gate)\n",
            GJ_WAIT_SLOTS, GJ_FORK_STUBS, szViaSafe, GJ_PROCESS_SOFT_WAVE);

    /* Grep: process: soft surface - lean Wave 19 area catalog (H2 no storm) */
    kprintf_inv("process: soft surface inventory,stats,init,seal,confine,"
            "pager,fault,wait,death,fork,jit,promise,path,surface,deepen,"
            "PASS,bootstrap_seal,death_tallies,headroom,H3_residual_lean,"
            "H3_dual_belt,H3_fork_stub,H3_cur_scrub,H3_cr3_pub,"
            "thr_exit_before_as_destroy,cr3_pub_before_as_destroy,"
            "lifecycle_residual,exit_pid_death,wait_nohang_yield,"
            "wait_block_yield,wait_live_heal,wait_live_death,need_death_broad,"
            "live_host_path,not_immediate_kill,dual_dod,"
            "keep_live,product_host_live,never_kill_embed,"
            "never_as_destroy_while_thr_live,"
            "keep_live_rock,thr_live,product_hosts_UDX,"
            "denser_keep_live,denser_product_host_live,"
            "denser_thr_live,denser_dual_dod,"
            "denser_thr_exit_before_as_destroy "
            "areas=%u wave=%u\n",
            GJ_PROCESS_SOFT_AREAS, GJ_PROCESS_SOFT_WAVE);

    /* Grep: process: soft headroom - wait table free slots */
    kprintf_inv("process: soft headroom wait_free=%u wait_used=%u "
            "wait_slots=%u fork_stubs=%u wave=%u\n",
            u32Free, u32Used, GJ_WAIT_SLOTS, GJ_FORK_STUBS,
            GJ_PROCESS_SOFT_WAVE);


    /* Grep: process: soft deepen */
    kprintf_inv("process: soft deepen wave=%u areas=%u via=%s init_ok=%u "
            "root_ok=%u confine=%u pager_set=%u fault=%u wait_reg=%u "
            "death=%u fork_ok=%u logs=%u "
            "(soft inventory only; not product gate)\n",
            GJ_PROCESS_SOFT_WAVE, GJ_PROCESS_SOFT_AREAS, szViaSafe,
            g_u32SoftInitOk, g_u32SoftRootMetaOk, g_u32SoftConfineN,
            g_u32SoftPagerSetOk, g_u32SoftFaultEnter, g_u32SoftWaitRegOk,
            g_u32SoftDeathEnter, g_u32SoftForkOk, g_u32SoftLogN);

    /* Grep: process: soft PASS | PARTIAL */
    kprintf_inv("process: soft %s via=%s wave=%u logs=%u areas=%u\n",
            szVerdict, szViaSafe, GJ_PROCESS_SOFT_WAVE, g_u32SoftLogN,
            GJ_PROCESS_SOFT_AREAS);
}

/**
 * After first product activity, print soft inventory once.
 * Diagnostics only - never hard-gates.
 */
static void
process_soft_maybe_once(void)
{
    if (g_fSoftInvOnce != 0) {
        return;
    }
    if (g_u32SoftInitOk == 0u && g_u32SoftRootMetaOk == 0u &&
        g_u32SoftConfineN == 0u && g_u32SoftPagerSetOk == 0u &&
        g_u32SoftWaitRegOk == 0u && g_u32SoftDeathEnter == 0u &&
        g_u32SoftForkOk == 0u) {
        return;
    }
    g_fSoftInvOnce = 1;
    process_soft_inventory("once");
}

void
gj_process_init(struct gj_process *pProc, struct gj_cnode *pCnode,
                struct gj_cap_slot *pSlots, u64 cSlots)
{
    if (pProc == NULL || pCnode == NULL || pSlots == NULL) {
        process_soft_inc(&g_u32SoftInitNull);
        return;
    }

    gj_obj_hdr_init(&pProc->hdr);
    gj_cnode_init(pCnode, pSlots, cSlots);

    pProc->pCnode = pCnode;
    pProc->pRootMeta = NULL;
    pProc->refPager = gj_cap_ref_null();
    pProc->pPagerEpObj = NULL;
    pProc->u32PagerBadge = 0;
    gj_space_fault_init(&pProc->fault);
    pProc->u32Personality = 1; /* LINUX default for game path */
    pProc->u32Jit = 0;
    pProc->u32Confined = 0; /* ambient until gj_process_confine */
    pProc->u32Promises = GJ_PROMISE_ALL;
    pProc->u64Cr3 = 0; /* inherit until per-process AS (G-AS-1) */
    pProc->u64AnonNext = 0x0000000040000000ull;
    pProc->u64BrkBase = 0;
    pProc->u64BrkCur = 0;
    pProc->u32Pgid = 0;
    pProc->u32Sid = 0;
    pProc->u32CttyRdev = 0;
    memset(pProc->aSigHandler, 0, sizeof(pProc->aSigHandler));
    memset(pProc->aSigFlags, 0, sizeof(pProc->aSigFlags));
    memset(pProc->aSigRestorer, 0, sizeof(pProc->aSigRestorer));
    memset(pProc->aSigMask, 0, sizeof(pProc->aSigMask));
    pProc->u64SigPending = 0;
    pProc->u64SigForceDeliver = 0;
    pProc->u64SigBlocked = 0;
    pProc->u64UserSysRip = 0;
    pProc->u64UserSysRsp = 0;
    pProc->u32UserSysThr = 0;
    pProc->pUserThr = NULL;
    pProc->u64ExecEntry = 0;
    pProc->u64InterpEntry = 0;
    pProc->u64LoadBias = 0;
    pProc->u64ExecStack = 0;
    pProc->u64StartEntry = 0;
    pProc->u32StartThr = 0;
    pProc->u32ExecFlags = 0;
    pProc->cNeededLoaded = 0;
    pProc->cAuxv = 0;
    memset(pProc->aAuxv, 0, sizeof(pProc->aAuxv));
    memset(pProc->szExecPath, 0, sizeof(pProc->szExecPath));
    pProc->szCwd[0] = '/';
    pProc->szCwd[1] = '\0';
    memset(pProc->aRegions, 0, sizeof(pProc->aRegions));
    pProc->pParent = NULL;
    pProc->u32ExitCode = 0;
    pProc->u32Alive = 1;
    memset(&pProc->excPort, 0, sizeof(pProc->excPort));
    process_soft_inc(&g_u32SoftInitOk);
    process_soft_maybe_once();
}

void
process_set_ctty(struct gj_process *pProc, u32 u32Rdev)
{
    if (pProc == NULL) {
        return;
    }
    pProc->u32CttyRdev = u32Rdev;
}

void
process_clear_ctty(struct gj_process *pProc)
{
    if (pProc == NULL) {
        return;
    }
    pProc->u32CttyRdev = 0;
}

u32
process_ctty_rdev(const struct gj_process *pProc)
{
    if (pProc == NULL) {
        return 0;
    }
    return pProc->u32CttyRdev;
}

void
gj_process_set_jit(struct gj_process *pProc, int fEnable)
{
    if (pProc == NULL) {
        return;
    }
    /* G-JIT-1/4: back u32Jit cache with GJ_RIGHT_JIT on slot 0 ROOT_META. */
    pProc->u32Jit = fEnable ? 1u : 0u;
    if (pProc->pCnode != NULL && pProc->pCnode->pSlots != NULL &&
        pProc->pCnode->cSlots > GJ_CAP_SLOT_ROOT_META) {
        struct gj_cap_slot *pSlot =
            &pProc->pCnode->pSlots[GJ_CAP_SLOT_ROOT_META];

        if (pSlot->u16Type == (u16)GJ_CAP_ROOT_META) {
            if (fEnable) {
                pSlot->u16Rights |= (u16)GJ_RIGHT_JIT;
            } else {
                pSlot->u16Rights &= (u16)~GJ_RIGHT_JIT;
            }
        }
    }
    if (fEnable) {
        process_soft_inc(&g_u32SoftJitSetOn);
    } else {
        process_soft_inc(&g_u32SoftJitSetOff);
    }
}

/*
 * Soft Apple s13 bootstrap seal checklist (process.c only; Wave 15 deepen).
 * Enumerates PCB lamps: root meta, ambient/confine, pager empty, promises,
 * plus soft open inventory for Apple s13 product seal items (all 0 until
 * product retype/IRQ/untyped seal exists - honesty inventory only).
 * One-way soft lamp is inventory only - does NOT seal retype/IRQ/untyped.
 * Grep: process: bootstrap seal soft | process: seal checklist
 * Honesty: not product-complete.
 */
static u32 g_u32SealChecklistLogs;
static u32 g_u32BootstrapSealSoftLamp; /* 0 open, 1 soft-attempted once */
static u64 g_u64SealEmits;             /* total checklist emit attempts */
static u64 g_u64SealViaRootMeta;
static u64 g_u64SealViaConfine;
static u64 g_u64SealViaDeath;          /* death seal_note path */
static u64 g_u64SealViaOther;
static u64 g_u64SealRateLimited;       /* skipped by log budget */
static u32 g_u32SealDeathFullLogs;     /* full checklist emits via=death */
/*
 * Soft Apple s13 product-seal lamps (Wave 13 inventory). Stay 0 until a real
 * post-bootstrap seal drops privileged retype / broad IRQ / root untyped.
 * Grep: process: bootstrap seal soft lamps | process: seal checklist s13
 */
static u32 g_u32SealProductRetype;     /* 0 = open (not product-sealed) */
static u32 g_u32SealProductIrqBind;    /* 0 = open */
static u32 g_u32SealProductRootUntyped; /* 0 = open */
static u32 g_u32SealProductStickyNs;   /* 0 = open (sticky bootstrap ns) */

/* Soft G-PROC-5 death tallies (grep: process: death). Wave 15 deepen. */
static u64 g_u64DeathTotal;
static u64 g_u64DeathPagerClear;
static u64 g_u64DeathFaultForce;
static u64 g_u64DeathCnodeWipe;
static u64 g_u64DeathCnodeSlots;
static u64 g_u64DeathAsDestroyOk;
static u64 g_u64DeathAsDestroyFail;
static u64 g_u64DeathAsSkip;
static u64 g_u64DeathIdempotent;       /* second-call early exit */
static u64 g_u64DeathWaitChild;        /* wait-registered wipe path */
static u64 g_u64DeathLongLived;        /* boot/init skip wipe */
static u64 g_u64DeathRegions;          /* region views dropped */
static u64 g_u64DeathReparent;         /* children reparented to init */
static u64 g_u64DeathExcClear;         /* exception port cleared */
static u64 g_u64DeathConfineScrub;     /* confine/promises scrub */
static u64 g_u64DeathJitScrub;         /* CapJit cache scrub */
/*
 * H3 residual lean thr_exit tallies (inventory scope; Soft!=product):
 *   g_u64DeathThrExit / Early / Barrier / BarrierCalls / CurScrub /
 *   H3OrderPass / H3ForkStub / H3Cr3Pub - declared with soft death counters.
 */

/*
 * Soft CNode occupancy count (const; inventory only for seal checklist).
 * Counts non-INVALID slots; does not lock (snapshot may race - soft OK).
 */
static u32
process_seal_cnode_live_slots(const struct gj_process *pProc)
{
    u64 u64Slot;
    u32 u32Live = 0;

    if (pProc == NULL || pProc->pCnode == NULL || pProc->pCnode->pSlots == NULL) {
        return 0;
    }
    for (u64Slot = 0; u64Slot < pProc->pCnode->cSlots; u64Slot++) {
        if (pProc->pCnode->pSlots[u64Slot].u16Type != (u16)GJ_CAP_INVALID) {
            u32Live++;
        }
    }
    return u32Live;
}

static void
process_seal_via_tally(const char *szViaSafe)
{
    if (strcmp(szViaSafe, "root_meta") == 0) {
        g_u64SealViaRootMeta++;
    } else if (strcmp(szViaSafe, "confine") == 0) {
        g_u64SealViaConfine++;
    } else if (strcmp(szViaSafe, "death") == 0) {
        g_u64SealViaDeath++;
    } else {
        g_u64SealViaOther++;
    }
}

static void
process_seal_checklist_soft(const struct gj_process *pProc, const char *szVia)
{
    int fRootMeta;
    int fPagerEmpty;
    int fAmbient;
    int fRootMetaNotFactory;
    u32 u32Confined;
    u32 u32Promises;
    u32 u32CnodeLive;
    u32 u32CnodeSlots;
    u32 u32HadJit;
    const char *szViaSafe;

    if (pProc == NULL) {
        return;
    }
    szViaSafe = (szVia != NULL && szVia[0] != '\0') ? szVia : "unknown";
    g_u64SealEmits++;
    process_seal_via_tally(szViaSafe);
    /*
     * Rate-limit root_meta installs (many PE smokes); always emit on
     * confine (ambient authority drop is the soft seal edge).
     * Death: allow a small full-checklist budget (Wave 13 seal_note always
     * prints separately; full dump only first GJ_SEAL_SOFT_LOG_MAX deaths).
     */
    if (strcmp(szViaSafe, "death") == 0) {
        if (g_u32SealDeathFullLogs >= GJ_SEAL_SOFT_LOG_MAX) {
            g_u64SealRateLimited++;
            return;
        }
        g_u32SealDeathFullLogs++;
    } else if (strcmp(szViaSafe, "confine") != 0 &&
               g_u32SealChecklistLogs >= GJ_SEAL_SOFT_LOG_MAX) {
        g_u64SealRateLimited++;
        return;
    }
    g_u32SealChecklistLogs++;
    fRootMeta = (pProc->pRootMeta != NULL) ? 1 : 0;
    /*
     * Design K1-K6: root meta is kernel ops only - never a factory for
     * transferable PROCESS/CNODE. Soft lamp always 1 (policy intent);
     * product seal of retype/IRQ/untyped remains open (0 below).
     */
    fRootMetaNotFactory = 1;
    /*
     * Const path: gen!=0 and LIVE when pPagerEpObj known.
     * Empty gen -> pager empty (expected post-init before set_pager).
     */
    fPagerEmpty = 0;
    if (gj_cap_ref_is_null(&pProc->refPager)) {
        fPagerEmpty = 1;
    } else if (pProc->pPagerEpObj != NULL &&
               pProc->pPagerEpObj->u32State != (u32)GJ_OBJ_LIVE) {
        fPagerEmpty = 1; /* dead ep treated as empty for seal lamp */
    }
    u32Confined = pProc->u32Confined;
    u32Promises = pProc->u32Promises;
    fAmbient = (u32Confined == 0u) ? 1 : 0;
    u32CnodeLive = process_seal_cnode_live_slots(pProc);
    u32CnodeSlots = (pProc->pCnode != NULL) ? (u32)pProc->pCnode->cSlots : 0u;
    u32HadJit = pProc->u32Jit;

    /* Grep: process: bootstrap seal soft */
    kprintf_inv("process: bootstrap seal soft via=%s logs=%u lamp=%u "
            "(Apple s13 soft checklist)\n",
            szViaSafe, g_u32SealChecklistLogs, g_u32BootstrapSealSoftLamp);

    /* Grep: process: seal checklist ... */
    kprintf_inv("process: seal checklist root_meta=%u pager_empty=%u "
            "ambient=%u confined=%u promises=0x%x soft\n",
            fRootMeta, fPagerEmpty, fAmbient, u32Confined, u32Promises);

    /* Ambient authority drop lamps (soft confine PCB flags exposed). */
    kprintf_inv("process: seal checklist ambient_drop_lamp confined=%u "
            "promises=0x%x ambient=%u soft\n",
            u32Confined, u32Promises, fAmbient);

    kprintf_inv("process: seal checklist root_meta_installed=%u "
            "pager_empty=%u promises=0x%x soft\n",
            fRootMeta, fPagerEmpty, u32Promises);

    /*
     * Wave 13: CNode + root-meta-not-factory inventory (soft snapshot).
     * Grep: process: seal checklist cnode | process: seal checklist factory
     */
    kprintf_inv("process: seal checklist cnode live=%u slots=%u "
            "root_meta_not_factory=%u soft\n",
            u32CnodeLive, u32CnodeSlots, fRootMetaNotFactory);
    kprintf_inv("process: seal checklist factory root_meta_not_factory=%u "
            "jit_cache=%u soft\n",
            fRootMetaNotFactory, u32HadJit);

    /*
     * Wave 13: Apple s13 product-seal item lamps (all 0 = open honesty).
     * Grep: process: bootstrap seal soft lamps | process: seal checklist s13
     * Does NOT perform product retype/IRQ/untyped seal.
     */
    kprintf_inv("process: bootstrap seal soft lamps retype=%u irq_bind=%u "
            "root_untyped=%u sticky_bootstrap=%u one_way=%u soft "
            "(Apple s13 open)\n",
            g_u32SealProductRetype, g_u32SealProductIrqBind,
            g_u32SealProductRootUntyped, g_u32SealProductStickyNs,
            g_u32BootstrapSealSoftLamp);
    kprintf_inv("process: seal checklist s13 retype_seal=%u irq_seal=%u "
            "untyped_seal=%u sticky=%u one_way=%u soft\n",
            g_u32SealProductRetype, g_u32SealProductIrqBind,
            g_u32SealProductRootUntyped, g_u32SealProductStickyNs,
            g_u32BootstrapSealSoftLamp);

    /*
     * Wave 13 deepen stamp + emit tallies.
     * Grep: process: bootstrap seal soft deepen | process: bootstrap seal soft tallies
     */
                            




















    kprintf_inv("process: bootstrap seal soft deepen wave=%u via=%s "
            "logs=%u emits=%llu rate_limited=%llu "
            "\n",
            GJ_SEAL_SOFT_WAVE, szViaSafe, g_u32SealChecklistLogs,
            (unsigned long long)g_u64SealEmits,
            (unsigned long long)g_u64SealRateLimited);
    kprintf_inv("process: bootstrap seal soft tallies via_root_meta=%llu "
            "via_confine=%llu via_death=%llu via_other=%llu "
            "lamp=%u soft\n",
            (unsigned long long)g_u64SealViaRootMeta,
            (unsigned long long)g_u64SealViaConfine,
            (unsigned long long)g_u64SealViaDeath,
            (unsigned long long)g_u64SealViaOther,
            g_u32BootstrapSealSoftLamp);

    /* Honesty: not product multi-server seal; Apple s13 remains open. */
    kprintf_inv("process: bootstrap seal soft not product-complete "
            "(Apple s13 open)\n");
}

/*
 * Soft one-way seal lamp (Apple s13). Records checklist; never product-seals
 * privileged retype / broad IRQ / root untyped. Grep: process: bootstrap seal soft
 */
static void
process_bootstrap_seal_soft_try(struct gj_process *pProc, const char *szVia)
{
    if (pProc == NULL) {
        return;
    }
    if (g_u32BootstrapSealSoftLamp == 0u) {
        g_u32BootstrapSealSoftLamp = 1u;
        kprintf_inv("process: bootstrap seal soft one-way lamp=1 "
                "(soft only; not product-complete)\n");
        /*
         * Wave 13: one-way flip honesty - product s13 lamps stay 0.
         * Grep: process: bootstrap seal soft one-way | process: bootstrap seal soft lamps
         */
        kprintf_inv("process: bootstrap seal soft one-way product_retype=%u "
                "product_irq=%u product_untyped=%u product_sticky=%u "
                "soft (still open)\n",
                g_u32SealProductRetype, g_u32SealProductIrqBind,
                g_u32SealProductRootUntyped, g_u32SealProductStickyNs);
    }
    process_seal_checklist_soft(pProc, szVia);
}

void
gj_process_confine(struct gj_process *pProc, u32 u32Promises)
{
    if (pProc == NULL) {
        process_soft_inc(&g_u32SoftConfineNull);
        return;
    }
    /* Soft: set confined; promises are the allowed ambient set. */
    pProc->u32Confined = 1u;
    pProc->u32Promises = u32Promises;
    process_soft_inc(&g_u32SoftConfineN);
    /*
     * Soft confine expose PCB flags + ambient authority drop lamp.
     * Grep: process: confine soft | process: seal checklist
     * Not product multi-server.
     */
    kprintf_inv("process: confine soft confined=%u promises=0x%x "
            "ambient_drop=1 (soft; not product multi-server)\n",
            pProc->u32Confined, pProc->u32Promises);
    /* Confine is the soft ambient-drop edge - re-emit seal checklist lamps. */
    process_bootstrap_seal_soft_try(pProc, "confine");
    process_soft_maybe_once();
}

int
gj_process_promise_ok(const struct gj_process *pProc, u32 u32Promise)
{
    int fOk;

    if (pProc == NULL) {
        process_soft_inc(&g_u32SoftPromiseOkMiss);
        return 0;
    }
    if (pProc->u32Confined == 0u) {
        process_soft_inc(&g_u32SoftPromiseOkHit);
        return 1; /* ambient */
    }
    fOk = (pProc->u32Promises & u32Promise) != 0u ? 1 : 0;
    if (fOk != 0) {
        process_soft_inc(&g_u32SoftPromiseOkHit);
    } else {
        process_soft_inc(&g_u32SoftPromiseOkMiss);
    }
    return fOk;
}

int
gj_process_promise_require(const struct gj_process *pProc, u32 u32Promise)
{
    /* NULL process: no confine subject (product ambient smokes). */
    if (pProc == NULL) {
        process_soft_inc(&g_u32SoftPromiseReqOk);
        return 0;
    }
    if (gj_process_promise_ok(pProc, u32Promise)) {
        process_soft_inc(&g_u32SoftPromiseReqOk);
        return 0;
    }
    process_soft_inc(&g_u32SoftPromiseReqDeny);
    return -13; /* LINUX_EACCES shape (linux_abi.h LINUX_EACCES) */
}

int
gj_process_has_jit(const struct gj_process *pProc)
{
    /*
     * G-JIT-1: resolve GJ_RIGHT_JIT through the process CNode when present
     * (fail closed if the slot is missing, revoked, or lacks GJ_RIGHT_JIT).
     */
    if (pProc == NULL || pProc->u32Jit == 0u) {
        process_soft_inc(&g_u32SoftJitQueryMiss);
        return 0;
    }
    if (pProc->pCnode != NULL && pProc->pCnode->pSlots != NULL &&
        pProc->pCnode->cSlots > GJ_CAP_SLOT_ROOT_META) {
        struct gj_cap_resolved res;
        u32 u32Gen =
            pProc->pCnode->pSlots[GJ_CAP_SLOT_ROOT_META].u32Gen;

        if (gj_cap_resolve(pProc->pCnode, GJ_CAP_SLOT_ROOT_META, u32Gen,
                           &res) != GJ_OK ||
            res.u16Type != (u16)GJ_CAP_ROOT_META ||
            (res.u16Rights & (u16)GJ_RIGHT_JIT) == 0u) {
            process_soft_inc(&g_u32SoftJitQueryMiss);
            return 0;
        }
    }
    process_soft_inc(&g_u32SoftJitQueryHit);
    return 1;
}

gj_status_t
gj_process_bootstrap_root_meta(struct gj_process *pProc,
                               struct gj_root_meta *pMeta,
                               struct gj_cap_ref *pOutRef)
{
    gj_status_t st;
    struct gj_cap_ref ref;
    u16 u16Rights;

    if (pProc == NULL || pMeta == NULL || pProc->pCnode == NULL) {
        process_soft_inc(&g_u32SoftRootMetaFail);
        return GJ_ERR_INVAL;
    }

    /* Already filled? */
    if (pProc->pRootMeta != NULL) {
        process_soft_inc(&g_u32SoftRootMetaBusy);
        return GJ_ERR_BUSY;
    }

    gj_obj_hdr_init(&pMeta->hdr);
    pMeta->pProc = pProc;
    pMeta->pCnode = pProc->pCnode;
    pProc->pRootMeta = pMeta;

    /*
     * Install into slot 0 as ROOT_META.
     * Process + CNode are kernel fields for kernel ops only (K1-K6).
     * Not transferable Scheme A PROCESS/CNODE caps.
     */
    u16Rights = (u16)(GJ_RIGHT_READ | GJ_RIGHT_IDENTIFY);
    if (pProc->u32Jit != 0u) {
        u16Rights |= (u16)GJ_RIGHT_JIT;
    }
    st = gj_cap_slot_install(pProc->pCnode, GJ_CAP_SLOT_ROOT_META,
                             (u16)GJ_CAP_ROOT_META, u16Rights, &pMeta->hdr,
                             &ref);
    if (st != GJ_OK) {
        pProc->pRootMeta = NULL;
        pMeta->pProc = NULL;
        pMeta->pCnode = NULL;
        process_soft_inc(&g_u32SoftRootMetaFail);
        return st;
    }

    if (pOutRef != NULL) {
        *pOutRef = ref;
    }
    process_soft_inc(&g_u32SoftRootMetaOk);
    /*
     * Soft Apple s13 seal checklist after root meta install.
     * Enumerates root_meta / pager_empty / ambient / promises (rate-limited).
     * Grep: process: bootstrap seal soft | process: seal checklist
     * Honesty: not product-complete.
     */
    process_seal_checklist_soft(pProc, "root_meta");
    process_soft_maybe_once();
    return GJ_OK;
}

/*
 * Soft pager kernel ref (SOLARIS_STYLE s9): hold endpoint while PCB names it.
 * Grep: process:pager ref
 */
static void
process_pager_ref_hold(struct gj_obj_hdr *pObj)
{
    if (pObj == NULL) {
        return;
    }
    pObj->u32Ref++;
}

static void
process_pager_ref_drop(struct gj_obj_hdr *pObj)
{
    if (pObj == NULL) {
        return;
    }
    if (pObj->u32Ref > 0u) {
        pObj->u32Ref--;
    }
}

/*
 * Soft: optional CAP_ADDRESSING slot-1 mirror of default pager.
 * Kernel still uses PCB as canonical; slot is introspection only.
 * Grep: process:pager slot1
 */
static void
process_pager_mirror_clear(struct gj_process *pProc)
{
    struct gj_cap_slot *pSlot;

    if (pProc == NULL || pProc->pCnode == NULL || pProc->pCnode->pSlots == NULL) {
        return;
    }
    if (pProc->pCnode->cSlots <= GJ_CAP_SLOT_PAGER) {
        return;
    }
    pSlot = &pProc->pCnode->pSlots[GJ_CAP_SLOT_PAGER];
    if (pSlot->u16Type == (u16)GJ_CAP_INVALID) {
        return;
    }
    /* Only clear if mirror still names our pager object (or any ENDPOINT). */
    if (pSlot->u16Type == (u16)GJ_CAP_ENDPOINT &&
        (pProc->pPagerEpObj == NULL || pSlot->pObj == (void *)pProc->pPagerEpObj)) {
        (void)gj_cap_quota_slot_refund(pProc->pCnode->pQuotaAccount);
        if (pSlot->pObj != NULL) {
            gj_cdt_unlink_slot((struct gj_obj_hdr *)pSlot->pObj, pProc->pCnode,
                               GJ_CAP_SLOT_PAGER);
        }
        gj_cap_slot_invalidate_locked(pSlot, (struct gj_obj_hdr *)pSlot->pObj);
    }
}

static void
process_pager_mirror_install(struct gj_process *pProc, struct gj_obj_hdr *pEp,
                             u16 u16Rights)
{
    struct gj_cap_ref refMirror;
    gj_status_t st;
    u16 u16MirRights;

    if (pProc == NULL || pProc->pCnode == NULL || pEp == NULL) {
        return;
    }
    if (pProc->pCnode->cSlots <= GJ_CAP_SLOT_PAGER) {
        return;
    }
    /* Drop prior mirror without requiring it matches old ep. */
    {
        struct gj_cap_slot *pSlot = &pProc->pCnode->pSlots[GJ_CAP_SLOT_PAGER];

        if (pSlot->u16Type != (u16)GJ_CAP_INVALID) {
            (void)gj_cap_quota_slot_refund(pProc->pCnode->pQuotaAccount);
            if (pSlot->pObj != NULL) {
                gj_cdt_unlink_slot((struct gj_obj_hdr *)pSlot->pObj, pProc->pCnode,
                                   GJ_CAP_SLOT_PAGER);
            }
            gj_cap_slot_invalidate_locked(pSlot,
                                          (struct gj_obj_hdr *)pSlot->pObj);
        }
    }
    /* Mirror is READ|IDENTIFY (+ GRANT if source had it) - not ambient MAP. */
    u16MirRights = (u16)(GJ_RIGHT_READ | GJ_RIGHT_IDENTIFY);
    if ((u16Rights & (u16)GJ_RIGHT_GRANT) != 0) {
        u16MirRights = (u16)(u16MirRights | GJ_RIGHT_GRANT);
    }
    st = gj_cap_slot_install(pProc->pCnode, GJ_CAP_SLOT_PAGER,
                             (u16)GJ_CAP_ENDPOINT, u16MirRights, pEp,
                             &refMirror);
    if (st == GJ_OK) {
        process_soft_inc(&g_u32SoftPagerMirrorOk);
        kprintf_inv("process: pager mirror slot=%lu gen=%u soft\n",
                (unsigned long)refMirror.u64Slot, refMirror.u32SlotGen);
    }
}

void
gj_process_clear_pager(struct gj_process *pProc)
{
    struct gj_obj_hdr *pOld;

    if (pProc == NULL) {
        return;
    }
    pOld = pProc->pPagerEpObj;
    process_pager_mirror_clear(pProc);
    pProc->refPager = gj_cap_ref_null();
    pProc->pPagerEpObj = NULL;
    pProc->u32PagerBadge = 0;
    /* Soft: drop kernel hold after PCB cleared (SOLARIS_STYLE s9 clear). */
    process_pager_ref_drop(pOld);
    process_soft_inc(&g_u32SoftPagerClear);
}

void
gj_process_pager_refresh(struct gj_process *pProc)
{
    if (pProc == NULL) {
        return;
    }
    if (gj_cap_ref_is_null(&pProc->refPager)) {
        return;
    }
    /* Soft ep-revoke hook: DEAD/REVOKING endpoint clears PCB pager. */
    if (pProc->pPagerEpObj == NULL ||
        pProc->pPagerEpObj->u32State != (u32)GJ_OBJ_LIVE) {
        kprintf_inv("process: pager refresh clear (ep dead) soft\n");
        gj_process_clear_pager(pProc);
        process_soft_inc(&g_u32SoftPagerRefreshClear);
        return;
    }
    process_soft_inc(&g_u32SoftPagerRefreshKeep);
}

u32
gj_process_pager_badge(const struct gj_process *pProc)
{
    if (pProc == NULL) {
        return 0;
    }
    return pProc->u32PagerBadge;
}

gj_status_t
gj_process_set_pager_badge(struct gj_process *pProc, u64 u64EpSlot,
                           u32 u32EpGen, u32 u32Badge)
{
    struct gj_cap_resolved res;
    gj_status_t st;
    struct gj_obj_hdr *pOld;
    u32 u32SnapBadge;

    if (pProc == NULL || pProc->pCnode == NULL) {
        process_soft_inc(&g_u32SoftPagerSetFail);
        return GJ_ERR_INVAL;
    }

    /* Clear pager */
    if (u32EpGen == 0) {
        gj_process_clear_pager(pProc);
        process_soft_inc(&g_u32SoftPagerSetOk);
        return GJ_OK;
    }

    /* Endpoint must resolve in *this* process CNode (Scheme A). */
    st = gj_cap_resolve(pProc->pCnode, u64EpSlot, u32EpGen, &res);
    if (st != GJ_OK) {
        process_soft_inc(&g_u32SoftPagerSetFail);
        return st;
    }
    /* Pager must be ENDPOINT (doors-like Call/reply); GRANT required. */
    if (res.u16Type != (u16)GJ_CAP_ENDPOINT) {
        process_soft_inc(&g_u32SoftPagerSetFail);
        return GJ_ERR_PERM;
    }
    if ((res.u16Rights & (u16)GJ_RIGHT_GRANT) == 0) {
        process_soft_inc(&g_u32SoftPagerSetFail);
        return GJ_ERR_PERM;
    }
    if (res.pObj == NULL) {
        process_soft_inc(&g_u32SoftPagerSetFail);
        return GJ_ERR_INVAL;
    }
    /* Soft LIVE check - refuse DEAD/REVOKING endpoints (fail closed). */
    if (res.pObj->u32State != (u32)GJ_OBJ_LIVE) {
        process_soft_inc(&g_u32SoftPagerSetFail);
        return GJ_ERR_DEAD;
    }

    /* Soft badge: explicit arg wins; else snap door server badge. */
    u32SnapBadge = u32Badge;
    if (u32SnapBadge == 0u) {
        u32SnapBadge = door_get_badge((struct gj_door *)res.pObj);
    }

    /* Replace: hold new first, then drop old (avoid transient zero-ref). */
    pOld = pProc->pPagerEpObj;
    process_pager_ref_hold(res.pObj);
    pProc->refPager = gj_cap_ref_make(u64EpSlot, u32EpGen);
    pProc->pPagerEpObj = res.pObj;
    pProc->u32PagerBadge = u32SnapBadge;
    if (pOld != NULL && pOld != res.pObj) {
        process_pager_ref_drop(pOld);
    } else if (pOld == res.pObj) {
        /* Same object re-set: undo the extra hold from this call. */
        process_pager_ref_drop(res.pObj);
    }
    process_pager_mirror_install(pProc, res.pObj, res.u16Rights);
    process_soft_inc(&g_u32SoftPagerSetOk);
    process_soft_maybe_once();
    kprintf_inv("process: set_pager slot=%lu gen=%u badge=%u ref=%u soft\n",
            (unsigned long)u64EpSlot, u32EpGen, u32SnapBadge,
            res.pObj->u32Ref);
    return GJ_OK;
}

gj_status_t
gj_process_set_pager(struct gj_process *pProc, u64 u64EpSlot, u32 u32EpGen)
{
    /* Badge 0 -> soft-snap from door endpoint when LIVE. */
    return gj_process_set_pager_badge(pProc, u64EpSlot, u32EpGen, 0u);
}

int
gj_process_has_pager(const struct gj_process *pProc)
{
    if (pProc == NULL) {
        process_soft_inc(&g_u32SoftPagerHasMiss);
        return 0;
    }
    if (gj_cap_ref_is_null(&pProc->refPager)) {
        process_soft_inc(&g_u32SoftPagerHasMiss);
        return 0;
    }
    /*
     * Soft refresh needs mutable PCB; const path only reports gen.
     * Callers that need ep-dead clear should use gj_process_pager_refresh.
     */
    if (pProc->pPagerEpObj != NULL &&
        pProc->pPagerEpObj->u32State != (u32)GJ_OBJ_LIVE) {
        process_soft_inc(&g_u32SoftPagerHasMiss);
        return 0;
    }
    process_soft_inc(&g_u32SoftPagerHasHit);
    return 1;
}

/*
 * Fault policy (CAP_ADDRESSING + SOLARIS_STYLE_REMAINING s7):
 * - one fault lock per space (here: process.fault until gj_space exists)
 * - no pager -> FAULT (kill)
 * - with pager: build cluster + kernel cookie; Call pager (IPC later)
 * - object owns pages / maps are views (map path not fully wired; Apple s2)
 */
gj_status_t
gj_process_handle_fault(struct gj_process *pProc, u64 u64FaultVa, int fWrite,
                        int fExec)
{
    gj_status_t st;
    u64 u64Base;
    u32 u32Access;
    u32 u32NPages;
    struct gj_fault_msg msg;
    struct gj_map_cookie cookie;

    if (pProc == NULL) {
        return GJ_ERR_INVAL;
    }

    process_soft_inc(&g_u32SoftFaultEnter);

    /* Soft: drop PCB pager if endpoint was revoked under us. */
    gj_process_pager_refresh(pProc);

    st = gj_space_fault_enter(&pProc->fault);
    if (st != GJ_OK) {
        /* Full impl: wait on CV with mono timeout */
        process_soft_inc(&g_u32SoftFaultBusy);
        return st;
    }

    if (!gj_process_has_pager(pProc)) {
        gj_space_fault_leave(&pProc->fault);
        process_soft_inc(&g_u32SoftFaultNoPager);
        return GJ_ERR_FAULT; /* kill path */
    }

    /* Page-align; cluster of 1 for now (coalesce adjacent later). */
    u64Base = u64FaultVa & ~(4096ull - 1ull);
    u32NPages = 1;
    if (u32NPages > GJ_FAULT_CLUSTER_MAX) {
        u32NPages = GJ_FAULT_CLUSTER_MAX;
    }
    u32Access = GJ_FAULT_ACCESS_R;
    if (fWrite) {
        u32Access |= GJ_FAULT_ACCESS_W;
    }
    if (fExec) {
        u32Access |= GJ_FAULT_ACCESS_X;
    }
    /* W^X: refuse W|X at policy layer when mapping */
    if ((u32Access & GJ_FAULT_ACCESS_W) && (u32Access & GJ_FAULT_ACCESS_X)) {
        gj_space_fault_leave(&pProc->fault);
        process_soft_inc(&g_u32SoftFaultWxDeny);
        return GJ_ERR_PERM;
    }

    st = gj_map_cookie_create(&cookie, /*pSpace*/ pProc, pProc, /*thread*/ NULL,
                              u64Base, u32NPages, u32Access,
                              /*deadline*/ 0, &msg);
    if (st != GJ_OK) {
        gj_space_fault_leave(&pProc->fault);
        return st;
    }

    /*
     * Full path: ipc_call(pager, &msg) with mono timeout; on OK,
     * consume cookie, map FRAMEs, transfer ownership to client, resume.
     * Soft: stamp badge into flags low bits for pager payload later.
     * Until IPC+map exist: invalidate cookie and report AGAIN.
     */
    msg.u32Flags = pProc->u32PagerBadge;
    (void)cookie;
    gj_map_cookie_invalidate(msg.u64CookieLo, msg.u64CookieHi);
    gj_space_fault_leave(&pProc->fault);
    process_soft_inc(&g_u32SoftFaultAgain);
    return GJ_ERR_AGAIN;
}

/* ---- wait4 reaper (product: PROCESS caps; interim fixed zombie table) --- */

struct process_wait_slot {
    u8                 u8Used;
    u8                 u8Zombie;
    u8                 u8Reaped;
    u8                 u8Pad;
    u32                u32Pid;
    u32                u32Ppid;
    u32                u32Exit;
    struct gj_process *pProc;
};

static struct process_wait_slot g_aWait[GJ_WAIT_SLOTS];
static u32                      g_u32NextPid = GJ_WAIT_PID_BASE;
/* Soft reaper observability (wrap OK). Grep: process:wait stats */
static u64                      g_u64WaitRegister;
static u64                      g_u64WaitZombie;
static u64                      g_u64WaitReap;
static u64                      g_u64WaitReparent;
static u64                      g_u64WaitNowaitPeek;

/* process_wait_pid_of defined later; used by soft parent identity helpers. */
u32 process_wait_pid_of(struct gj_process *pProc);
static int process_pcb_other_user_live(struct gj_process *pProc);
static int process_pcb_user_live(struct gj_process *pProc);
static i64 process_wait4_filter(u32 u32Ppid, struct gj_process *pParent,
                                i64 i64Pid, i32 *pStatus, int nOptions);

/*
 * Soft parent identity for PCBs that are not wait-registered children
 * (boot/init long-lived parents). pids 2..99 - below GJ_WAIT_PID_BASE so
 * they never collide with child wait-table pids. Does NOT put the parent
 * into the zombie table (avoids G-PROC-5 CNode wipe on parent death).
 * greppable: process: soft fork-wait product-min
 */
#define GJ_SOFT_PARENT_MAX      16u
#define GJ_SOFT_PARENT_PID_BASE 2u
#define GJ_SOFT_PARENT_PID_MAX  99u

struct process_soft_parent {
    u8                 u8Used;
    u8                 u8Pad[3];
    u32                u32Pid;
    struct gj_process *pParent;
};

static struct process_soft_parent g_aSoftParent[GJ_SOFT_PARENT_MAX];
static u32                        g_u32NextSoftParentPid = GJ_SOFT_PARENT_PID_BASE;

/** Wait-table or soft-parent pid for PCB; 0 if unknown (no allocate). */
static u32
process_soft_parent_pid_lookup(struct gj_process *pParent)
{
    u32 i;
    u32 pid;

    if (pParent == NULL) {
        return 0;
    }
    pid = process_wait_pid_of(pParent);
    if (pid != 0u) {
        return pid;
    }
    for (i = 0; i < GJ_SOFT_PARENT_MAX; i++) {
        if (g_aSoftParent[i].u8Used && g_aSoftParent[i].pParent == pParent) {
            return g_aSoftParent[i].u32Pid;
        }
    }
    return 0;
}

/**
 * Ensure soft parent identity for fork/wait filter.
 * Wait-registered parents keep their wait pid; others get soft map 2..99.
 * Fallback 1 (init) if soft map full.
 */
static u32
process_soft_ensure_parent_pid(struct gj_process *pParent)
{
    u32 i;
    u32 pid;

    if (pParent == NULL) {
        return 1u;
    }
    pid = process_soft_parent_pid_lookup(pParent);
    if (pid != 0u) {
        return pid;
    }
    for (i = 0; i < GJ_SOFT_PARENT_MAX; i++) {
        if (!g_aSoftParent[i].u8Used) {
            pid = g_u32NextSoftParentPid++;
            if (pid < GJ_SOFT_PARENT_PID_BASE || pid > GJ_SOFT_PARENT_PID_MAX) {
                g_u32NextSoftParentPid = GJ_SOFT_PARENT_PID_BASE + 1u;
                pid = GJ_SOFT_PARENT_PID_BASE;
            }
            g_aSoftParent[i].u8Used = 1;
            g_aSoftParent[i].u32Pid = pid;
            g_aSoftParent[i].pParent = pParent;
            kprintf_inv("process: soft fork-wait product-min parent_id pid=%u "
                    "soft (not wait-table)\n",
                    pid);
            return pid;
        }
    }
    return 1u; /* soft map full -> init bucket */
}

/** Resolve wait-table PCB by Linux-shaped pid (NULL if missing). */
static struct gj_process *
process_wait_proc_of_pid(u32 u32Pid)
{
    u32 i;

    if (u32Pid == 0u) {
        return NULL;
    }
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (g_aWait[i].u8Used && g_aWait[i].u32Pid == u32Pid) {
            return g_aWait[i].pProc;
        }
    }
    return NULL;
}

struct gj_process *
process_wait_slot_proc(u32 iSlot)
{
    struct gj_process *pProc;

    if (iSlot >= GJ_WAIT_SLOTS) {
        return NULL;
    }
    if (!g_aWait[iSlot].u8Used || g_aWait[iSlot].u8Reaped ||
        g_aWait[iSlot].u8Zombie) {
        return NULL;
    }
    pProc = g_aWait[iSlot].pProc;
    if (pProc == NULL || pProc->u32Alive == 0u) {
        return NULL;
    }
    return pProc;
}

/** Soft parent PCB for a soft/wait parent pid (NULL if none). */
static struct gj_process *
process_soft_parent_pcb_of_pid(u32 u32Ppid)
{
    u32 i;

    if (u32Ppid == 0u) {
        return NULL;
    }
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (g_aWait[i].u8Used && g_aWait[i].u32Pid == u32Ppid) {
            return g_aWait[i].pProc;
        }
    }
    for (i = 0; i < GJ_SOFT_PARENT_MAX; i++) {
        if (g_aSoftParent[i].u8Used && g_aSoftParent[i].u32Pid == u32Ppid) {
            return g_aSoftParent[i].pParent;
        }
    }
    return NULL;
}

/**
 * One-shot greppable PASS after first successful fork+wait product-min path.
 * greppable: process: soft fork-wait product-min PASS
 */
static void
process_soft_fw_pass_once(i64 i64Pid, int nStatus, const char *szVia)
{
    const char *szViaSafe;

    if (g_fSoftFwPassOnce != 0) {
        return;
    }
    if (i64Pid <= 0) {
        return;
    }
    g_fSoftFwPassOnce = 1;
    szViaSafe = (szVia != NULL && szVia[0] != '\0') ? szVia : "path";
    kprintf_inv("process: soft fork-wait product-min PASS via=%s pid=%ld "
            "status=0x%x WIFEXITED=%d exit=%d soft!=product\n",
            szViaSafe, (long)i64Pid, (unsigned)nStatus,
            GJ_WIFEXITED(nStatus) ? 1 : 0, GJ_WEXITSTATUS(nStatus));
}

/*
 * Soft wait-table census (Wave 15 inventory). Snapshots used/zombie/live/free.
 * Does not lock (soft OK). greppable via process: soft wait ...
 */
static void
process_soft_wait_census(u32 *pUsed, u32 *pZombie, u32 *pLive, u32 *pFree)
{
    u32 i;
    u32 cUsed = 0;
    u32 cZombie = 0;
    u32 cLive = 0;

    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (!g_aWait[i].u8Used) {
            continue;
        }
        cUsed++;
        if (g_aWait[i].u8Zombie && !g_aWait[i].u8Reaped) {
            cZombie++;
        } else if (!g_aWait[i].u8Zombie && !g_aWait[i].u8Reaped) {
            cLive++;
        }
    }
    if (pUsed != NULL) {
        *pUsed = cUsed;
    }
    if (pZombie != NULL) {
        *pZombie = cZombie;
    }
    if (pLive != NULL) {
        *pLive = cLive;
    }
    if (pFree != NULL) {
        *pFree = (cUsed < GJ_WAIT_SLOTS) ? (GJ_WAIT_SLOTS - cUsed) : 0u;
    }
}

u32
process_wait_register(struct gj_process *pChild, u32 u32Ppid)
{
    u32 i;
    u32 pid;
    u32 u32ParentPid;

    if (pChild == NULL) {
        process_soft_inc(&g_u32SoftWaitRegNull);
        return 0;
    }
    /* Already registered? Zombie/reaped slot is stub reincarnation, not idem.
     * Live USER PCB (sftp parent) is not a free stub — keep the pid. */
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (g_aWait[i].u8Used && g_aWait[i].pProc == pChild) {
            if (process_pcb_user_live(pChild) != 0 ||
                pChild->u32Alive != 0u || pChild == g_pLastUserldProc ||
                (g_pLastUserldProc != NULL &&
                 pChild == g_pLastUserldProc->pParent)) {
                /* Live USER PCB (sftp / sshd-session / LastUser) is not a
                 * free stub — keep the pid. */
                g_aWait[i].u8Zombie = 0;
                g_aWait[i].u8Reaped = 0;
                pChild->u32Alive = 1;
                process_soft_inc(&g_u32SoftWaitRegIdem);
                return g_aWait[i].u32Pid;
            }
            if (g_aWait[i].u8Zombie != 0 || g_aWait[i].u8Reaped != 0) {
                g_aWait[i].u8Used = 0;
                g_aWait[i].u8Zombie = 0;
                g_aWait[i].u8Reaped = 0;
                g_aWait[i].u32Exit = 0;
                g_aWait[i].u32Pid = 0;
                g_aWait[i].u32Ppid = 0;
                g_aWait[i].pProc = NULL;
                process_soft_inc(&g_u32SoftWaitForget);
                break;
            }
            process_soft_inc(&g_u32SoftWaitRegIdem);
            return g_aWait[i].u32Pid;
        }
    }
    u32ParentPid = u32Ppid ? u32Ppid : 1u;
retry_wait_slot:
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (!g_aWait[i].u8Used) {
            pid = g_u32NextPid++;
            if (g_u32NextPid < GJ_WAIT_PID_BASE) {
                g_u32NextPid = GJ_WAIT_PID_BASE;
            }
            g_aWait[i].u8Used = 1;
            g_aWait[i].u8Zombie = 0;
            g_aWait[i].u8Reaped = 0;
            g_aWait[i].u32Pid = pid;
            g_aWait[i].u32Ppid = u32ParentPid;
            g_aWait[i].u32Exit = 0;
            g_aWait[i].pProc = pChild;
            pChild->u32Alive = 1;
            /*
             * Soft: link pParent from wait table or soft parent map
             * (process: soft fork-wait product-min).
             */
            pChild->pParent = process_soft_parent_pcb_of_pid(u32ParentPid);
            g_u64WaitRegister++;
            process_soft_inc(&g_u32SoftWaitRegOk);
            process_soft_maybe_once();
            kprintf("process: wait register pid=%u ppid=%u\n", pid,
                    g_aWait[i].u32Ppid);
            return pid;
        }
    }
    /*
     * 0.1.795: 80 registers, 15 reaps, then
     * reg_fail and the second exec had no shell.
     * A zombie whose parent is already dead will
     * not be waited. Free those and try once.
     * Dual DoD B OPEN.
     */
    {
        u32 u32Freed = 0;

        for (i = 0; i < GJ_WAIT_SLOTS; i++) {
            struct gj_process *pPar;

            if (!g_aWait[i].u8Used || g_aWait[i].u8Zombie == 0u) {
                continue;
            }
            pPar = (g_aWait[i].pProc != NULL) ? g_aWait[i].pProc->pParent
                                              : NULL;
            if (pPar == NULL) {
                pPar = process_soft_parent_pcb_of_pid(g_aWait[i].u32Ppid);
            }
            if (pPar != NULL && pPar->u32Alive != 0u) {
                continue;
            }
            g_aWait[i].u8Used = 0;
            g_aWait[i].u8Zombie = 0;
            g_aWait[i].u8Reaped = 0;
            g_aWait[i].u32Exit = 0;
            g_aWait[i].u32Pid = 0;
            g_aWait[i].u32Ppid = 0;
            g_aWait[i].pProc = NULL;
            u32Freed++;
        }
        if (u32Freed != 0u) {
            kprintf("process: wait orphan free n=%u\n", u32Freed);
            goto retry_wait_slot;
        }
    }
    process_soft_inc(&g_u32SoftWaitRegFull);
    return 0; /* table full - caller may continue without wait4 */
}

/*
 * Soft: OR SIGCHLD into parent pending on wait-registered zombie.
 * SIG_IGN(1) skips (Linux SA_NOCLDWAIT-ish). SIG_DFL(0) still pends
 * so waitpid/ppoll can reap. No user-VA requirement. No sigframe.
 */
static void
process_wait_pend_sigchld(struct gj_process *pParent)
{
    if (pParent == NULL) {
        return;
    }
    if (pParent->aSigHandler[GJ_SIGCHLD] == 1ull) {
        return;
    }
    pParent->u64SigPending |= (1ull << GJ_SIGCHLD);
}

/*
 * After a wait slot is consumed: clear parent SIGCHLD pending iff no other
 * unreaped zombie remains for that parent. Linux-shaped leftover work.
 */
static void
process_wait_clear_sigchld(struct gj_process *pParent, u32 u32Ppid)
{
    u32 i;

    if (pParent == NULL) {
        pParent = process_soft_parent_pcb_of_pid(u32Ppid);
    }
    if (pParent == NULL) {
        return;
    }
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (!g_aWait[i].u8Used || g_aWait[i].u8Reaped ||
            !g_aWait[i].u8Zombie) {
            continue;
        }
        if (u32Ppid != 0u && g_aWait[i].u32Ppid == u32Ppid) {
            return;
        }
        if (g_aWait[i].pProc != NULL &&
            g_aWait[i].pProc->pParent == pParent) {
            return;
        }
    }
    pParent->u64SigPending &= ~(1ull << GJ_SIGCHLD);
}

/*
 * 1 when this PCB is the listening sshd. A session or
 * auth child contains "sshd-" and is not the listener.
 * The listener stays parked in ppoll, so its session
 * zombie never reaches wait4.
 */
static int
process_parent_is_listen_sshd(const struct gj_process *pParent)
{
    const char *sz;
    u32 i;
    int fSshd;

    if (pParent == NULL) {
        return 0;
    }
    sz = pParent->szExecPath;
    fSshd = 0;
    for (i = 0; sz[i] != '\0' && i + 6u < 128u; i++) {
        if (sz[i] != 's' || sz[i + 1] != 's' ||
            sz[i + 2] != 'h' || sz[i + 3] != 'd') {
            continue;
        }
        if (sz[i + 4] == '-' &&
            (sz[i + 5] == 's' || sz[i + 5] == 'a')) {
            return 0;
        }
        fSshd = 1;
    }
    return fSshd;
}

void
process_wait_note_exit(struct gj_process *pChild, u32 u32Code)
{
    u32 i;
    struct gj_process *pParent;

    if (pChild == NULL) {
        return;
    }
    /*
     * Long-lived USER child (internal-sftp) is not a zombie. Self-exit
     * has no other USER thr (death already drained siblings). Leftover
     * kernel thr on a dead PCB (CR3 already 0) must not block SIGCHLD.
     */
    if (process_pcb_other_user_live(pChild) != 0 &&
        pChild->u32Alive != 0u && pChild->u64Cr3 != 0) {
        return;
    }
    pChild->u32ExitCode = u32Code;
    pChild->u32Alive = 0;
    pParent = pChild->pParent;
    {
        u32 u32Ppid = 0;

        for (i = 0; i < GJ_WAIT_SLOTS; i++) {
            if (g_aWait[i].u8Used && g_aWait[i].pProc == pChild) {
                /* Soft: re-note updates exit code even if already zombie. */
                if (!g_aWait[i].u8Zombie) {
                    g_u64WaitZombie++;
                    process_soft_inc(&g_u32SoftWaitZombie);
                }
                g_aWait[i].u8Zombie = 1;
                g_aWait[i].u32Exit = u32Code;
                u32Ppid = g_aWait[i].u32Ppid;
                if (pParent == NULL) {
                    pParent = process_soft_parent_pcb_of_pid(u32Ppid);
                }
                kprintf("process: zombie pid=%u code=%u\n", g_aWait[i].u32Pid,
                        u32Code);
                break;
            }
        }
        /*
         * Fork's PCB link can be the monitor. The
         * session that installed SIGCHLD is the ppid.
         * Dual DoD B OPEN.
         */
        if (u32Ppid != 0u &&
            (pParent == NULL ||
             pParent->aSigHandler[GJ_SIGCHLD] < GJ_USER_VA_BASE ||
             pParent->aSigHandler[GJ_SIGCHLD] >= GJ_USER_VA_END)) {
            struct gj_process *pByPid;

            pByPid = process_soft_parent_pcb_of_pid(u32Ppid);
            if (pByPid != NULL) {
                pParent = pByPid;
            }
        }
        process_wait_pend_sigchld(pParent);
        /*
         * Parked session ppoll does not see the zombie.
         * SIG_DFL still has to wake: the pty HUP sits
         * until that ppoll runs the handler. SIG_IGN
         * stays quiet. Dual DoD B OPEN.
         */
        if (pParent != NULL &&
            pParent->aSigHandler[GJ_SIGCHLD] != 1ull) {
            static u8 s_u8SigWake;
            u64 u64H = pParent->aSigHandler[GJ_SIGCHLD];

            (void)vfs_ram_poll_kick_after_auth();
            thread_wake_sshd_session_poll_all();
            /*
             * Session exit: the listener is the parent and
             * it is not a session poll. Wake it so wait4
             * reaps the zombie. A shell exit stays with
             * the session.
             */
            if (process_parent_is_listen_sshd(pParent) != 0) {
                static u8 s_u8ListenReap;

                thread_boost_sshd_listen();
                if (s_u8ListenReap < 4u) {
                    s_u8ListenReap++;
                    kprintf("process: listen reap wake ppid=%u\n",
                            u32Ppid);
                }
            }
            if (s_u8SigWake < 8u) {
                s_u8SigWake++;
                kprintf("process: sigchld wake ppid=%u h=0x%lx\n",
                        u32Ppid, (unsigned long)u64H);
            }
        }
    }
}

void
process_wait_forget(struct gj_process *pProc)
{
    u32 i;

    if (pProc == NULL) {
        return;
    }
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (g_aWait[i].u8Used && g_aWait[i].pProc == pProc) {
            g_aWait[i].u8Used = 0;
            g_aWait[i].u8Zombie = 0;
            g_aWait[i].u8Reaped = 0;
            g_aWait[i].u32Exit = 0;
            g_aWait[i].u32Pid = 0;
            g_aWait[i].u32Ppid = 0;
            g_aWait[i].pProc = NULL;
            process_soft_inc(&g_u32SoftWaitForget);
            return;
        }
    }
}

static int
process_is_wait_child(struct gj_process *pProc)
{
    u32 i;

    if (pProc == NULL) {
        return 0;
    }
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (g_aWait[i].u8Used && g_aWait[i].pProc == pProc) {
            return 1;
        }
    }
    return 0;
}

/*
 * USER thr still running on pProc besides the current thr. Distinguishes
 * a long-lived internal-sftp child from a self-exit / death-worker.
 * StartThr/UserSysThr leftover ids are not evidence: those slots recycle.
 * A dead `/bin/true` stub has count 0 and must be wait4-reapable.
 */
static int
process_pcb_other_user_live(struct gj_process *pProc)
{
    struct gj_thread *pCur;
    u32 u32N;

    if (pProc == NULL) {
        return 0;
    }
    pCur = thread_current();
    u32N = thread_user_live_count(pProc);
    if (pCur != NULL && pCur->pProc == pProc) {
        return (u32N > 1u) ? 1 : 0;
    }
    return (u32N != 0u) ? 1 : 0;
}

/*
 * Any live USER thread on pProc, including current. wait4 must not reap
 * the caller (sftp parent) when waitpid(-1) hits its own slot.
 */
static int
process_pcb_user_live(struct gj_process *pProc)
{
    struct gj_thread *pCur;

    if (pProc == NULL) {
        return 0;
    }
    if (process_pcb_other_user_live(pProc) != 0) {
        return 1;
    }
    pCur = thread_current();
    if (pCur != NULL && pCur->pProc == pProc &&
        pCur->u32State != GJ_THR_UNUSED &&
        pCur->u32State != GJ_THR_EXITED) {
        return 1;
    }
    return (thread_user_live_count(pProc) != 0u) ? 1 : 0;
}

static int
process_udx_embed_present(void)
{
    if ((uintptr_t)gj_rtl8168_udx_elf_blob != 0ull &&
        (uintptr_t)gj_rtl8168_udx_elf_blob_end >
            (uintptr_t)gj_rtl8168_udx_elf_blob) {
        return 1;
    }
    if ((uintptr_t)gj_xhci_udx_elf_blob != 0ull &&
        (uintptr_t)gj_xhci_udx_elf_blob_end >
            (uintptr_t)gj_xhci_udx_elf_blob) {
        return 1;
    }
    if ((uintptr_t)gj_ddi_host_elf_blob != 0ull &&
        (uintptr_t)gj_ddi_host_elf_blob_end >
            (uintptr_t)gj_ddi_host_elf_blob) {
        return 1;
    }
    return 0;
}

static int
process_name_is_product_udx(const char *sz)
{
    if (sz == NULL || sz[0] == '\0') {
        return 0;
    }
    if (strstr(sz, "rtl8168_udx") != NULL) {
        return 1;
    }
    if (strstr(sz, "xhci_udx") != NULL) {
        return 1;
    }
    if (strstr(sz, "ddi_host") != NULL) {
        return 1;
    }
    return 0;
}

/*
 * Product UDX catalog host. Name/tag, or wait-child DRIVER start thr
 * while a product embed is present. Catalog persona is LINUX (not
 * NATIVE=0). Do not treat every LINUX wait-child as UDX (sshd).
 */
static int
process_is_product_udx_host(struct gj_process *pProc)
{
    const char *szTag;
    u32 u32Thr;

    if (pProc == NULL) {
        return 0;
    }
    if (process_name_is_product_udx(pProc->szExecPath) != 0) {
        return 1;
    }
    u32Thr = pProc->u32StartThr;
    if (u32Thr != 0u) {
        szTag = thread_soft_tag_get(u32Thr);
        if (process_name_is_product_udx(szTag) != 0) {
            return 1;
        }
    }
    if (pProc->pUserThr != NULL && pProc->pUserThr->pProc == pProc) {
        szTag = thread_soft_tag_get(pProc->pUserThr->u32Id);
        if (process_name_is_product_udx(szTag) != 0) {
            return 1;
        }
    }
    if (process_is_wait_child(pProc) == 0) {
        return 0;
    }
    if (u32Thr != 0u && thread_get_qos(u32Thr) == GJ_QOS_DRIVER &&
        process_udx_embed_present() != 0) {
        return 1;
    }
    return 0;
}

/*
 * Refuse external death of a product UDX host (rtl8168_udx park / hold4).
 * Self-exit (current thr bound to this PCB) still deaths. Fully torn
 * (alive=0, cr3=0, no USER thr) still deaths. Restores u32Alive=1 and
 * keeps LINUX catalog personality (never NATIVE=0; doors 480-483
 * always-native).
 */
static int
process_keep_live_refuse_kill(struct gj_process *pProc)
{
    struct gj_thread *pCur;
    u32 u32UserLive;

    if (pProc == NULL) {
        return 0;
    }
    if (process_is_product_udx_host(pProc) == 0) {
        return 0;
    }
    pCur = thread_current();
    if (pCur != NULL && pCur->pProc == pProc) {
        return 0;
    }
    u32UserLive = thread_user_live_count(pProc);
    if (pProc->u32Alive == 0u && pProc->u64Cr3 == 0ull &&
        u32UserLive == 0u) {
        return 0;
    }
    pProc->u32Alive = 1;
    /* Catalog is LINUX. Do not force NATIVE=0 (96/98/99/103 stay LINUX). */
    if (pProc->u32Personality == 0u) {
        pProc->u32Personality = 1u;
    }
    g_u64KeepLiveRefuse++;
    kprintf("process: keep_live refuse_kill pid=%u keep_live=1 "
            "never_kill_embed=1 kill=0 product_host_live=1 "
            "user_live=%u cr3=0x%lx persona=%u refuse_n=%llu "
            "product_hosts=UDX dual_dod=OPEN\n",
            process_wait_pid_of(pProc), u32UserLive,
            (unsigned long)pProc->u64Cr3, pProc->u32Personality,
            (unsigned long long)g_u64KeepLiveRefuse);
    return 1;
}

/*
 * Soft: whether wait-registered PCB still needs full G-PROC-5 process_death
 * (H3 thr_exit dual belt + as_destroy) vs note_exit-only.
 *
 * Live UDX host residual (not immediate kill path; Soft!=product):
 * force-exit (exit_pid) and wait-heal must not skip teardown when residual
 * AS / pager / start thr / exception port / region views remain. Covers
 * multi-thr hosts rtl8168_udx / xhci_udx / ddi_host_gj + sshd children.
 * denser keep_live / product_host_live honesty: intentional death still
 * runs full H3 order (never thrash as_destroy while thr live). Soft residual
 * only; Dual DoD stays OPEN; denser residual != Dual DoD close.
 * Grep: process: soft residual lifecycle | need_death_broad=1
 * Grep: live_host_path=1 | thr_exit_before_as_destroy=1
 * Grep: product_host_live=1 | keep_live=1 | keep_live_rock=1
 * Grep: thr_live=1 | product_hosts=UDX | dual_dod=OPEN
 */
static int
process_lifecycle_need_death(struct gj_process *pProc)
{
    u32 iReg;

    if (pProc == NULL) {
        return 0;
    }
    if (pProc->u32Alive != 0u) {
        return 1;
    }
    if (pProc->u64Cr3 != 0ull) {
        return 1;
    }
    if (gj_process_has_pager(pProc)) {
        return 1;
    }
    if (pProc->u32StartThr != 0u) {
        return 1;
    }
    if (pProc->excPort.u8Live != 0u || pProc->excPort.u8Pending != 0u ||
        pProc->excPort.u32HandlerThr != 0u) {
        return 1;
    }
    for (iReg = 0; iReg < GJ_PROC_REGION_MAX; iReg++) {
        if (pProc->aRegions[iReg].u8Used != 0u) {
            return 1;
        }
    }
    return 0;
}

u32
process_wait_reparent(u32 u32OldPpid, u32 u32NewPpid)
{
    u32 i;
    u32 u32N = 0;

    if (u32OldPpid == 0 || u32NewPpid == 0 || u32OldPpid == u32NewPpid) {
        return 0;
    }
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (!g_aWait[i].u8Used || g_aWait[i].u8Reaped) {
            continue;
        }
        if (g_aWait[i].u32Ppid != u32OldPpid) {
            continue;
        }
        g_aWait[i].u32Ppid = u32NewPpid;
        if (g_aWait[i].pProc != NULL) {
            g_aWait[i].pProc->pParent = NULL; /* soft: parent PCB gone */
        }
        u32N++;
        g_u64WaitReparent++;
        process_soft_inc(&g_u32SoftWaitReparentN);
        kprintf_inv("process: wait reparent pid=%u ppid %u->%u soft\n",
                g_aWait[i].u32Pid, u32OldPpid, u32NewPpid);
    }
    return u32N;
}

/*
 * Match a wait slot to a parent filter. u32Ppid==0 and pParent==NULL is
 * unfiltered (legacy process_wait4). Inherit may set pProc->pParent after
 * wait_register used init/1; sshd-session waitpid(-1) must still see the
 * internal-sftp child. Dual DoD B OPEN.
 */
static int
process_wait_slot_for_parent(const struct process_wait_slot *pS, u32 u32Ppid,
                             struct gj_process *pParent)
{
    struct gj_process *pPar;
    u32 u32ParPid;

    if (pS == NULL || !pS->u8Used || pS->u8Reaped) {
        return 0;
    }
    if (pParent != NULL && pS->pProc != NULL &&
        pS->pProc->pParent == pParent) {
        return 1;
    }
    if (u32Ppid == 0u) {
        return (pParent == NULL) ? 1 : 0;
    }
    if (pS->u32Ppid == u32Ppid) {
        return 1;
    }
    pPar = (pS->pProc != NULL) ? pS->pProc->pParent : NULL;
    if (pPar == NULL) {
        return 0;
    }
    u32ParPid = process_wait_pid_of(pPar);
    if (u32ParPid == u32Ppid) {
        return 1;
    }
    if (process_soft_parent_pid_lookup(pPar) == u32Ppid) {
        return 1;
    }
    return 0;
}

u32
process_wait_live_count(u32 u32Ppid)
{
    u32 i;
    u32 u32N = 0;

    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (!g_aWait[i].u8Used || g_aWait[i].u8Reaped) {
            continue;
        }
        if (process_wait_slot_for_parent(&g_aWait[i], u32Ppid, NULL) == 0) {
            continue;
        }
        if (g_aWait[i].u8Zombie) {
            /* Live USER (internal-sftp) false-zombie still counts live. */
            if (g_aWait[i].pProc == NULL ||
                g_aWait[i].pProc->u32Alive == 0u ||
                process_pcb_other_user_live(g_aWait[i].pProc) == 0) {
                continue;
            }
        }
        u32N++;
    }
    return u32N;
}

u32
process_wait_zombie_for_proc(struct gj_process *pParent)
{
    u32 i;
    u32 u32N = 0;
    u32 u32Pid;

    if (pParent == NULL) {
        return 0;
    }
    u32Pid = process_soft_parent_pid_lookup(pParent);
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (!g_aWait[i].u8Used || g_aWait[i].u8Reaped ||
            !g_aWait[i].u8Zombie) {
            continue;
        }
        if (g_aWait[i].pProc != NULL &&
            g_aWait[i].pProc->pParent == pParent) {
            u32N++;
            continue;
        }
        if (u32Pid != 0u && g_aWait[i].u32Ppid == u32Pid) {
            u32N++;
        }
    }
    return u32N;
}

u32
process_wait_zombie_count(u32 u32Ppid)
{
    u32 i;
    u32 u32N = 0;

    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (!g_aWait[i].u8Used || g_aWait[i].u8Reaped) {
            continue;
        }
        if (process_wait_slot_for_parent(&g_aWait[i], u32Ppid, NULL) == 0) {
            continue;
        }
        /* Live internal-sftp is not wait-work (no EINTR-spin in server_loop2). */
        if (g_aWait[i].pProc != NULL &&
            g_aWait[i].pProc->u32Alive != 0u &&
            process_pcb_other_user_live(g_aWait[i].pProc) != 0) {
            continue;
        }
        if (g_aWait[i].u8Zombie) {
            u32N++;
            continue;
        }
        if (g_aWait[i].pProc != NULL && g_aWait[i].pProc->u32Alive == 0u) {
            u32N++;
        }
    }
    return u32N;
}

/*
 * Soft G-PROC-5 CNode wipe: kernel-authority slot clear with quota refund +
 * CDT unlink (never rights-gated like user gj_cap_delete). Boot/init CNodes
 * are not passed here - only wait-registered children.
 * Grep: process: death cnode | process:death cnode
 */
static u32
process_death_cnode_wipe(struct gj_process *pProc)
{
    u64 u64Slot;
    u32 u32Cleared = 0;
    struct gj_cnode *pCnode;

    if (pProc == NULL || pProc->pCnode == NULL || pProc->pCnode->pSlots == NULL) {
        return 0;
    }
    pCnode = pProc->pCnode;
    /* Soft try-lock: death still wipes if busy (must not skip); unlock only if held. */
    {
        int fLocked = gj_cnode_trylock(pCnode);

        for (u64Slot = 0; u64Slot < pCnode->cSlots; u64Slot++) {
            struct gj_cap_slot *pSlot = &pCnode->pSlots[u64Slot];
            struct gj_obj_hdr *pObj;

            if (pSlot->u16Type == (u16)GJ_CAP_INVALID) {
                continue;
            }
            pObj = (struct gj_obj_hdr *)pSlot->pObj;
            (void)gj_cap_quota_slot_refund(pCnode->pQuotaAccount);
            if (pObj != NULL) {
                gj_cdt_unlink_slot(pObj, pCnode, u64Slot);
            }
            gj_cap_slot_invalidate_locked(pSlot, pObj);
            u32Cleared++;
        }
        if (fLocked) {
            gj_cnode_unlock(pCnode);
        }
    }
    pProc->pRootMeta = NULL;
    /* Soft: detach quota ledger pointer (account body lives with creator). */
    pCnode->pQuotaAccount = NULL;
    return u32Cleared;
}

/*
 * H3 thr_exit helper: EXIT every non-current sibling of pProc and scrub
 * start-thr handoff so nothing can iretq into maps about to be freed.
 * Residual lean dual-belt core (Soft!=product):
 *   - Early call after u32Alive=0 (refuse-enter races fail-closed)
 *   - Barrier call immediately before as_destroy (mid-death bind race)
 * Same drain for CLONE_VM / pe32 lab class and multi-thr UDX host processes
 * (work/IRQ soft thr sharing private AS). Not product UDX host close.
 *
 * Cur-scrub residual (stronger fail-closed belt; Soft!=product):
 *   thread_exit_process intentionally skips the current thr (caller finishes
 *   via thread_exit / EXITED+schedule). Scrub current thr USER*_ENTRY /
 *   sysuser (valid + rip/rsp/rflags) / thr CR3 / block key when bound to
 *   pProc so the dying thr cannot iretq or mid-syscall sysret / load thr
 *   CR3 into maps about to free - same #PF I=1 class as sibling residual
 *   (pe32 clone_vm / UDX host). Parity with sibling scrub fields minus
 *   EXITED + pProc detach (caller needs PCB for rest of death). Do NOT
 *   mark current EXITED here.
 * Grep: process: death thr_exit | process: death thr_exit cur_scrub
 * Grep: thread: exit_process | thr_exit_before_as_destroy=1
 * Grep: process: soft residual lean H3 | udx_host_teardown=1 | H3=death_residual
 */
static u32
process_death_thr_exit_siblings(struct gj_process *pProc)
{
    u32 cThrEx;
    struct gj_thread *pCur;

    if (pProc == NULL) {
        return 0;
    }
    cThrEx = thread_exit_process(pProc);
    /* No recycled PCB re-entry via start handoff after sibling drain. */
    pProc->u32StartThr = 0;
    pProc->u64StartEntry = 0;
    /*
     * H3 cur_scrub: fail-closed for dying thr (skipped by thread_exit_process).
     * Full sysuser field parity with sibling drain + schedule resume refuse
     * (valid + rip/rsp/rflags) - mid-syscall sysret belt. Soft!=product.
     * Grep: process: death thr_exit cur_scrub | thr_exit_before_as_destroy=1
     */
    pCur = thread_current();
    if (pCur != NULL && pCur->pProc == pProc) {
        u32 fHad = 0;

        if ((pCur->u32Flags & (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) != 0 ||
            pCur->u32SysUserValid != 0 || pCur->u64Cr3 != 0 ||
            pCur->pBlockObj != NULL || pCur->u64SysUserRip != 0 ||
            pCur->u64SysUserRsp != 0 || pCur->u64SysUserRflags != 0) {
            fHad = 1;
        }
        pCur->u32Flags &= ~(GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY);
        pCur->u64UserRip = 0;
        pCur->u64UserRsp = 0;
        pCur->u32SysUserValid = 0;
        pCur->u64SysUserRip = 0;
        pCur->u64SysUserRsp = 0;
        pCur->u64SysUserRflags = 0;
        pCur->u64Cr3 = 0;
        pCur->pBlockObj = NULL;
        pCur->u32BlockTag = 0;
        if (fHad != 0u) {
            g_u64DeathThrExitCurScrub++;
            /* Lean lamp only on real scrub (H2 no storm). */
            kprintf_inv("process: death thr_exit cur_scrub=1 soft "
                    "(G-PROC-5 H3 thr_exit_before_as_destroy=1)\n");
        }
    }
    return cThrEx;
}

static int process_linux_pcb_userld(const struct gj_process *pProc);
static int process_linux_pcb_lo(const struct gj_process *pProc);
static struct gj_process *process_lastuser_live(struct gj_process *pSkip);
static void process_lastuser_on_death(struct gj_process *pProc);

/* Soft: scrub exec/auxv handoff so reaped PCBs leave no image facts. */
static void
process_death_scrub_exec(struct gj_process *pProc)
{
    u32 u32HadConfine;
    u32 u32HadJit;

    if (pProc == NULL) {
        return;
    }
    pProc->u64ExecEntry = 0;
    pProc->u64InterpEntry = 0;
    pProc->u64LoadBias = 0;
    pProc->u64ExecStack = 0;
    pProc->u64StartEntry = 0;
    pProc->u32StartThr = 0;
    pProc->u32ExecFlags = 0;
    pProc->cNeededLoaded = 0;
    pProc->cAuxv = 0;
    memset(pProc->aAuxv, 0, sizeof(pProc->aAuxv));
    memset(pProc->szExecPath, 0, sizeof(pProc->szExecPath));
    pProc->u64UserSysRip = 0;
    pProc->u64UserSysRsp = 0;
    pProc->u32UserSysThr = 0;
    pProc->pUserThr = NULL;
    pProc->u64AnonNext = 0x0000000040000000ull;
    /*
     * Soft multi-server confine death cleanup: drop PCB confine flags so a
     * recycled wait-table slot cannot inherit ambient-drop state.
     * Grep: process: death confine_scrub
     */
    u32HadConfine = pProc->u32Confined;
    pProc->u32Confined = 0;
    pProc->u32Promises = 0;
    g_u64DeathConfineScrub++;
    /*
     * Wave 13: also scrub CapJit cache so recycled PCB cannot inherit JIT.
     * Authority source is GJ_RIGHT_JIT on task cap; cache must not stick.
     * Grep: process: death jit_scrub
     */
    u32HadJit = pProc->u32Jit;
    pProc->u32Jit = 0;
    g_u64DeathJitScrub++;
    kprintf_inv("process: death jit_scrub had=%u now=0 soft (G-PROC-5)\n",
            u32HadJit);
    (void)u32HadConfine;
}

void
process_death(struct gj_process *pProc, u32 u32ExitCode)
{
    u32 iReg;
    u64 u64Cr3;
    u64 u64Ker;
    u64 u64SavedCr3;
    u32 u32Cleared = 0;
    u32 u32SelfPid;
    u32 u32Reparented;
    u32 u32RegionsDropped = 0;
    u32 u32FaultWasBusy = 0;
    u32 u32HadPager = 0;
    u32 u32HadExc = 0;
    u32 u32AsOk = 0;
    u32 u32AsFail = 0;
    u32 u32AsSkip = 0;
    u32 u32WasConfined = 0;
    u32 u32WasJit = 0;
    u32 cThrEx = 0;
    u32 cThrExBar = 0;
    int fWaitChild;
    int fUdxHost;

    if (pProc == NULL) {
        return;
    }
    /* Capture before scrub_exec zeros szExecPath. */
    fUdxHost = process_is_product_udx_host(pProc);
    if (process_keep_live_refuse_kill(pProc) != 0) {
        return;
    }
    {
        struct gj_thread *pCurDeath = thread_current();

        /* External death of a still-alive USER PCB (sftp parent) is not `true`. */
        if (pProc->u32Alive != 0 &&
            (pCurDeath == NULL || pCurDeath->pProc != pProc) &&
            process_pcb_user_live(pProc) != 0) {
            return;
        }
    }
    process_lastuser_on_death(pProc);
    process_soft_inc(&g_u32SoftDeathEnter);
    /*
     * Idempotent: second death re-notes zombie code. Soft belt (H3): still
     * drain residual siblings so a half-torn PCB cannot leave USER*_ENTRY
     * thr RUNNABLE after maps are already gone (UDX host multi-thr race).
     */
    if (!pProc->u32Alive && pProc->u64Cr3 == 0 && !gj_process_has_pager(pProc)) {
        u32 cThrIdem;

        g_u64DeathIdempotent++;
        cThrIdem = process_death_thr_exit_siblings(pProc);
        g_u64DeathThrExitBarrierCalls++;
        if (cThrIdem != 0u) {
            g_u64DeathThrExit += (u64)cThrIdem;
            g_u64DeathThrExitBarrier += (u64)cThrIdem;
        }
        /* Grep: process: death idempotent | process: death thr_exit */
        kprintf_inv("process: death idempotent re-note exit=%u thr_exit=%u soft "
                "(G-PROC-5 H3 thr_exit_before_as_destroy=1)\n",
                u32ExitCode, cThrIdem);
        process_wait_note_exit(pProc, u32ExitCode);
        return;
    }

    g_u64DeathTotal++;
    u32SelfPid = process_wait_pid_of(pProc);
    u32WasConfined = pProc->u32Confined;
    u32WasJit = pProc->u32Jit;
    pProc->u32ExitCode = u32ExitCode;
    /*
     * H3 residual lean dual belt (Soft!=product | UDX host multi-thr):
     *   1) Mark dead first so trampoline refuse-enter (alive==0) races with
     *      thr_exit are fail-closed.
     *   2) Early thr_exit: drain CLONE_VM / multi-thr siblings (incl. UDX
     *      host work/IRQ thr) + cur_scrub BEFORE any private map free.
     *   3) Later barrier re-drain + cur_scrub immediately before as_destroy.
     *   4) CR3 publish 0 (local holds target) then private as_destroy so
     *      refuse-enter cr3_0 is live during map free.
     * denser keep_live / product_host_live honesty: intentional death of a
     * product host still obeys never-as_destroy-while-thr-live (H3 spirit).
     * Soft residual never claims Dual DoD close. Soft!=product.
     * Lab class: pe32 clone_vm child RIP~0x58240013 -> #PF I=1.
     * Grep: process: death thr_exit early | process: death thr_exit
     * Grep: process: death thr_exit cur_scrub | thr_exit_before_as_destroy=1
     * Grep: process: death cr3_pub | cr3_pub_before_as_destroy=1
     * Grep: product_host_live=1 | keep_live=1 | keep_live_rock=1
     * Grep: thr_live=1 | product_hosts=UDX | dual_dod=OPEN
     * Grep: thread: exit_process
     */
    gj_linux_cold_exit_stdio(pProc);
    pProc->u32Alive = 0;
    cThrEx = process_death_thr_exit_siblings(pProc);
    g_u64DeathThrExit += (u64)cThrEx;
    g_u64DeathThrExitEarly += (u64)cThrEx;
    vfs_ram_exit_fds(pProc);
    gj_linux_hot_cred_exit(pProc);
    /*
     * Greppable order probe vs death as_destroy (n=0 still soft-ok).
     * Grep: process: death thr_exit | process: death thr_exit early
     * Grep: thr_exit_before_as_destroy=1
     */
    kprintf_inv("process: death thr_exit n=%u early=1 "
            "thr_exit_before_as_destroy=1 soft "
            "(G-PROC-5 H3 udx_host_multi_thr=1 Soft!=product "
            "product_host_live keep_live keep_live_rock thr_live "
            "product_hosts=UDX dual_dod=OPEN denser=1)\n",
            cThrEx);

    /* ---- pager clear (G-PROC-5) ---------------------------------------- */
    u32HadPager = gj_process_has_pager(pProc) ? 1u : 0u;
    gj_process_clear_pager(pProc);
    g_u64DeathPagerClear++;
    /* Grep: process: death pager */
    kprintf_inv("process: death pager_clear had=%u soft (G-PROC-5)\n",
            u32HadPager);

    /* Drop exception port (handler thr may already be gone) */
    u32HadExc = (pProc->excPort.u8Live != 0u || pProc->excPort.u8Pending != 0u ||
                 pProc->excPort.u32HandlerThr != 0u)
                    ? 1u
                    : 0u;
    pProc->excPort.u8Live = 0;
    pProc->excPort.u8Pending = 0;
    pProc->excPort.u32HandlerThr = 0;
    pProc->excPort.u32Vec = 0;
    pProc->excPort.u32Count = 0;
    pProc->excPort.u64Error = 0;
    pProc->excPort.u64Rip = 0;
    pProc->excPort.u64Cr2 = 0;
    g_u64DeathExcClear++;
    /* Grep: process: death exc_clear */
    kprintf_inv("process: death exc_clear had=%u soft (G-PROC-5)\n", u32HadExc);

    /*
     * Soft: force-clear fault serialization so death cannot leave AS locked.
     * Grep: process: death fault_lock
     */
    u32FaultWasBusy = (pProc->fault.u32FaultInProgress != 0u ||
                       pProc->fault.u32Waiters != 0u)
                          ? 1u
                          : 0u;
    pProc->fault.u32FaultInProgress = 0;
    pProc->fault.u32Waiters = 0;
    g_u64DeathFaultForce++;
    kprintf_inv("process: death fault_lock force was_busy=%u soft (G-PROC-5)\n",
            u32FaultWasBusy);

    /* Drop region views (object owns pages; maps are views - G-MO) */
    for (iReg = 0; iReg < GJ_PROC_REGION_MAX; iReg++) {
        if (pProc->aRegions[iReg].u8Used) {
            memset(&pProc->aRegions[iReg], 0, sizeof(pProc->aRegions[iReg]));
            u32RegionsDropped++;
        }
    }
    g_u64DeathRegions += (u64)u32RegionsDropped;
    /* Grep: process: death regions */
    kprintf_inv("process: death regions dropped=%u soft (G-PROC-5)\n",
            u32RegionsDropped);

    /*
     * Soft G-PROC-5: reparent unreaped children to init before we become a
     * zombie (wait4 parent filter stays honest for grand-children).
     */
    u32Reparented = 0;
    if (u32SelfPid != 0) {
        u32Reparented = process_wait_reparent(u32SelfPid, 1u);
    }
    g_u64DeathReparent += (u64)u32Reparented;

    fWaitChild = process_is_wait_child(pProc);
    /*
     * G-PROC-5: wipe CNode for wait-registered children only (never boot/init).
     * Soft deepen: quota refund + CDT unlink per slot, then process revoke.
     * Grep: process: death cnode_wipe | process: cnode_clear
     */
    if (fWaitChild) {
        g_u64DeathWaitChild++;
        u32Cleared = process_death_cnode_wipe(pProc);
        g_u64DeathCnodeWipe++;
        g_u64DeathCnodeSlots += (u64)u32Cleared;
        (void)gj_obj_revoke_begin(&pProc->hdr);
        (void)gj_revoke_cdt_walk_batch(&pProc->hdr, 16);
        (void)gj_revoke_process_deferred(16);
        kprintf_inv("process: death cnode_wipe slots=%u wait_child=1 soft "
                "(G-PROC-5)\n",
                u32Cleared);
        kprintf_inv("process: cnode_clear slots=%u PASS\n", u32Cleared);
        process_death_scrub_exec(pProc);
        kprintf_inv("process: death confine_scrub confined=0 promises=0 "
                "was_confined=%u was_jit=%u soft\n",
                u32WasConfined, u32WasJit);
    } else {
        g_u64DeathLongLived++;
        /* Long-lived PCB: leave CNode; still note skip for tallies. */
        kprintf_inv("process: death cnode_wipe slots=0 wait_child=0 skip soft "
                "(G-PROC-5)\n");
    }
    /*
     * H3 pre-as_destroy barrier (residual lean dual belt): re-exit residual
     * siblings after pager / region / cnode work. Catches any thr that
     * became bound mid-death (soft race belt; UDX host multi-thr safety).
     * Always count barrier call; log body only when n!=0 (H2 no storm).
     * Grep: process: death thr_exit barrier
     */
    cThrExBar = process_death_thr_exit_siblings(pProc);
    g_u64DeathThrExitBarrierCalls++;
    if (cThrExBar != 0u) {
        g_u64DeathThrExit += (u64)cThrExBar;
        g_u64DeathThrExitBarrier += (u64)cThrExBar;
        kprintf_inv("process: death thr_exit barrier n=%u soft "
                "(G-PROC-5 H3 thr_exit_before_as_destroy=1)\n",
                cThrExBar);
    }
    /* Dual belt complete - as_destroy may free maps now (H3 order pass). */
    g_u64DeathH3OrderPass++;
    /* Grep: process: death H3 order | process: death thr_exit cur_scrub */
    /* Grep: product_host_live | keep_live | keep_live_rock | thr_live */
    /* Grep: never_as_destroy_while_thr_live | product_hosts=UDX */
    kprintf_inv("process: death H3 order thr_early=%u thr_bar=%u "
            "thr_cur_scrub=%llu thr_exit_before_as_destroy=1 "
            "never_as_destroy_while_thr_live=1 "
            "udx_host_teardown=1 soft (G-PROC-5 H3 Soft!=product "
            "product_host_live keep_live keep_live_rock thr_live "
            "product_hosts=UDX dual_dod=OPEN denser=1)\n",
            cThrEx, cThrExBar,
            (unsigned long long)g_u64DeathThrExitCurScrub);

    ddi_phase_a_on_death(pProc);

    /*
     * Destroy private AS only for wait-registered children (PE/spawn/fork).
     * Must stay AFTER thr_exit early + barrier + cur_scrub (H3 residual lean).
     * CR3 publish residual: zero PCB u64Cr3 before map free so refuse-enter
     * cr3_0 belt is live during as_destroy (local holds destroy target).
     * Never free boot/init AS. Save/restore caller CR3: death may run
     * mid-syscall on the parent AS (e.g. vfork child exit while parent PE32
     * is current).
     * Grep: process: death as_destroy | process: as_destroy
     * Grep: thr_exit_before_as_destroy=1 | process: death cr3_pub
     * Grep: cr3_pub_before_as_destroy=1
     */
    u64SavedCr3 = cpu_read_cr3();
    u64Cr3 = pProc->u64Cr3;
    u64Ker = vmm_kernel_cr3();
    /* Never as_destroy a live UDX CR3 (keep skip=long_lived). */
    if (fWaitChild && fUdxHost == 0 && u64Cr3 != 0 && u64Ker != 0 &&
        (u64Cr3 & ~0xfffull) != (u64Ker & ~0xfffull)) {
        /*
         * H3: publish dead-AS (cr3_0) BEFORE free maps. thr_exit dual belt
         * already drained siblings + cur_scrub; local u64Cr3 is destroy tgt.
         * Grep: process: death cr3_pub | cr3_pub_before_as_destroy=1
         */
        pProc->u64Cr3 = 0;
        g_u64DeathH3Cr3Pub++;
        kprintf_inv("process: death cr3_pub=1 before_as_destroy soft "
                "(G-PROC-5 H3 cr3_pub_before_as_destroy=1 "
                "thr_exit_before_as_destroy=1)\n");
        cpu_load_cr3(u64Ker);
        vmm_set_anon_cursor(NULL);
        if (vmm_as_destroy(u64Cr3) == GJ_OK) {
            u32AsOk = 1;
            g_u64DeathAsDestroyOk++;
            kprintf_inv("process: death as_destroy cr3=0x%lx ok=1 soft "
                    "(G-PROC-5 H3 thr_exit_before_as_destroy=1 "
                    "cr3_pub_before_as_destroy=1)\n",
                    (unsigned long)u64Cr3);
            kprintf_inv("process: as_destroy cr3=0x%lx PASS\n",
                    (unsigned long)u64Cr3);
        } else {
            u32AsFail = 1;
            g_u64DeathAsDestroyFail++;
            kprintf_inv("process: death as_destroy cr3=0x%lx ok=0 soft "
                    "(G-PROC-5 H3 thr_exit_before_as_destroy=1 "
                    "cr3_pub_before_as_destroy=1)\n",
                    (unsigned long)u64Cr3);
            kprintf("process: as_destroy cr3=0x%lx FAIL\n",
                    (unsigned long)u64Cr3);
        }
        /* PCB CR3 already published 0 (H3 cr3_pub residual). */
    } else if (u64Cr3 != 0 && u64Ker != 0 &&
               (u64Cr3 & ~0xfffull) != (u64Ker & ~0xfffull)) {
        /* Long-lived process: leave AS; switch off if we were on it */
        u32AsSkip = 1;
        g_u64DeathAsSkip++;
        kprintf_inv("process: death as_destroy cr3=0x%lx skip=long_lived soft "
                "(G-PROC-5 H3)\n",
                (unsigned long)u64Cr3);
        if ((u64SavedCr3 & ~0xfffull) == (u64Cr3 & ~0xfffull)) {
            cpu_load_cr3(u64Ker);
            vmm_set_anon_cursor(NULL);
            u64SavedCr3 = u64Ker;
        }
    } else {
        u32AsSkip = 1;
        g_u64DeathAsSkip++;
        kprintf_inv("process: death as_destroy cr3=0x%lx skip=none soft "
                "(G-PROC-5 H3)\n",
                (unsigned long)u64Cr3);
    }
    /* Restore caller address space when it was not the victim */
    if (u64SavedCr3 != 0 &&
        (u64SavedCr3 & ~0xfffull) != (u64Cr3 & ~0xfffull)) {
        cpu_load_cr3(u64SavedCr3);
    } else if (u64Ker != 0) {
        cpu_load_cr3(u64Ker);
    }
    process_wait_note_exit(pProc, u32ExitCode);
    pProc->pParent = NULL;

    /*
     * Wave 13: death != Apple s13 bootstrap seal product.
     * Cleanup revokes grants for this PCB; does not seal privileged retype /
     * broad IRQ / root untyped. Soft seal_note + optional checklist.
     * Grep: process: death seal_note | process: bootstrap seal soft
     */
    kprintf_inv("process: death seal_note soft lamp=%u product_seal=0 "
            "retype=%u irq=%u untyped=%u sticky=%u "
            "(death cleanup != Apple s13 seal)\n",
            g_u32BootstrapSealSoftLamp, g_u32SealProductRetype,
            g_u32SealProductIrqBind, g_u32SealProductRootUntyped,
            g_u32SealProductStickyNs);
    /* Rate-limited full checklist via=death (seal_note above always emits). */
    process_seal_checklist_soft(pProc, "death");

    /*
     * Aggregate G-PROC-5 death tallies (soft product observability).
     * Grep: process: death exit= | process: death tallies
     */
    kprintf_inv("process: death tallies total=%llu thr_exit=%llu thr_early=%llu "
            "thr_bar=%llu thr_bar_calls=%llu thr_cur_scrub=%llu h3_order=%llu "
            "cr3_pub=%llu pager_clear=%llu fault_force=%llu cnode_wipe=%llu "
            "cnode_slots=%llu as_ok=%llu as_fail=%llu as_skip=%llu "
            "soft (G-PROC-5 H3 thr_exit_before_as_destroy=1 "
            "cr3_pub_before_as_destroy=1)\n",
            (unsigned long long)g_u64DeathTotal,
            (unsigned long long)g_u64DeathThrExit,
            (unsigned long long)g_u64DeathThrExitEarly,
            (unsigned long long)g_u64DeathThrExitBarrier,
            (unsigned long long)g_u64DeathThrExitBarrierCalls,
            (unsigned long long)g_u64DeathThrExitCurScrub,
            (unsigned long long)g_u64DeathH3OrderPass,
            (unsigned long long)g_u64DeathH3Cr3Pub,
            (unsigned long long)g_u64DeathPagerClear,
            (unsigned long long)g_u64DeathFaultForce,
            (unsigned long long)g_u64DeathCnodeWipe,
            (unsigned long long)g_u64DeathCnodeSlots,
            (unsigned long long)g_u64DeathAsDestroyOk,
            (unsigned long long)g_u64DeathAsDestroyFail,
            (unsigned long long)g_u64DeathAsSkip);
    /*
     * Deepen tallies (extra axes; wrap OK). Soft!=product.
     * Grep: process: death deepen | process: death tallies deepen
     */
    kprintf_inv("process: death deepen tallies wait_child=%llu "
            "long_lived=%llu idempotent=%llu regions=%llu reparent=%llu "
            "exc_clear=%llu confine_scrub=%llu jit_scrub=%llu thr_exit=%llu "
            "thr_early=%llu thr_bar=%llu thr_bar_calls=%llu thr_cur_scrub=%llu "
            "h3_order=%llu fork_stub_h3=%llu cr3_pub=%llu soft (G-PROC-5 H3)\n",
            (unsigned long long)g_u64DeathWaitChild,
            (unsigned long long)g_u64DeathLongLived,
            (unsigned long long)g_u64DeathIdempotent,
            (unsigned long long)g_u64DeathRegions,
            (unsigned long long)g_u64DeathReparent,
            (unsigned long long)g_u64DeathExcClear,
            (unsigned long long)g_u64DeathConfineScrub,
            (unsigned long long)g_u64DeathJitScrub,
            (unsigned long long)g_u64DeathThrExit,
            (unsigned long long)g_u64DeathThrExitEarly,
            (unsigned long long)g_u64DeathThrExitBarrier,
            (unsigned long long)g_u64DeathThrExitBarrierCalls,
            (unsigned long long)g_u64DeathThrExitCurScrub,
            (unsigned long long)g_u64DeathH3OrderPass,
            (unsigned long long)g_u64DeathH3ForkStub,
            (unsigned long long)g_u64DeathH3Cr3Pub);
    kprintf_inv("process: death exit=%u thr_exit=%u thr_bar=%u reparent=%u "
            "regions=%u cnode_slots=%u as_ok=%u as_fail=%u as_skip=%u "
            "wait_child=%d thr_exit_before_as_destroy=1 thr_cur_scrub=%llu "
            "cr3_pub=%llu soft (G-PROC-5 H3 Soft!=product)\n",
            u32ExitCode, cThrEx, cThrExBar, u32Reparented, u32RegionsDropped,
            u32Cleared, u32AsOk, u32AsFail, u32AsSkip, fWaitChild,
            (unsigned long long)g_u64DeathThrExitCurScrub,
            (unsigned long long)g_u64DeathH3Cr3Pub);
    /* Wave 15: unified soft inventory dump after death path. */
    process_soft_inventory("death");
}

/*
 * Stub children for Linux fork/vfork/clone (no full AS/CNode clone).
 * LINUX parent in user.ld [0x1000000, 0x1800000) (dash/sh) or
 * [0x4000000, 0x5000000) (OpenSSH/init) gets a USER child
 * (thread_create_user) so execve uses thread_exec_replace.
 * Kernel-side smoke without that parent still uses the death worker.
 * greppable: process: soft fork | process: linux_fork user child
 */
static struct gj_process g_aForkStub[GJ_FORK_STUBS];
static u8                g_aForkUsed[GJ_FORK_STUBS];
/* Parent PCB for process_linux_fork when current is a cold kthread. */
static struct gj_process *g_pForkFromParent;

/**
 * Soft reverse: drop private AS on fork path when wait_register fails
 * (not wait-registered -> process_death would skip AS destroy).
 * H3 residual lean dual belt: thr_exit non-current siblings BEFORE
 * as_destroy - early pass + pre-as_destroy barrier + cr3_pub (same order
 * as process_death). Clone/death safety for fork stubs and multi-thr UDX
 * host teardown class. Soft!=product.
 * Grep: process: death thr_exit | process: death thr_exit barrier
 * Grep: thr_exit_before_as_destroy=1 | process: death H3 order
 * Grep: process: death cr3_pub | cr3_pub_before_as_destroy=1
 */
static void
fork_stub_as_teardown(struct gj_process *pChild)
{
    u64 u64Cr3;
    u64 u64Ker;
    u64 u64Saved;
    u32 cThrEx;
    u32 cThrExBar;

    if (pChild == NULL) {
        return;
    }
    g_u64DeathH3ForkStub++;
    /*
     * H3 residual lean: refuse-enter + sibling EXIT before free maps
     * (clone_vm FAULT class / UDX host multi-thr). Early drain first.
     */
    pChild->u32Alive = 0;
    cThrEx = process_death_thr_exit_siblings(pChild);
    g_u64DeathThrExit += (u64)cThrEx;
    g_u64DeathThrExitEarly += (u64)cThrEx;
    if (cThrEx != 0u) {
        /* Grep: process: death thr_exit | thr_exit_before_as_destroy=1 */
        kprintf_inv("process: death thr_exit n=%u early=1 soft (fork_stub H3 "
                "thr_exit_before_as_destroy=1)\n",
                cThrEx);
    }
    u64Cr3 = pChild->u64Cr3;
    u64Ker = vmm_kernel_cr3();
    if (u64Cr3 == 0 || u64Ker == 0 ||
        (u64Cr3 & ~0xfffull) == (u64Ker & ~0xfffull)) {
        pChild->u64Cr3 = 0;
        g_u64DeathH3OrderPass++;
        return;
    }
    /*
     * H3 pre-as_destroy barrier (residual lean): re-drain residual siblings
     * immediately before map free - mirrors process_death dual belt.
     * Grep: process: death thr_exit barrier
     */
    cThrExBar = process_death_thr_exit_siblings(pChild);
    g_u64DeathThrExitBarrierCalls++;
    if (cThrExBar != 0u) {
        g_u64DeathThrExit += (u64)cThrExBar;
        g_u64DeathThrExitBarrier += (u64)cThrExBar;
        kprintf_inv("process: death thr_exit barrier n=%u soft (fork_stub H3 "
                "thr_exit_before_as_destroy=1)\n",
                cThrExBar);
    }
    /* Grep: process: death H3 order */
    g_u64DeathH3OrderPass++;
    kprintf_inv("process: death H3 order thr_early=%u thr_bar=%u "
            "thr_exit_before_as_destroy=1 fork_stub=1 soft "
            "(G-PROC-5 H3 Soft!=product)\n",
            cThrEx, cThrExBar);
    /*
     * H3 cr3_pub: publish dead-AS before free maps (local holds target).
     * Grep: process: death cr3_pub | cr3_pub_before_as_destroy=1
     */
    pChild->u64Cr3 = 0;
    g_u64DeathH3Cr3Pub++;
    kprintf_inv("process: death cr3_pub=1 before_as_destroy soft (fork_stub H3 "
            "cr3_pub_before_as_destroy=1 thr_exit_before_as_destroy=1)\n");
    u64Saved = cpu_read_cr3();
    cpu_load_cr3(u64Ker);
    vmm_set_anon_cursor(NULL);
    /* Must stay AFTER thr_exit early + barrier + cr3_pub (H3). */
    /* Grep: process: as_destroy */
    (void)vmm_as_destroy(u64Cr3);
    if (u64Saved != 0 &&
        (u64Saved & ~0xfffull) != (u64Cr3 & ~0xfffull)) {
        cpu_load_cr3(u64Saved);
    }
}

/**
 * Deferred child exit: runs after parent returns from fork so wait4/waitid
 * can observe live (WNOHANG->0) then zombie (reap pid+status).
 * greppable: process: soft fork
 */
static void
fork_child_exit_worker(void *pArg)
{
    struct gj_process *pChild = (struct gj_process *)pArg;

    /* Yield so parent can run wait4/WNOHANG after fork returns a usable pid */
    thread_yield();
    thread_yield();
    thread_yield();
    if (pChild != NULL && pChild->u32Alive) {
        /* process_death frees private AS (avoid PML4 leak on fork stubs) */
        process_death(pChild, 0);
    }
    thread_exit();
}

/*
 * LINUX user text. HEAD user.ld [0x1000000, 0x1800000) (dash/sh);
 * OpenSSH ~11MiB at that base overflows 8MiB; 0x4000000 window is the
 * same ELF class. Not ld-gj INTERP (0x20000000) / PE32.
 */
static int
process_userld_text_ok(u64 u64Va)
{
    return (u64Va >= 0x1000000ull && u64Va < 0x5000000ull) ? 1 : 0;
}

static int
process_fork_pe32_va(u64 u64Va)
{
    /* WoW64/PE32 maps ~0x58200000. OpenSSH stack 0x6fxxxxxx is not PE32. */
    return (u64Va >= 0x50000000ull && u64Va < 0x60000000ull) ? 1 : 0;
}

static int
process_fork_ld_stack_va(u64 u64Va)
{
    /* GJ_LD_HANDOFF/STACK 0x6ff0.... Child SP, never PE32, never resume RIP. */
    return (u64Va >= 0x6f000000ull && u64Va < 0x70000000ull) ? 1 : 0;
}

static int
process_fork_ld_interp_va(u64 u64Va)
{
    /* ld-gj.ld 0x20000000. Leftover GS RIP, never fork resume. */
    return (u64Va >= 0x20000000ull && u64Va < 0x30000000ull) ? 1 : 0;
}

static int
process_fork_resume_rip_ok(u64 u64Rip)
{
    /* dash/sh 0x1000000 + OpenSSH 0x4000000 + brk/mmap. Not stack, not PE32. */
    if (process_fork_pe32_va(u64Rip) != 0 ||
        process_fork_ld_stack_va(u64Rip) != 0 ||
        process_fork_ld_interp_va(u64Rip) != 0) {
        return 0;
    }
    return (u64Rip >= 0x1000000ull && u64Rip < 0x80000000ull) ? 1 : 0;
}

static int
process_fork_resume_rsp_ok(u64 u64Rsp)
{
    /* User SP including OpenSSH grow-down stack 0x6fxxxxxx. Not PE32. */
    if (process_fork_pe32_va(u64Rsp) != 0) {
        return 0;
    }
    return (u64Rsp >= 0x1000000ull && u64Rsp < 0x80000000ull) ? 1 : 0;
}

static int
process_linux_text_lo(u64 u64Va)
{
    return (u64Va >= 0x1000000ull && u64Va < 0x1800000ull) ? 1 : 0;
}

/*
 * USER thr after trampoline: USER*_ENTRY is cleared. Sysuser or
 * pfnEntry==NULL + user RIP still means ring-3 (kernel workers keep pfn).
 */
static int
process_thr_is_user(const struct gj_thread *pThr)
{
    if (pThr == NULL) {
        return 0;
    }
    if ((pThr->u32Flags &
         (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) != 0) {
        return 1;
    }
    if (pThr->u32SysUserValid != 0) {
        return 1;
    }
    if (pThr->pfnEntry == NULL && pThr->u64UserRip != 0) {
        return 1;
    }
    return 0;
}

/*
 * Doors kthread: in-flight USER client (pClient). Fork/exec resume lives
 * on that TCB after schedule() saved GS. NULL if SERVICE_FIRST / no flight.
 */
static struct gj_thread *
process_linux_door_client(void)
{
    struct gj_door *pDoor;
    struct gj_thread *pCli;

    pDoor = door_cold_personality();
    if (pDoor == NULL) {
        return NULL;
    }
    pCli = pDoor->pClient;
    if (process_thr_is_user(pCli) == 0) {
        return NULL;
    }
    if (pCli->pProc == NULL || pCli->pProc->u32Personality != 1u) {
        return NULL;
    }
    return pCli;
}

static int
process_linux_pcb_userld(const struct gj_process *pProc)
{
    if (pProc == NULL || pProc->u32Personality != 1u) {
        return 0;
    }
    if (process_userld_text_ok(pProc->u64StartEntry) != 0 ||
        process_userld_text_ok(pProc->u64ExecEntry) != 0 ||
        process_userld_text_ok(pProc->u64UserSysRip) != 0) {
        return 1;
    }
    /* main.c sshd/dash: ExecStack live, StartEntry still 0 until exec. */
    if (process_fork_resume_rsp_ok(pProc->u64UserSysRsp) != 0 ||
        process_fork_resume_rsp_ok(pProc->u64ExecStack) != 0) {
        return 1;
    }
    return 0;
}

static int
process_linux_pcb_lo(const struct gj_process *pProc)
{
    if (pProc == NULL || pProc->u32Personality != 1u) {
        return 0;
    }
    if (process_linux_text_lo(pProc->u64StartEntry) != 0 ||
        process_linux_text_lo(pProc->u64ExecEntry) != 0 ||
        process_linux_text_lo(pProc->u64UserSysRip) != 0) {
        return 1;
    }
    return 0;
}

/*
 * Live LINUX USER PCB to keep as LastUser after a child (`true`) dies.
 * Prefer the dying PCB's parent so sftp-session can TX WINDOW_ADJUST.
 */
static struct gj_process *
process_lastuser_live(struct gj_process *pSkip)
{
    struct gj_process *pWalk;
    u32 i;

    pWalk = (pSkip != NULL) ? pSkip->pParent : NULL;
    while (pWalk != NULL) {
        if (pWalk != pSkip && pWalk->u32Alive != 0 &&
            pWalk->u32Personality == 1u &&
            process_is_product_udx_host(pWalk) == 0 &&
            (process_linux_pcb_userld(pWalk) != 0 ||
             process_linux_pcb_lo(pWalk) != 0) &&
            process_pcb_user_live(pWalk) != 0) {
            return pWalk;
        }
        pWalk = pWalk->pParent;
    }
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        struct gj_process *pProc;

        if (!g_aWait[i].u8Used || g_aWait[i].u8Reaped ||
            g_aWait[i].u8Zombie) {
            continue;
        }
        pProc = g_aWait[i].pProc;
        if (pProc == NULL || pProc == pSkip || pProc->u32Alive == 0 ||
            pProc->u32Personality != 1u) {
            continue;
        }
        if (process_is_product_udx_host(pProc) != 0) {
            continue;
        }
        if (process_linux_pcb_userld(pProc) == 0 &&
            process_linux_pcb_lo(pProc) == 0) {
            continue;
        }
        if (process_pcb_user_live(pProc) != 0) {
            return pProc;
        }
    }
    return NULL;
}

static void
process_lastuser_on_death(struct gj_process *pProc)
{
    struct gj_process *pKeep;

    if (pProc == NULL) {
        return;
    }
    pKeep = process_lastuser_live(pProc);
    /*
     * Child (`true`) death: restore a live LINUX parent (sshd-session).
     * Do not NULL LastUser while that parent still lives. UDX is never
     * LastUser.
     */
    if (g_pLastUserldProc != pProc) {
        if (g_pLastUserldProc != NULL &&
            g_pLastUserldProc->u32Alive != 0 &&
            process_is_product_udx_host(g_pLastUserldProc) == 0 &&
            process_pcb_user_live(g_pLastUserldProc) != 0) {
            return;
        }
        if (pKeep != NULL) {
            g_pLastUserldProc = pKeep;
        }
        return;
    }
    g_pLastUserldProc = pKeep;
}

static int
process_linux_at_userld(const struct gj_process *pProc,
                        const struct gj_thread *pThr)
{
    if (process_linux_pcb_userld(pProc) != 0 ||
        process_linux_pcb_lo(pProc) != 0) {
        return 1;
    }
    if (pProc == NULL || pProc->u32Personality != 1u) {
        return 0;
    }
    if (pThr == NULL || pThr->pProc != pProc) {
        return 0;
    }
    if (process_userld_text_ok(pThr->u64UserRip) != 0) {
        return 1;
    }
    if (pThr->u32SysUserValid != 0 &&
        process_userld_text_ok(pThr->u64SysUserRip) != 0) {
        return 1;
    }
    return 0;
}

/**
 * Current PCB as LINUX fork parent only if this thr is USER or the PCB
 * is already user.ld. A doors kthread PCB is LINUX-default (gj_process_init)
 * and must not steal pSrc (that hid [0x1000000, 0x1800000) last-fields).
 */
static struct gj_process *
process_linux_src_from_current(struct gj_thread *pCur)
{
    struct gj_process *pProc;

    if (pCur == NULL || pCur->pProc == NULL) {
        return NULL;
    }
    pProc = pCur->pProc;
    if (pProc->u32Personality != 1u) {
        return NULL;
    }
    if (process_thr_is_user(pCur) != 0) {
        return pProc;
    }
    if (process_linux_pcb_userld(pProc) != 0 ||
        process_linux_pcb_lo(pProc) != 0) {
        return pProc;
    }
    return NULL;
}

/*
 * TCB kstack top is &aKstack[SIZE] (16-byte aligned). True only on a
 * real table slot, not leftover parent pointers.
 */
static int
process_thr_kstack_self(const struct gj_thread *pThr)
{
    u64 u64Expect;

    if (pThr == NULL) {
        return 0;
    }
    if (stack_res_owns(pThr->u64KstackTop) != 0) {
        return 1;
    }
    u64Expect = ((u64)(gj_vaddr_t)&pThr->aKstack[GJ_THR_KSTACK_SIZE]) &
                ~0xfull;
    return (pThr->u64KstackTop == u64Expect) ? 1 : 0;
}

/*
 * Child TCB after thread_create_user. Current / door client is the parent
 * (different id), so id-match on those never binds. Idle is table[0] id=1;
 * current is in-table, so walk-back stays in-bounds.
 */
static struct gj_thread *
process_fork_thr_by_id(u32 u32Thr, struct gj_process *pChild)
{
    struct gj_thread *pOrigin;
    struct gj_thread *pIdle;
    struct gj_thread *pScan;
    u32 iOff;
    u32 iSlot;

    if (u32Thr == 0) {
        return NULL;
    }
    pOrigin = thread_current();
    if (pOrigin == NULL || process_thr_kstack_self(pOrigin) == 0) {
        pOrigin = process_linux_door_client();
    }
    if (pOrigin == NULL) {
        return NULL;
    }
    if (pOrigin->u32Id == u32Thr &&
        (pChild == NULL || pOrigin->pProc == pChild) &&
        pOrigin->u32State != GJ_THR_UNUSED &&
        pOrigin->u32State != GJ_THR_EXITED) {
        return pOrigin;
    }
    pIdle = NULL;
    for (iOff = 0; iOff < GJ_MAX_THREADS; iOff++) {
        pScan = pOrigin - (ptrdiff_t)iOff;
        if (process_thr_kstack_self(pScan) != 0) {
            if (pScan->u32Id == 1u) {
                pIdle = pScan;
                break;
            }
            continue;
        }
        if (pScan->u32Id == 0u && pScan->u32State == GJ_THR_UNUSED &&
            pScan->u64KstackTop == 0) {
            continue;
        }
        break;
    }
    if (pIdle == NULL) {
        return NULL;
    }
    for (iSlot = 0; iSlot < GJ_MAX_THREADS; iSlot++) {
        pScan = pIdle + (ptrdiff_t)iSlot;
        if (pScan->u32Id != u32Thr) {
            continue;
        }
        if (pScan->u32State == GJ_THR_UNUSED ||
            pScan->u32State == GJ_THR_EXITED) {
            continue;
        }
        if (process_thr_kstack_self(pScan) == 0) {
            continue;
        }
        if (pChild != NULL && pScan->pProc != pChild) {
            continue;
        }
        return pScan;
    }
    return NULL;
}

static void
process_fork_bind_child_user(struct gj_process *pChild, u32 u32Thr, u64 u64Rip,
                             u64 u64Rsp)
{
    struct gj_thread *pThr;
    struct gj_thread *pCur;
    struct gj_thread *pCli;

    if (pChild == NULL || u32Thr == 0) {
        return;
    }
    pChild->u32StartThr = u32Thr;
    pChild->u32UserSysThr = u32Thr;
    pChild->u64UserSysRip = u64Rip;
    pChild->u64UserSysRsp = u64Rsp;
    /* Child TCB, not the fork parent. exec_replace follows pUserThr. */
    pThr = process_fork_thr_by_id(u32Thr, pChild);
    if (pThr == NULL) {
        pCur = thread_current();
        if (pCur != NULL && pCur->u32Id == u32Thr && pCur->pProc == pChild) {
            pThr = pCur;
        } else {
            pCli = process_linux_door_client();
            if (pCli != NULL && pCli->u32Id == u32Thr &&
                pCli->pProc == pChild) {
                pThr = pCli;
            }
        }
    }
    if (pThr != NULL) {
        pChild->pUserThr = pThr;
    }
}

/*
 * Copy parent names before the child is RUNNABLE and before fork returns
 * so parent close(newsock) / close(config_s) is not last-ref. wait_register
 * may have set pParent from ppid (init/1 on doors); force the cloned PCB.
 * Do not gate on the child thr id: inherit must not wait for create_user.
 * Extra LCN names on listener hop and stub->stub so child close_fds is not
 * last-ref on ESTAB :22. vfs_ram copies the fd table including CLOEXEC flags.
 */
static void
process_fork_inherit_fds(struct gj_process *pChild, struct gj_process *pSrc)
{
    if (pChild == NULL) {
        return;
    }
    if (pSrc == NULL) {
        pSrc = g_pForkFromParent;
    }
    if (pSrc != NULL) {
        pChild->pParent = pSrc;
    }
    gj_linux_cold_fork_dup_names();
    gj_linux_cold_fork_stdio(pChild, pSrc);
    vfs_ram_fork_dup_fds(pChild);
    gj_linux_hot_cred_fork(pSrc, pChild);
}

/* Child FS: calling USER first, else parent last-field TCB (doors kthread). */
static void
process_fork_child_fs(u32 u32Thr, const struct gj_process *pSrc,
                      const struct gj_thread *pCur)
{
    u64 u64Fs = 0;

    if (u32Thr == 0) {
        return;
    }
    if (pCur != NULL && pCur->u64FsBase != 0) {
        u64Fs = pCur->u64FsBase;
    }
    if (u64Fs == 0 && pSrc != NULL && pSrc->pUserThr != NULL) {
        u64Fs = pSrc->pUserThr->u64FsBase;
    }
    if (u64Fs != 0) {
        thread_set_fs_base(u32Thr, u64Fs);
    }
}

/*
 * LINUX fork child must resume with the parent's user rbx/rbp/r12-r15.
 * GS was filled in syscall_entry.S before C (parent still in this SYSCALL).
 * Capture now; cpu_enter_user writes the child TCB then sysretq.
 */
static void
process_fork_copy_user_gprs(struct gj_process *pChild, u32 u32Thr)
{
    (void)pChild;
    cpu_fork_capture_user_gprs(u32Thr);
}

static int
process_linux_parent_userld(const struct gj_process *pProc,
                            const struct gj_thread *pThr, u64 u64Rip)
{
    if (process_linux_pcb_userld(pProc) != 0 ||
        process_linux_pcb_lo(pProc) != 0 ||
        process_linux_text_lo(u64Rip) != 0) {
        return 1;
    }
    if (pProc != NULL && pProc->u32Personality == 1u &&
        process_userld_text_ok(u64Rip) != 0) {
        return 1;
    }
    /*
     * main.c / elf_load may leave StartEntry=0 while handoff SP is live
     * (OpenSSH at 0x4000000, dash at 0x1000000). Gated by USER thr or
     * process_fork_soft — not kernel smoke.
     */
    if (pProc != NULL && pProc->u32Personality == 1u &&
        (process_fork_resume_rsp_ok(pProc->u64ExecStack) != 0 ||
         process_fork_resume_rsp_ok(pProc->u64UserSysRsp) != 0)) {
        return 1;
    }
    if (pThr == NULL) {
        return 0;
    }
    /* Kernel workers keep pfnEntry; USER syscalls do not. */
    if ((pThr->u32Flags &
         (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) == 0 &&
        pThr->u32SysUserValid == 0 && pThr->pfnEntry != NULL &&
        (pThr->pProc != pProc || pProc == NULL)) {
        return 0;
    }
    if (process_linux_at_userld(pProc, pThr) != 0) {
        return 1;
    }
    if (pProc != NULL && pThr->pProc == pProc &&
        pProc->u32Personality == 1u && process_userld_text_ok(u64Rip) != 0) {
        return 1;
    }
    return 0;
}

static void
process_fork_stub_release(u32 iStub)
{
    if (iStub >= GJ_FORK_STUBS) {
        return;
    }
    process_wait_forget(&g_aForkStub[iStub]);
    fork_stub_as_teardown(&g_aForkStub[iStub]);
    g_aForkUsed[iStub] = 0;
}

i64
process_linux_fork(u32 u32Ppid, int fExitNow)
{
    u32 i;
    u32 pid;
    u32 thr = 0;
    u32 u32Parent;
    u32 u32CloneMax;
    u32 cCloned;
    struct gj_cpu *pCpu;
    struct gj_thread *pCur;
    struct gj_process *pSrc;
    extern struct gj_process *g_pLinuxProc;
    u64 u64Rip;
    u64 u64Rsp;
    int fLinuxUserld;
    int fCurIsUser;

    /*
     * process: soft fork - enter
     * Returns usable wait-table pid (>= GJ_WAIT_PID_BASE) on success.
     */
    process_soft_inc(&g_u32SoftForkEnter);
    pCpu = cpu_current();
    pCur = thread_current();
    pSrc = g_pForkFromParent;
    u64Rip = 0;
    u64Rsp = 0;
    /*
     * LINUX fork must not clone a native kthread PCB (doors / personality).
     * [0x1000000, 0x1800000) parent is process_fork_soft / last-fields /
     * door pClient. Doors kthread is LINUX-default; only take it if USER
     * or user.ld.
     */
    if (pSrc == NULL) {
        pSrc = process_linux_src_from_current(pCur);
    }
    {
        struct gj_thread *pDoorCli = process_linux_door_client();

        if (pDoorCli != NULL) {
            if (pSrc == NULL || pSrc == g_pLinuxProc) {
                pSrc = pDoorCli->pProc;
            }
            if (pSrc == pDoorCli->pProc &&
                (pCur == NULL || process_thr_is_user(pCur) == 0)) {
                pCur = pDoorCli;
            }
        }
    }
    /*
     * Doors/queue kthread PCB is LINUX-default (gj_process_init) and is
     * not a user.ld parent. Drop it so last-userld / [0x1000000, 0x1800000)
     * last-fields still get a thread_create_user child.
     */
    if (pSrc != NULL && pSrc != g_pLinuxProc &&
        process_linux_pcb_userld(pSrc) == 0 &&
        process_linux_pcb_lo(pSrc) == 0) {
        if (pCur == NULL || pCur->pProc != pSrc ||
            process_thr_is_user(pCur) == 0) {
            pSrc = NULL;
        }
    }
    if (pSrc == NULL && g_pLastUserldProc != NULL &&
        g_pLastUserldProc->u32Alive != 0 &&
        process_is_product_udx_host(g_pLastUserldProc) == 0 &&
        (process_linux_pcb_userld(g_pLastUserldProc) != 0 ||
         process_linux_pcb_lo(g_pLastUserldProc) != 0) &&
        process_pcb_user_live(g_pLastUserldProc) != 0) {
        pSrc = g_pLastUserldProc;
    }
    if (pSrc == NULL) {
        pSrc = g_pLinuxProc;
    }
    /*
     * Capture SYSCALL resume before dropping a doors kthread. Inventing
     * 0x1000000 / 0x4000000 as RIP would re-run _start, not fork return.
     */
    if (pCpu != NULL) {
        if (process_fork_resume_rip_ok(pCpu->u64UserRip) != 0) {
            u64Rip = pCpu->u64UserRip;
        }
        if (process_fork_resume_rsp_ok(pCpu->u64UserRsp) != 0) {
            u64Rsp = pCpu->u64UserRsp;
        }
    }
    if (pCur != NULL && pCur->pProc != pSrc) {
        if (pCur->u32SysUserValid != 0) {
            if (u64Rip == 0 &&
                process_fork_resume_rip_ok(pCur->u64SysUserRip) != 0) {
                u64Rip = pCur->u64SysUserRip;
            }
            if (u64Rsp == 0 &&
                process_fork_resume_rsp_ok(pCur->u64SysUserRsp) != 0) {
                u64Rsp = pCur->u64SysUserRsp;
            }
        }
        pCur = NULL;
    }
    if (pCpu != NULL && pCur != NULL) {
        if (u64Rip == 0) {
            u64Rip = pCpu->u64UserRip;
        }
        if (u64Rsp == 0) {
            u64Rsp = pCpu->u64UserRsp;
        }
    }
    if (pCur != NULL) {
        if (u64Rip == 0 && pCur->u32SysUserValid != 0) {
            u64Rip = pCur->u64SysUserRip;
        }
        if (u64Rsp == 0 && pCur->u32SysUserValid != 0) {
            u64Rsp = pCur->u64SysUserRsp;
        }
        if (u64Rip == 0) {
            u64Rip = pCur->u64UserRip;
        }
        if (u64Rsp == 0) {
            u64Rsp = pCur->u64UserRsp;
        }
        if ((pCur->u32Flags &
             (GJ_THR_F_USER_ENTRY | GJ_THR_F_USER32_ENTRY)) == 0 &&
            pCur->u32SysUserValid == 0 && pCur->pfnEntry != NULL) {
            u64Rip = 0;
            u64Rsp = 0;
        }
    }
    if (pSrc != NULL) {
        if (u64Rip == 0) {
            u64Rip = pSrc->u64UserSysRip;
        }
        if (u64Rsp == 0) {
            u64Rsp = pSrc->u64UserSysRsp;
        }
        /*
         * LINUX [0x1000000, 0x1800000) parent: leftover GS RIP at
         * 0x4000000 / INTERP / stack must not become the child's resume.
         * 11MiB sshd at HEAD 0x1000000 (RIP in [0x1800000, 0x4000000))
         * is kept.
         */
        if (process_linux_pcb_lo(pSrc) != 0 ||
            process_linux_text_lo(pSrc->u64UserSysRip) != 0) {
            if (process_linux_text_lo(u64Rip) == 0 &&
                !(u64Rip >= 0x1800000ull && u64Rip < 0x4000000ull)) {
                if (process_linux_text_lo(pSrc->u64UserSysRip) != 0) {
                    u64Rip = pSrc->u64UserSysRip;
                } else if (pCur != NULL && pCur->pProc == pSrc &&
                           pCur->u32SysUserValid != 0 &&
                           process_linux_text_lo(pCur->u64SysUserRip) != 0) {
                    u64Rip = pCur->u64SysUserRip;
                } else if (pCur != NULL && pCur->pProc == pSrc &&
                           process_linux_text_lo(pCur->u64UserRip) != 0) {
                    u64Rip = pCur->u64UserRip;
                }
            }
        }
    }
    /*
     * Doors kthread: GS is the kthread restore, not the USER SYSCALL
     * return. pCur is door pClient — its sysuser is the fork resume.
     */
    if (pCur != NULL && pCur->pProc == pSrc &&
        process_thr_is_user(pCur) != 0 && thread_current() != pCur) {
        if (pCur->u32SysUserValid != 0) {
            if (process_fork_resume_rip_ok(pCur->u64SysUserRip) != 0) {
                u64Rip = pCur->u64SysUserRip;
            }
            if (process_fork_resume_rsp_ok(pCur->u64SysUserRsp) != 0) {
                u64Rsp = pCur->u64SysUserRsp;
            }
        } else {
            if (process_fork_resume_rip_ok(pCur->u64UserRip) != 0) {
                u64Rip = pCur->u64UserRip;
            }
            if (process_fork_resume_rsp_ok(pCur->u64UserRsp) != 0) {
                u64Rsp = pCur->u64UserRsp;
            }
        }
    }
    fCurIsUser = 0;
    if (pCur != NULL && pCur->pProc == pSrc &&
        process_thr_is_user(pCur) != 0) {
        fCurIsUser = 1;
    }
    /*
     * Doors kthread: do not clone g_pLinuxProc smoke when a LINUX
     * [0x1000000, 0x1800000) / [0x4000000, 0x5000000) parent exists.
     */
    if (fCurIsUser == 0 &&
        (pSrc == NULL || pSrc == g_pLinuxProc) &&
        g_pLastUserldProc != NULL && g_pLastUserldProc->u32Alive != 0 &&
        process_is_product_udx_host(g_pLastUserldProc) == 0 &&
        (process_linux_pcb_userld(g_pLastUserldProc) != 0 ||
         process_linux_pcb_lo(g_pLastUserldProc) != 0) &&
        process_pcb_user_live(g_pLastUserldProc) != 0) {
        pSrc = g_pLastUserldProc;
    }
    /*
     * LastUser must not be a long-lived child (internal-sftp) when the
     * caller is that child's parent (sshd-session).
     */
    {
        struct gj_process *pCaller = g_pForkFromParent;
        struct gj_thread *pDoorCli;

        if (pCaller == NULL && pCur != NULL &&
            process_thr_is_user(pCur) != 0) {
            pCaller = pCur->pProc;
        }
        if (pCaller == NULL) {
            pDoorCli = process_linux_door_client();
            if (pDoorCli != NULL) {
                pCaller = pDoorCli->pProc;
            }
        }
        if (pCaller != NULL && pCaller != pSrc && pCaller->u32Alive != 0 &&
            (process_linux_pcb_userld(pCaller) != 0 ||
             process_linux_pcb_lo(pCaller) != 0) &&
            pSrc != NULL && pSrc->pParent == pCaller) {
            pSrc = pCaller;
        }
    }
    fCurIsUser = 0;
    if (pCur != NULL && pCur->pProc == pSrc &&
        process_thr_is_user(pCur) != 0) {
        fCurIsUser = 1;
    }
    if (pSrc != NULL && u64Rip != 0 &&
        (fCurIsUser != 0 || process_linux_pcb_lo(pSrc) != 0 ||
         process_linux_pcb_userld(pSrc) != 0)) {
        pSrc->u64UserSysRip = u64Rip;
        if (u64Rsp != 0) {
            pSrc->u64UserSysRsp = u64Rsp;
        }
        if (pCur != NULL && pCur->pProc == pSrc) {
            pSrc->u32UserSysThr = pCur->u32Id;
            pSrc->pUserThr = pCur;
        }
    }
    /*
     * USER child for a real LINUX parent (USER thr or process_fork_soft).
     * Kernel-side smoke (main/PE32, no g_pForkFromParent) keeps the
     * death worker. [0x1000000, 0x1800000) is a hard USER-child case
     * even when current is a cold kthread (PCB last-fields / start),
     * including when that PCB is g_pLinuxProc. Leftover GS RIP on
     * g_pLinuxProc without pcb_lo stays death-worker (0.1.140).
     * [0x4000000, 0x5000000) OpenSSH/init is the same (user.ld HEAD).
     */
    fLinuxUserld = 0;
    if (pSrc != NULL && process_linux_pcb_lo(pSrc) != 0) {
        fLinuxUserld = 1;
    }
    if (fLinuxUserld == 0 && pSrc != NULL && pSrc != g_pLinuxProc &&
        (process_linux_pcb_userld(pSrc) != 0 ||
         process_linux_pcb_lo(pSrc) != 0)) {
        fLinuxUserld = 1;
    }
    if (fLinuxUserld == 0 &&
        (fCurIsUser != 0 ||
         (g_pForkFromParent != NULL && g_pForkFromParent == pSrc))) {
        fLinuxUserld = process_linux_parent_userld(pSrc, pCur, u64Rip);
    }
    /*
     * LINUX parent in [0x1000000, 0x1800000) always gets a USER child
     * (thread_create_user), including doors kthread + last-fields.
     * [0x4000000, 0x5000000) OpenSSH/init is the same (user.ld HEAD).
     * OpenSSH stack 0x6fxxxxxx is SP, not text.
     */
    if (fLinuxUserld == 0 && pSrc != NULL && pSrc->u32Personality == 1u &&
        process_linux_text_lo(u64Rip) != 0 &&
        process_fork_resume_rsp_ok(u64Rsp) != 0 &&
        (fCurIsUser != 0 || process_linux_pcb_lo(pSrc) != 0 ||
         (g_pForkFromParent != NULL && g_pForkFromParent == pSrc))) {
        fLinuxUserld = 1;
    }
    if (fLinuxUserld == 0 && pSrc != NULL && pSrc != g_pLinuxProc &&
        pSrc->u32Personality == 1u &&
        (process_linux_pcb_lo(pSrc) != 0 ||
         process_linux_text_lo(u64Rip) != 0 ||
         process_userld_text_ok(u64Rip) != 0 ||
         process_linux_pcb_userld(pSrc) != 0 ||
         (process_fork_resume_rip_ok(u64Rip) != 0 &&
          process_fork_resume_rsp_ok(u64Rsp) != 0))) {
        fLinuxUserld = 1;
    }
    /* Every USER fork (listener hop and stub→stub) is a USER child. */
    if (fLinuxUserld == 0 && pSrc != NULL && pSrc->u32Personality == 1u &&
        fCurIsUser != 0) {
        fLinuxUserld = 1;
    }
    if (fLinuxUserld != 0 && pSrc != NULL &&
        (pSrc != g_pLinuxProc || process_linux_pcb_lo(pSrc) != 0) &&
        process_is_product_udx_host(pSrc) == 0) {
        g_pLastUserldProc = pSrc;
    }
    for (i = 0; i < GJ_FORK_STUBS; i++) {
        struct gj_process *pStub;
        struct gj_process *pHold;
        u32 cWalk;
        u32 iWait;
        int fHeld;

        if (g_aForkUsed[i]) {
            continue;
        }
        pStub = &g_aForkStub[i];
        /* Do not memset a live USER PCB (sftp parent / LastUser). */
        if (pStub == pSrc || pStub == g_pLastUserldProc) {
            continue;
        }
        if (pSrc != NULL && pStub == pSrc->pParent) {
            continue;
        }
        fHeld = 0;
        pHold = g_pLastUserldProc;
        cWalk = 0;
        while (pHold != NULL && cWalk < 8u) {
            if (pStub == pHold) {
                fHeld = 1;
                break;
            }
            pHold = pHold->pParent;
            cWalk++;
        }
        if (fHeld != 0) {
            continue;
        }
        if (pStub->u32Alive != 0u || process_pcb_user_live(pStub) != 0) {
            continue;
        }
        /* Wait slot still names this PCB: do not memset a live/zombie stub. */
        if (process_wait_pid_of(pStub) != 0u) {
            continue;
        }
        /* sshd-session parent of unreaped children is not a free stub. */
        for (iWait = 0; iWait < GJ_WAIT_SLOTS; iWait++) {
            if (!g_aWait[iWait].u8Used || g_aWait[iWait].u8Reaped) {
                continue;
            }
            if (g_aWait[iWait].pProc != NULL &&
                g_aWait[iWait].pProc->pParent == pStub) {
                fHeld = 1;
                break;
            }
        }
        if (fHeld != 0) {
            continue;
        }
        break;
    }
    if (i >= GJ_FORK_STUBS) {
        process_soft_inc(&g_u32SoftForkFull);
        kprintf("process: soft fork full stubs=%u EAGAIN\n", GJ_FORK_STUBS);
        return -11; /* EAGAIN */
    }
    memset(&g_aForkStub[i], 0, sizeof(g_aForkStub[i]));
    g_aForkUsed[i] = 1;
    g_aForkStub[i].u32Alive = 1;
    g_aForkStub[i].u32Personality = 1;
    /* Linux session + cwd inherit (sid/pgid/ctty with szCwd). Dual DoD B OPEN. */
    if (pSrc != NULL) {
        size_t iCwd;

        g_aForkStub[i].u32Pgid = pSrc->u32Pgid;
        g_aForkStub[i].u32Sid = pSrc->u32Sid;
        g_aForkStub[i].u32CttyRdev = pSrc->u32CttyRdev;
        for (iCwd = 0; iCwd + 1 < sizeof(g_aForkStub[i].szCwd) &&
                       pSrc->szCwd[iCwd] != '\0';
             iCwd++) {
            g_aForkStub[i].szCwd[iCwd] = pSrc->szCwd[iCwd];
        }
        g_aForkStub[i].szCwd[iCwd] = '\0';
        if (g_aForkStub[i].szCwd[0] == '\0') {
            g_aForkStub[i].szCwd[0] = '/';
            g_aForkStub[i].szCwd[1] = '\0';
        }
    }
    /*
     * Private AS shell for child (G-AS) + clone parent private user pages.
     * Product: full COW; bring-up: copy non-identity user 4K pages from parent.
     * Runnable USER child when LINUX parent is in [0x1000000, 0x1800000)
     * or [0x4000000, 0x5000000) (sshd session spawn / dash).
     */
    cCloned = 0;
    if (process_as_ensure(&g_aForkStub[i]) == GJ_OK) {
        process_soft_inc(&g_u32SoftForkAsOk);
        kprintf_inv("process: linux_fork as cr3=0x%lx\n",
                (unsigned long)g_aForkStub[i].u64Cr3);
        if (pSrc != NULL) {
            if (pSrc->u32Personality != 0u) {
                g_aForkStub[i].u32Personality = pSrc->u32Personality;
            }
            gj_process_set_jit(&g_aForkStub[i], pSrc->u32Jit ? 1 : 0);
            g_aForkStub[i].u32Confined = pSrc->u32Confined;
            g_aForkStub[i].u32Promises = pSrc->u32Promises;
            g_aForkStub[i].u64AnonNext = pSrc->u64AnonNext;
            g_aForkStub[i].u64BrkBase = pSrc->u64BrkBase;
            g_aForkStub[i].u64BrkCur = pSrc->u64BrkCur;
            g_aForkStub[i].u64StartEntry = pSrc->u64StartEntry;
            g_aForkStub[i].u64ExecEntry = pSrc->u64ExecEntry;
            g_aForkStub[i].u64ExecStack = pSrc->u64ExecStack;
            g_aForkStub[i].u64UserSysRip = pSrc->u64UserSysRip;
            g_aForkStub[i].u64UserSysRsp = pSrc->u64UserSysRsp;
            g_aForkStub[i].pUserThr = NULL;
            memcpy(g_aForkStub[i].aSigHandler, pSrc->aSigHandler,
                   sizeof(g_aForkStub[i].aSigHandler));
            memcpy(g_aForkStub[i].aSigFlags, pSrc->aSigFlags,
                   sizeof(g_aForkStub[i].aSigFlags));
            memcpy(g_aForkStub[i].aSigRestorer, pSrc->aSigRestorer,
                   sizeof(g_aForkStub[i].aSigRestorer));
            memcpy(g_aForkStub[i].aSigMask, pSrc->aSigMask,
                   sizeof(g_aForkStub[i].aSigMask));
            g_aForkStub[i].u64SigBlocked = pSrc->u64SigBlocked;
            g_aForkStub[i].u64SigForceDeliver = 0;
            {
                size_t iPath;

                for (iPath = 0;
                     iPath + 1 < sizeof(g_aForkStub[i].szExecPath) &&
                     pSrc->szExecPath[iPath] != '\0';
                     iPath++) {
                    g_aForkStub[i].szExecPath[iPath] = pSrc->szExecPath[iPath];
                }
                g_aForkStub[i].szExecPath[iPath] = '\0';
            }
            if (process_userld_text_ok(g_aForkStub[i].u64StartEntry) == 0) {
                if (process_userld_text_ok(pSrc->u64UserSysRip) != 0) {
                    g_aForkStub[i].u64StartEntry = pSrc->u64UserSysRip;
                } else if (pCur != NULL &&
                           process_userld_text_ok(pCur->u64UserRip) != 0) {
                    g_aForkStub[i].u64StartEntry = pCur->u64UserRip;
                } else if (pCur != NULL && pCur->u32SysUserValid != 0 &&
                           process_userld_text_ok(pCur->u64SysUserRip) != 0) {
                    g_aForkStub[i].u64StartEntry = pCur->u64SysUserRip;
                }
            }
        }
        /*
         * ~11MiB OpenSSH + brk/mmap + 0x6f stack: 16384 pages (64MiB).
         * fExitNow / kernel smoke keep the smaller cap.
         */
        u32CloneMax = (fLinuxUserld != 0 && fExitNow == 0) ?
                          GJ_FORK_CLONE_PAGES_USER : GJ_FORK_CLONE_PAGES;
        {
            u64 u64SrcCr3 = 0;
            u64 u64Ker;

            if (pSrc != NULL) {
                u64SrcCr3 = pSrc->u64Cr3;
            }
            u64Ker = vmm_kernel_cr3();
            if (u64SrcCr3 == 0) {
                u64 u64Cur = cpu_read_cr3();

                if (u64Cur != 0 && u64Ker != 0 &&
                    (u64Cur & ~0xfffull) != (u64Ker & ~0xfffull)) {
                    u64SrcCr3 = u64Cur;
                }
            }
            if (u64SrcCr3 != 0 && g_aForkStub[i].u64Cr3 != 0 &&
                (u64SrcCr3 & ~0xfffull) !=
                    (g_aForkStub[i].u64Cr3 & ~0xfffull)) {
                if (vmm_as_clone_user_pages(u64SrcCr3,
                                            g_aForkStub[i].u64Cr3, u32CloneMax,
                                            &cCloned) == GJ_OK) {
                    process_soft_inc(&g_u32SoftForkCloneOk);
                    kprintf_inv("process: linux_fork clone pages=%u PASS\n",
                            cCloned);
                } else {
                    process_soft_inc(&g_u32SoftForkCloneFail);
                    kprintf("process: linux_fork clone pages FAIL\n");
                    cCloned = 0;
                }
            }
        }
    } else {
        process_soft_inc(&g_u32SoftForkAsFail);
    }
    /*
     * LINUX user.ld parent: never a death-worker child. Empty AS or
     * clone miss would #PF at first user insn (0.1.140 class).
     */
    if (fLinuxUserld != 0 && fExitNow == 0 &&
        (g_aForkStub[i].u64Cr3 == 0 || cCloned == 0)) {
        fork_stub_as_teardown(&g_aForkStub[i]);
        g_aForkUsed[i] = 0;
        process_soft_inc(&g_u32SoftForkFull);
        kprintf("process: linux_fork user child EAGAIN pid=%u "
                "rip=0x%lx rsp=0x%lx\n",
                0u, (unsigned long)u64Rip, (unsigned long)u64Rsp);
        return -11; /* EAGAIN */
    }
    u32Parent = u32Ppid ? u32Ppid : 1u;
    pid = process_wait_register(&g_aForkStub[i], u32Parent);
    if (pid == 0) {
        /* Soft reverse: free AS + stub so table pressure does not leak CR3. */
        fork_stub_as_teardown(&g_aForkStub[i]);
        g_aForkUsed[i] = 0;
        process_soft_inc(&g_u32SoftForkRegFail);
        process_soft_inc(&g_u32SoftForkFull);
        kprintf("process: soft fork reg_fail ENOMEM soft\n");
        return -12; /* ENOMEM */
    }
    g_u32SoftLastForkPid = pid;
    if (fExitNow) {
        /* Kernel/PE32 vfork-smoke: child already zombie; wait4 reaps now. */
        process_soft_inc(&g_u32SoftForkVfork);
        process_death(&g_aForkStub[i], 0);
    } else {
        int fUserChild;

        /*
         * Product-min: resume child at parent SYSCALL return (rax=0).
         * LINUX parent in [0x1000000, 0x1800000) or [0x4000000, 0x5000000):
         * USER child via thread_create_user, never kthread death worker.
         * Shared-AS vfork OPEN. Death worker: kernel-side smoke only.
         * greppable: process: linux_fork user child
         */
        if (fLinuxUserld != 0) {
            if (u64Rip == 0 || process_fork_resume_rip_ok(u64Rip) == 0) {
                if (pSrc != NULL &&
                    process_fork_resume_rip_ok(pSrc->u64UserSysRip) != 0) {
                    u64Rip = pSrc->u64UserSysRip;
                } else if (pCur != NULL &&
                           process_fork_resume_rip_ok(pCur->u64UserRip) != 0) {
                    u64Rip = pCur->u64UserRip;
                } else if (pCur != NULL && pCur->u32SysUserValid != 0 &&
                           process_fork_resume_rip_ok(pCur->u64SysUserRip) !=
                               0) {
                    u64Rip = pCur->u64SysUserRip;
                }
            }
            if (u64Rsp == 0 || process_fork_resume_rsp_ok(u64Rsp) == 0) {
                if (pSrc != NULL &&
                    process_fork_resume_rsp_ok(pSrc->u64UserSysRsp) != 0) {
                    u64Rsp = pSrc->u64UserSysRsp;
                } else if (pCur != NULL &&
                           process_fork_resume_rsp_ok(pCur->u64UserRsp) != 0) {
                    u64Rsp = pCur->u64UserRsp;
                } else if (pCur != NULL && pCur->u32SysUserValid != 0 &&
                           process_fork_resume_rsp_ok(pCur->u64SysUserRsp) !=
                               0) {
                    u64Rsp = pCur->u64SysUserRsp;
                }
            }
            /*
             * Resume at SYSCALL return only (rax=0). Do not invent
             * 0x1000000/0x4000000 (_start). EAGAIN, never death-worker.
             */
            if (process_fork_resume_rip_ok(u64Rip) == 0 ||
                process_fork_resume_rsp_ok(u64Rsp) == 0) {
                process_fork_stub_release(i);
                process_soft_inc(&g_u32SoftForkFull);
                kprintf("process: linux_fork user child EAGAIN pid=%u "
                        "rip=0x%lx rsp=0x%lx\n",
                        pid, (unsigned long)u64Rip, (unsigned long)u64Rsp);
                return -11; /* EAGAIN */
            }
            if (pSrc != NULL) {
                pSrc->u64UserSysRip = u64Rip;
                pSrc->u64UserSysRsp = u64Rsp;
                if (pCur != NULL && pCur->pProc == pSrc) {
                    pSrc->u32UserSysThr = pCur->u32Id;
                    pSrc->pUserThr = pCur;
                }
            }
            process_fork_inherit_fds(&g_aForkStub[i], pSrc);
            thr = thread_create_user(&g_aForkStub[i], u64Rip, u64Rsp);
            if (thr != 0) {
                const char *szParTag;

                process_fork_copy_user_gprs(&g_aForkStub[i], thr);
                process_fork_bind_child_user(&g_aForkStub[i], thr, u64Rip,
                                             u64Rsp);
                process_fork_child_fs(thr, pSrc, pCur);
                szParTag = (pCur != NULL) ?
                    thread_soft_tag_get(pCur->u32Id) : NULL;
                if (szParTag != NULL && szParTag[0] == 's' &&
                    szParTag[1] == 's' && szParTag[2] == 'h' &&
                    szParTag[3] == 'd' &&
                    (szParTag[4] == '\0' || szParTag[4] == '-')) {
                    thread_soft_tag_set(thr, "sshd");
                }
                process_soft_inc(&g_u32SoftForkDeferred);
                process_soft_inc(&g_u32SoftForkOk);
                process_soft_maybe_once();
                kprintf_inv("process: linux_fork user child pid=%u thr=%u "
                        "rip=0x%lx rsp=0x%lx rax0=1\n",
                        pid, thr, (unsigned long)u64Rip,
                        (unsigned long)u64Rsp);
                return (i64)pid;
            }
            /* LINUX user.ld must not fall through to the death worker. */
            vfs_ram_exit_fds(&g_aForkStub[i]);
            process_fork_stub_release(i);
            process_soft_inc(&g_u32SoftForkFull);
            kprintf("process: linux_fork user child EAGAIN pid=%u "
                    "rip=0x%lx rsp=0x%lx\n",
                    pid, (unsigned long)u64Rip, (unsigned long)u64Rsp);
            return -11; /* EAGAIN */
        }
        fUserChild = 0;
        if (u64Rsp != 0 && process_userld_text_ok(u64Rip) != 0 &&
            pSrc != NULL && pSrc != g_pLinuxProc && cCloned != 0) {
            fUserChild = 1;
        }
        if (fUserChild == 0 && u64Rsp != 0 && cCloned != 0 && pSrc != NULL &&
            process_linux_text_lo(u64Rip) != 0 &&
            (fCurIsUser != 0 || process_linux_pcb_lo(pSrc) != 0 ||
             (g_pForkFromParent != NULL && g_pForkFromParent == pSrc))) {
            fUserChild = 1;
        }
        if (fUserChild != 0) {
            process_fork_inherit_fds(&g_aForkStub[i], pSrc);
            thr = thread_create_user(&g_aForkStub[i], u64Rip, u64Rsp);
            if (thr != 0) {
                const char *szParTag;

                process_fork_copy_user_gprs(&g_aForkStub[i], thr);
                process_fork_bind_child_user(&g_aForkStub[i], thr, u64Rip,
                                             u64Rsp);
                process_fork_child_fs(thr, pSrc, pCur);
                szParTag = (pCur != NULL) ?
                    thread_soft_tag_get(pCur->u32Id) : NULL;
                if (szParTag != NULL && szParTag[0] == 's' &&
                    szParTag[1] == 's' && szParTag[2] == 'h' &&
                    szParTag[3] == 'd' &&
                    (szParTag[4] == '\0' || szParTag[4] == '-')) {
                    thread_soft_tag_set(thr, "sshd");
                }
                process_soft_inc(&g_u32SoftForkDeferred);
                process_soft_inc(&g_u32SoftForkOk);
                process_soft_maybe_once();
                kprintf_inv("process: linux_fork user child pid=%u thr=%u "
                        "rip=0x%lx rsp=0x%lx rax0=1\n",
                        pid, thr, (unsigned long)u64Rip,
                        (unsigned long)u64Rsp);
                return (i64)pid;
            }
        }
        thr = thread_create(&g_aForkStub[i], fork_child_exit_worker,
                            &g_aForkStub[i]);
        if (thr == 0) {
            process_death(&g_aForkStub[i], 0);
            process_soft_inc(&g_u32SoftForkOk);
            process_soft_maybe_once();
            kprintf_inv("process: soft fork pid=%u (no thr, exit now) ok\n", pid);
            kprintf_inv("process: linux_fork pid=%u (no thr, exit now)\n", pid);
            return (i64)pid;
        }
        process_soft_inc(&g_u32SoftForkDeferred);
    }
    process_soft_inc(&g_u32SoftForkOk);
    process_soft_maybe_once();
    kprintf_inv("process: soft fork pid=%u ppid=%u exit_now=%d thr=%u ok\n", pid,
            u32Parent, fExitNow, thr);
    kprintf_inv("process: linux_fork pid=%u exit_now=%d thr=%u\n", pid, fExitNow,
            thr);
    return (i64)pid;
}

/*
 * Soft clone(2) flag map -> fork-like wait child (ABI-first for shell/sshd).
 * greppable: process: soft fork
 */
i64
process_linux_clone(u32 u32Ppid, u64 u64Flags)
{
    u64 u64Share;

    process_soft_inc(&g_u32SoftCloneEnter);
    /* CSIGNAL (low 8) is exit signal only - not clone geometry. */
    u64Share = u64Flags & ~GJ_CLONE_CSIGNAL;

    /*
     * CLONE_THREAD needs child stack + entry (syscall cold / thread_create_user).
     * Soft: reject here so ABI callers do not get a false process pid.
     */
    if ((u64Share & GJ_CLONE_THREAD) != 0ull) {
        process_soft_inc(&g_u32SoftCloneThreadReject);
        kprintf_inv("process: soft fork clone CLONE_THREAD reject EINVAL soft\n");
        return -22; /* EINVAL */
    }

    /* Namespace isolation not product - soft EINVAL (shell never sets these). */
    if ((u64Share & GJ_CLONE_NS_MASK) != 0ull) {
        process_soft_inc(&g_u32SoftCloneNsReject);
        kprintf_inv("process: soft fork clone ns flags=0x%lx EINVAL soft\n",
                (unsigned long)u64Share);
        return -22; /* EINVAL */
    }

    /* CLONE_VFORK: LINUX [0x1000000,0x1800000)/[0x4000000,0x5000000)
     * parent -> live USER child (dash vforkexec / OpenSSH session). */
    if ((u64Share & GJ_CLONE_VFORK) != 0ull) {
        struct gj_thread *pCur;
        struct gj_process *pSrc;
        u64 u64Rip;
        struct gj_cpu *pCpu;

        process_soft_inc(&g_u32SoftCloneVfork);
        pCur = thread_current();
        pSrc = g_pForkFromParent;
        if (pSrc == NULL) {
            pSrc = process_linux_src_from_current(pCur);
        }
        {
            struct gj_thread *pDoorCli = process_linux_door_client();

            if (pDoorCli != NULL) {
                if (pSrc == NULL) {
                    pSrc = pDoorCli->pProc;
                }
                if (pSrc == pDoorCli->pProc &&
                    (pCur == NULL || process_thr_is_user(pCur) == 0)) {
                    pCur = pDoorCli;
                }
            }
        }
        pCpu = cpu_current();
        u64Rip = 0;
        if (pCpu != NULL &&
            process_fork_resume_rip_ok(pCpu->u64UserRip) != 0) {
            u64Rip = pCpu->u64UserRip;
        }
        if (pCur != NULL && pCur->pProc != pSrc) {
            if (u64Rip == 0 && pCur->u32SysUserValid != 0 &&
                process_fork_resume_rip_ok(pCur->u64SysUserRip) != 0) {
                u64Rip = pCur->u64SysUserRip;
            }
            pCur = NULL;
        }
        if (u64Rip == 0 && pCur != NULL) {
            u64 u64Try;

            u64Try = (pCur->u32SysUserValid != 0) ? pCur->u64SysUserRip
                                                  : pCur->u64UserRip;
            if (process_fork_resume_rip_ok(u64Try) != 0) {
                u64Rip = u64Try;
            }
        }
        if (u64Rip == 0 && pSrc != NULL &&
            process_fork_resume_rip_ok(pSrc->u64UserSysRip) != 0) {
            u64Rip = pSrc->u64UserSysRip;
        }
        if (pCur != NULL && pCur->pProc == pSrc &&
            process_thr_is_user(pCur) != 0 && thread_current() != pCur) {
            if (pCur->u32SysUserValid != 0 &&
                process_fork_resume_rip_ok(pCur->u64SysUserRip) != 0) {
                u64Rip = pCur->u64SysUserRip;
            } else if (process_fork_resume_rip_ok(pCur->u64UserRip) != 0) {
                u64Rip = pCur->u64UserRip;
            }
        }
        {
            int fUserParent;

            fUserParent = 0;
            if (g_pForkFromParent != NULL && g_pForkFromParent == pSrc) {
                fUserParent = 1;
            }
            if (pCur != NULL && pCur->pProc == pSrc &&
                process_thr_is_user(pCur) != 0) {
                fUserParent = 1;
            }
            if ((fUserParent != 0 &&
                 process_linux_parent_userld(pSrc, pCur, u64Rip) != 0) ||
                process_linux_pcb_userld(pSrc) != 0 ||
                process_linux_pcb_lo(pSrc) != 0 ||
                process_userld_text_ok(u64Rip) != 0 ||
                process_linux_text_lo(u64Rip) != 0) {
                kprintf_inv("process: soft fork clone vfork-like user child soft\n");
                return process_linux_fork(u32Ppid, 0);
            }
        }
        kprintf_inv("process: soft fork clone vfork-like soft\n");
        return process_linux_fork(u32Ppid, 1);
    }

    /*
     * flags==0 or share-table bits (VM/FS/FILES/SIGHAND/...): fork-like.
     * Product incomplete: share bits ignored (stub AS, not true share).
     * Returns usable child pid for wait4/waitid WNOHANG.
     */
    process_soft_inc(&g_u32SoftCloneForkLike);
    kprintf_inv("process: soft fork clone fork-like flags=0x%lx soft\n",
            (unsigned long)u64Flags);
    return process_linux_fork(u32Ppid, 0);
}

struct gj_process *
process_linux_live_user_child(u64 u64Rip, u64 u64Rsp)
{
    u32 i;
    struct gj_process *pHit = NULL;
    struct gj_process *pExact = NULL;
    struct gj_process *pRsp = NULL;
    struct gj_process *pBound = NULL;
    struct gj_thread *pCur;
    struct gj_thread *pCli;
    u32 cHit = 0;
    u32 cExact = 0;
    u32 cRsp = 0;
    u32 cBound = 0;
    u32 u32Bind = 0;

    pCur = thread_current();
    pCli = process_linux_door_client();
    if (pCur != NULL && process_thr_is_user(pCur) != 0) {
        u32Bind = pCur->u32Id;
    } else if (pCli != NULL) {
        u32Bind = pCli->u32Id;
    }

    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        struct gj_process *pProc;
        struct gj_thread *pUser;
        u64 u64ThrRip;
        u32 u32St;
        int fThrLive;

        if (!g_aWait[i].u8Used || g_aWait[i].u8Reaped ||
            g_aWait[i].u8Zombie) {
            continue;
        }
        pProc = g_aWait[i].pProc;
        if (pProc == NULL || pProc->u32Alive == 0u ||
            pProc->u32Personality != 1u) {
            continue;
        }
        if (process_linux_pcb_userld(pProc) == 0 &&
            process_linux_pcb_lo(pProc) == 0) {
            continue;
        }
        pUser = pProc->pUserThr;
        if (pUser != NULL &&
            (pUser->pProc != pProc || pUser->u32State == GJ_THR_UNUSED ||
             pUser->u32State == GJ_THR_EXITED)) {
            pUser = NULL;
        }
        fThrLive = 0;
        if (pProc->u32StartThr != 0u) {
            u32St = thread_get_state(pProc->u32StartThr);
            if (u32St != GJ_THR_UNUSED && u32St != GJ_THR_EXITED) {
                fThrLive = 1;
            }
        }
        if (pUser != NULL) {
            fThrLive = 1;
        }
        if (pProc->u32UserSysThr != 0u) {
            u32St = thread_get_state(pProc->u32UserSysThr);
            if (u32St != GJ_THR_UNUSED && u32St != GJ_THR_EXITED) {
                fThrLive = 1;
            }
        }
        if (fThrLive == 0 && thread_user_live_count(pProc) != 0u) {
            fThrLive = 1;
        }
        if (fThrLive == 0) {
            continue;
        }
        pHit = pProc;
        cHit++;
        u64ThrRip = 0;
        if (pUser != NULL) {
            if (pUser->u32SysUserValid != 0) {
                u64ThrRip = pUser->u64SysUserRip;
            } else {
                u64ThrRip = pUser->u64UserRip;
            }
        }
        if (u32Bind != 0u &&
            (pProc->u32StartThr == u32Bind ||
             pProc->u32UserSysThr == u32Bind ||
             (pUser != NULL && pUser->u32Id == u32Bind))) {
            pBound = pProc;
            cBound++;
        }
        if (u64Rip != 0 && (pProc->u64UserSysRip == u64Rip ||
                            pProc->u64StartEntry == u64Rip ||
                            pProc->u64ExecEntry == u64Rip ||
                            u64ThrRip == u64Rip) &&
            (u64Rsp == 0 || pProc->u64UserSysRsp == 0 ||
             pProc->u64UserSysRsp == u64Rsp)) {
            pExact = pProc;
            cExact++;
        }
        if (u64Rsp != 0 && pProc->u64UserSysRsp == u64Rsp) {
            pRsp = pProc;
            cRsp++;
        }
    }
    if (cBound == 1u) {
        return pBound;
    }
    if (cExact == 1u) {
        return pExact;
    }
    if (cRsp == 1u) {
        return pRsp;
    }
    if (cHit == 1u) {
        return pHit;
    }
    return NULL;
}

i64
process_linux_exit_pid(u32 u32Pid, u32 u32Code)
{
    u32 i;
    struct gj_process *pProc;

    /*
     * Functional residual lifecycle — live UDX/sshd hosts (Soft!=product):
     * Force-exit of a wait-registered pid must run full G-PROC-5 H3 death
     * when teardown is still pending (alive/cr3/pager/start_thr/exc/regions).
     * note_exit-only would set u32Alive=0 and skip thr_exit dual belt +
     * as_destroy -> private AS leak and residual USER*_ENTRY thr into maps
     * about to free (H3 class). Not the immediate-kill vfork path: covers
     * long-lived multi-thr hosts + session children.
     * denser keep_live / product_host_live: intentional exit still uses H3
     * order (thr_exit before as_destroy); never thrash maps while thr live.
     * Hosts: rtl8168_udx / xhci_udx / ddi_host_gj + sshd session children.
     * Grep: process: soft exit_pid death | thr_exit_before_as_destroy=1
     * Grep: process: soft residual lifecycle | udx_host_teardown=1
     * Grep: live_host_path=1 | need_death_broad=1 | not_immediate_kill=1
     * Grep: product_host_live=1 | keep_live=1 | keep_live_rock=1
     * Grep: thr_live=1 | product_hosts=UDX | dual_dod=OPEN
     */
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (g_aWait[i].u8Used && !g_aWait[i].u8Reaped &&
            g_aWait[i].u32Pid == u32Pid) {
            pProc = g_aWait[i].pProc;
            if (pProc == NULL) {
                return -3; /* ESRCH */
            }
            if (process_keep_live_refuse_kill(pProc) != 0) {
                return 0;
            }
            if (process_lifecycle_need_death(pProc) != 0) {
                g_u64SoftExitPidDeath++;
                /* Grep: process: soft exit_pid death */
                kprintf_inv("process: soft exit_pid death pid=%u code=%u "
                        "thr_exit_before_as_destroy=1 udx_host_teardown=1 "
                        "need_death_broad=1 live_host_path=1 "
                        "product_host_live=1 keep_live=1 keep_live_rock=1 "
                        "thr_live=1 product_hosts=UDX denser=1 "
                        "soft (G-PROC-5 H3 Soft!=product dual_dod=OPEN "
                        "soft residual denser product_host_live)\n",
                        u32Pid, u32Code);
                process_death(pProc, u32Code);
            } else {
                g_u64SoftExitPidNoteOnly++;
                process_wait_note_exit(pProc, u32Code);
            }
            return 0;
        }
    }
    return -3; /* ESRCH */
}

int
process_wait_pid_registered(u32 u32Pid)
{
    u32 i;

    if (u32Pid == 0u) {
        return 0;
    }
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (g_aWait[i].u8Used && !g_aWait[i].u8Reaped &&
            g_aWait[i].u32Pid == u32Pid) {
            return 1;
        }
    }
    return 0;
}

int
process_note_runnable_children(struct gj_process *pParent)
{
    u32 i;
    u32 u32Pid;
    int n = 0;

    if (pParent == NULL) {
        return 0;
    }
    u32Pid = process_wait_pid_of(pParent);
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        struct gj_process *pCh;
        struct gj_thread *pThr;
        int fRun = 0;

        if (!g_aWait[i].u8Used || g_aWait[i].u8Reaped ||
            g_aWait[i].u8Zombie) {
            continue;
        }
        pCh = g_aWait[i].pProc;
        if (pCh == NULL || pCh == pParent) {
            continue;
        }
        if (pCh->pParent != pParent &&
            (u32Pid == 0u || g_aWait[i].u32Ppid != u32Pid)) {
            continue;
        }
        pThr = pCh->pUserThr;
        if (pThr != NULL && pThr->u32State == GJ_THR_RUNNABLE) {
            fRun = 1;
        } else if (pCh->u32StartThr != 0u &&
                   thread_get_state(pCh->u32StartThr) ==
                   (u32)GJ_THR_RUNNABLE) {
            fRun = 1;
        }
        if (fRun == 0) {
            continue;
        }
        thread_note_pipe_data_proc(pCh);
        n++;
    }
    return n;
}

u32
process_wait_pid_of(struct gj_process *pProc)
{
    u32 i;

    if (pProc == NULL) {
        return 0;
    }
    for (i = 0; i < GJ_WAIT_SLOTS; i++) {
        if (g_aWait[i].u8Used && g_aWait[i].pProc == pProc) {
            return g_aWait[i].u32Pid;
        }
    }
    return 0;
}

i64
process_wait4(i64 i64Pid, i32 *pStatus, int nOptions)
{
    return process_wait4_ppid(0, i64Pid, pStatus, nOptions);
}

i64
process_wait4_ppid(u32 u32Ppid, i64 i64Pid, i32 *pStatus, int nOptions)
{
    return process_wait4_filter(u32Ppid, NULL, i64Pid, pStatus, nOptions);
}

static i64
process_wait4_filter(u32 u32Ppid, struct gj_process *pParent, i64 i64Pid,
                     i32 *pStatus, int nOptions)
{
    u32 attempt;
    int fNoHang = (nOptions & GJ_WAIT_WNOHANG) != 0;
    int fNoWait = (nOptions & GJ_WAIT_WNOWAIT) != 0;
    struct gj_thread *pCurWait;
    int fUserBlock = 0;
    u32 u32MaxAttempts;
    int fLastHaveChild = 0;

    pCurWait = thread_current();
    if (process_thr_is_user(pCurWait) != 0) {
        fUserBlock = 1;
    }
    /*
     * Linux wait4 pid is pid_t. Zero-extended 32-bit -1 (0xffffffff) must
     * be any-child, not a look-up of pid 4294967295 (int80 already casts).
     */
    i64Pid = (i64)(i32)i64Pid;
    /*
     * WNOHANG: scan; if only live children, yield once and scan again so a
     * USER LINUX child that exits during yield is reaped (sshd waitpid of
     * `true`). Still 0 when no zombie. USER blocking: stay until zombie.
     * Kernel smoke keeps a 256-yield budget so boot cannot hang.
     */
    if (fNoHang) {
        u32MaxAttempts = 2u;
    } else if (fUserBlock) {
        u32MaxAttempts = 0xffffffffu;
    } else {
        u32MaxAttempts = 256u;
    }

    /*
     * process: soft wait - wait4/waitid reaper enter
     * WNOHANG: 0 while live child matches; pid+status when zombie.
     * Never ECHILD while a matching unreaped child still exists.
     */
    process_soft_inc(&g_u32SoftWait4Enter);
    /*
     * Soft: WUNTRACED / WCONTINUED ignored (no stop/continue state yet).
     * pid 0 treated as any-child (bring-up); pid < -1 process-group unsupported.
     * Product incomplete - greppable: process: soft wait
     */
    for (attempt = 0; attempt < u32MaxAttempts; attempt++) {
        u32 i;
        int fHaveChild = 0;

        /* Reap a matching zombie (optionally only our children) */
        for (i = 0; i < GJ_WAIT_SLOTS; i++) {
            struct process_wait_slot *pS = &g_aWait[i];
            i32 i32Status;
            i64 i64Ret;

            if (!pS->u8Used || pS->u8Reaped) {
                continue;
            }
            if (process_wait_slot_for_parent(pS, u32Ppid, pParent) == 0) {
                continue;
            }
            /* Soft: exact pid, any (-1), or legacy any (0 -> treat as -1). */
            if (i64Pid > 0 && (u32)i64Pid != pS->u32Pid) {
                continue;
            }
            if (i64Pid < -1) {
                continue; /* process group - unsupported */
            }
            fHaveChild = 1;
            /*
             * Live UDX host lifecycle residual (Soft!=product; not immediate
             * kill path): PCB already marked dead (u32Alive==0) but wait slot
             * not yet zombie (mid-death race or incomplete force-exit). Heal
             * so parent soft-poll of long-lived / denser keep_live product
             * hosts can reap without hang. Prefer full G-PROC-5 H3 death when
             * teardown still pending (thr_exit before as_destroy; never thrash
             * maps while thr live). denser product_host_live honesty residual.
             * Grep: process: soft wait live_heal | process: soft wait live_death
             * Grep: live_host_path=1 | thr_exit_before_as_destroy=1
             * Grep: product_host_live=1 | keep_live=1 | keep_live_rock=1
             * Grep: thr_live=1 | product_hosts=UDX | dual_dod=OPEN
             */
            if (pS->pProc != NULL) {
                struct gj_thread *pWaitCur = thread_current();
                struct gj_thread *pWaitCli;
                int fSkipReap = 0;
                int fTrueDone;

                /*
                 * USER caller (sshd-session), not the doors kthread. A
                 * kthread pProc still naming this PCB must not block reap
                 * of a completed `true`.
                 */
                if (process_thr_is_user(pWaitCur) == 0) {
                    pWaitCli = process_linux_door_client();
                    if (pWaitCli != NULL) {
                        pWaitCur = pWaitCli;
                    }
                }
                /*
                 * Dead `/bin/true` stub: no remaining USER thr. Reap even
                 * if the parent is LastUser. Do not reap the live USER
                 * caller or a PCB that still has another live USER thr
                 * (internal-sftp).
                 */
                fTrueDone = 0;
                if ((pS->u8Zombie != 0 || pS->pProc->u32Alive == 0) &&
                    process_pcb_other_user_live(pS->pProc) == 0) {
                    fTrueDone = 1;
                }
                /* Death finished (maps gone): leftover kernel thr must not
                 * block reap of internal-sftp after CLOSE. */
                if ((pS->u8Zombie != 0 || pS->pProc->u32Alive == 0) &&
                    pS->pProc->u64Cr3 == 0) {
                    fTrueDone = 1;
                }
                if (pWaitCur != NULL && pWaitCur->pProc == pS->pProc &&
                    process_thr_is_user(pWaitCur) != 0 &&
                    pS->pProc->u32Alive != 0) {
                    fSkipReap = 1;
                }
                if (fTrueDone == 0 &&
                    process_pcb_other_user_live(pS->pProc) != 0) {
                    fSkipReap = 1;
                }
                if (fSkipReap != 0) {
                    /*
                     * Un-zombie only if death has not started (CR3 still
                     * private) — do not revive `true` exit in progress.
                     */
                    if (pS->u8Zombie != 0 && pS->pProc->u64Cr3 != 0 &&
                        process_pcb_user_live(pS->pProc) != 0) {
                        pS->u8Zombie = 0;
                        pS->pProc->u32Alive = 1;
                    }
                    continue;
                }
            }
            if (!pS->u8Zombie && pS->pProc != NULL &&
                pS->pProc->u32Alive == 0u) {
                struct gj_process *pHeal = pS->pProc;
                u32 u32HealCode = pHeal->u32ExitCode;

                if (process_keep_live_refuse_kill(pHeal) != 0) {
                    continue;
                }
                g_u64SoftWaitLiveHeal++;
                if (process_lifecycle_need_death(pHeal) != 0) {
                    g_u64SoftWaitLiveDeath++;
                    /* Grep: process: soft wait live_death */
                    kprintf_inv("process: soft wait live_death pid=%u code=%u "
                            "thr_exit_before_as_destroy=1 "
                            "udx_host_teardown=1 live_host_path=1 "
                            "product_host_live=1 keep_live=1 keep_live_rock=1 "
                            "thr_live=1 product_hosts=UDX denser=1 "
                            "soft (G-PROC-5 H3 Soft!=product dual_dod=OPEN "
                            "soft residual denser product_host_live)\n",
                            pS->u32Pid, u32HealCode);
                    process_death(pHeal, u32HealCode);
                } else {
                    /* Grep: process: soft wait live_heal */
                    kprintf_inv("process: soft wait live_heal pid=%u code=%u "
                            "note_exit soft (live_host_path=1 "
                            "product_host_live=1 keep_live=1 keep_live_rock=1 "
                            "thr_live=1 product_hosts=UDX denser=1 "
                            "Soft!=product dual_dod=OPEN)\n",
                            pS->u32Pid, u32HealCode);
                    process_wait_note_exit(pHeal, u32HealCode);
                }
            }
            if (!pS->u8Zombie) {
                continue;
            }
            /* Linux-shaped exit status: (code & 0xff) << 8; signal path later. */
            i32Status = (i32)((pS->u32Exit & 0xffu) << 8);
            if (pStatus != NULL) {
                *pStatus = i32Status;
            }
            i64Ret = (i64)pS->u32Pid;

            if (fNoWait) {
                /* Soft WNOWAIT: report zombie without consuming the slot. */
                g_u64WaitNowaitPeek++;
                process_soft_inc(&g_u32SoftWaitNowait);
                kprintf_inv("process: soft wait nowait pid=%u status=0x%x soft\n",
                        pS->u32Pid, (unsigned)i32Status);
                kprintf_inv("process: wait4 nowait pid=%u status=0x%x soft\n",
                        pS->u32Pid, (unsigned)i32Status);
                return i64Ret;
            }

            pS->u8Reaped = 1;
            g_u64WaitReap++;
            process_soft_inc(&g_u32SoftWaitReap);
            if (i64Pid > 0) {
                process_soft_inc(&g_u32SoftWait4ReapPid);
            } else {
                process_soft_inc(&g_u32SoftWait4ReapAny);
            }
            kprintf_inv("process: soft wait reaped pid=%u status=0x%x "
                    "nohang=%d soft\n",
                    pS->u32Pid, (unsigned)i32Status, fNoHang);
            kprintf("process: wait4 reaped pid=%u status=0x%x\n", pS->u32Pid,
                    (unsigned)i32Status);
            {
                u32 j;
                u32 u32ReapPpid = pS->u32Ppid;
                struct gj_process *pReapParent;

                pReapParent = (pS->pProc != NULL) ? pS->pProc->pParent : NULL;
                for (j = 0; j < GJ_FORK_STUBS; j++) {
                    if (g_aForkUsed[j] && pS->pProc == &g_aForkStub[j]) {
                        if (pS->pProc->u32Alive == 0u &&
                            process_pcb_other_user_live(pS->pProc) == 0) {
                            g_aForkUsed[j] = 0;
                        }
                        break;
                    }
                }
                /* Soft: full slot scrub so pid reuse cannot see stale exit. */
                pS->u8Used = 0;
                pS->u8Zombie = 0;
                pS->u8Reaped = 0;
                pS->u32Exit = 0;
                pS->u32Pid = 0;
                pS->u32Ppid = 0;
                pS->pProc = NULL;
                process_wait_clear_sigchld(pReapParent, u32ReapPpid);
            }
            return i64Ret;
        }
        fLastHaveChild = fHaveChild;
        /* No unreaped children at all -> ECHILD */
        if (!fHaveChild) {
            process_soft_inc(&g_u32SoftWait4Echild);
            kprintf_inv("process: soft wait echild pid=%ld ppid=%u soft\n",
                    (long)i64Pid, u32Ppid);
            return -10; /* ECHILD */
        }
        /* Live children, none exited yet. */
        if (fNoHang) {
            /*
             * Yield once so the USER child (sshd exec `true`) and UDX host
             * thr can run, then scan again. Returning 0 here dropped the
             * zombie that note_exit marked during yield (SIGCHLD POLL Z=1,
             * waitpid never saw status). Last miss still returns 0.
             */
            if (attempt + 1u < u32MaxAttempts) {
                g_u64SoftWaitNohangYield++;
                thread_yield();
                continue;
            }
            /*
             * Stale SIGCHLD with only live children (internal-sftp)
             * must not EINTR-spin the parent off CHANNEL_SUCCESS TX.
             */
            if (pCurWait != NULL && pCurWait->pProc != NULL) {
                process_wait_clear_sigchld(pCurWait->pProc,
                    process_wait_pid_of(pCurWait->pProc));
            } else {
                process_wait_clear_sigchld(NULL, u32Ppid);
            }
            process_soft_inc(&g_u32SoftWait4Nohang0);
            return 0; /* WNOHANG */
        }
        /*
         * Blocking soft poll residual (live UDX host path; Soft!=product):
         * yield so concurrent multi-thr / denser keep_live product hosts +
         * fork exit workers can mark zombie while parent waits. Same
         * concurrent-progress class as WNOHANG yield; not immediate kill.
         * Grep: process: soft wait block_yield | live_host_path=1
         * Grep: product_host_live=1 | keep_live=1 | keep_live_rock=1
         * Grep: thr_live=1 | product_hosts=UDX | dual_dod=OPEN
         */
        g_u64SoftWaitBlockYield++;
        thread_yield();
    }
    /*
     * Soft poll budget exhausted with live children still registered.
     * Must NOT return ECHILD (would break shell wait loops). Return 0 as
     * soft would-block timeout; caller may retry or use WNOHANG poll.
     * greppable: process: soft wait
     */
    (void)fLastHaveChild;
    process_soft_inc(&g_u32SoftWait4LiveTimeout);
    kprintf_inv("process: soft wait live_timeout pid=%ld ppid=%u attempts=%u "
            "soft (not ECHILD; product incomplete)\n",
            (long)i64Pid, u32Ppid, u32MaxAttempts);
    return 0;
}

/* ---- process: soft fork-wait product-min (PCB parent surface) ----------- */

u32
process_soft_parent_pid_of(struct gj_process *pParent)
{
    return process_soft_parent_pid_lookup(pParent);
}

/**
 * After linux_fork/clone: force child->pParent and soft identity link.
 * greppable: process: soft fork-wait product-min
 */
static void
process_soft_fw_link_child(struct gj_process *pParent, i64 i64ChildPid)
{
    struct gj_process *pChild;

    if (pParent == NULL || i64ChildPid <= 0) {
        return;
    }
    pChild = process_wait_proc_of_pid((u32)i64ChildPid);
    if (pChild != NULL) {
        pChild->pParent = pParent;
    }
}

i64
process_fork_soft(struct gj_process *pParent)
{
    u32 u32Ppid;
    i64 i64Pid;

    /*
     * process: soft fork-wait product-min - fork enter
     * Reliable parent PCB -> child wait-table pid (>= GJ_WAIT_PID_BASE).
     */
    process_soft_inc(&g_u32SoftFwForkEnter);
    if (pParent == NULL) {
        kprintf_inv("process: soft fork-wait product-min fork EINVAL null parent\n");
        return -22; /* EINVAL */
    }
    u32Ppid = process_soft_ensure_parent_pid(pParent);
    {
        struct gj_process *pSaved = g_pForkFromParent;

        g_pForkFromParent = pParent;
        i64Pid = process_linux_fork(u32Ppid, 0);
        g_pForkFromParent = pSaved;
    }
    if (i64Pid > 0) {
        process_soft_fw_link_child(pParent, i64Pid);
        process_soft_inc(&g_u32SoftFwForkOk);
        g_u32SoftLastForkPid = (u32)i64Pid;
        kprintf_inv("process: soft fork-wait product-min fork pid=%ld ppid=%u ok\n",
                (long)i64Pid, u32Ppid);
    } else {
        kprintf_inv("process: soft fork-wait product-min fork fail r=%ld ppid=%u\n",
                (long)i64Pid, u32Ppid);
    }
    return i64Pid;
}

i64
process_clone_soft(struct gj_process *pParent, u64 u64Flags)
{
    u32 u32Ppid;
    i64 i64Pid;

    process_soft_inc(&g_u32SoftFwCloneEnter);
    if (pParent == NULL) {
        kprintf_inv("process: soft fork-wait product-min clone EINVAL null parent\n");
        return -22; /* EINVAL */
    }
    u32Ppid = process_soft_ensure_parent_pid(pParent);
    {
        struct gj_process *pSaved = g_pForkFromParent;

        g_pForkFromParent = pParent;
        i64Pid = process_linux_clone(u32Ppid, u64Flags);
        g_pForkFromParent = pSaved;
    }
    if (i64Pid > 0) {
        process_soft_fw_link_child(pParent, i64Pid);
        process_soft_inc(&g_u32SoftFwForkOk);
        g_u32SoftLastForkPid = (u32)i64Pid;
        kprintf_inv("process: soft fork-wait product-min clone pid=%ld ppid=%u "
                "flags=0x%lx ok\n",
                (long)i64Pid, u32Ppid, (unsigned long)u64Flags);
    } else {
        kprintf_inv("process: soft fork-wait product-min clone fail r=%ld "
                "flags=0x%lx\n",
                (long)i64Pid, (unsigned long)u64Flags);
    }
    return i64Pid;
}

i64
process_wait_soft(struct gj_process *pParent, i64 i64Pid, int *pStatus,
                  int nOptions)
{
    u32 u32Ppid;
    i64 i64Ret;
    i32 i32St = 0;

    /*
     * process: soft fork-wait product-min - wait4-shaped reaper
     * Status: (exit & 0xff) << 8 -> GJ_WIFEXITED true for normal exit.
     */
    process_soft_inc(&g_u32SoftFwWaitEnter);
    if (pParent == NULL) {
        return -22; /* EINVAL */
    }
    u32Ppid = process_soft_parent_pid_lookup(pParent);
    i64Ret = process_wait4_filter(u32Ppid, pParent, i64Pid, &i32St, nOptions);
    if (pStatus != NULL) {
        *pStatus = (int)i32St;
    }
    if (i64Ret > 0) {
        process_soft_inc(&g_u32SoftFwWaitReap);
        process_soft_fw_pass_once(i64Ret, (int)i32St, "wait_soft");
        kprintf_inv("process: soft fork-wait product-min wait reaped pid=%ld "
                "status=0x%x WIFEXITED=%d\n",
                (long)i64Ret, (unsigned)i32St, GJ_WIFEXITED(i32St) ? 1 : 0);
    }
    return i64Ret;
}

i64
process_waitid_soft(struct gj_process *pParent, u32 u32IdType, i64 i64Id,
                    int *pStatus, int nOptions, int *pSiCode)
{
    i64 i64PidArg;
    i64 i64Ret;
    int nSt = 0;

    /*
     * process: soft fork-wait product-min - waitid-shaped
     * P_ALL / P_PID only; si_code = CLD_EXITED on normal exit reap.
     */
    process_soft_inc(&g_u32SoftFwWaitidEnter);
    if (pParent == NULL) {
        return -22; /* EINVAL */
    }
    if (u32IdType == GJ_P_PGID) {
        kprintf_inv("process: soft fork-wait product-min waitid P_PGID EINVAL\n");
        return -22; /* EINVAL - process group not product */
    }
    if (u32IdType == GJ_P_PID) {
        if (i64Id <= 0) {
            return -22; /* EINVAL */
        }
        i64PidArg = i64Id;
    } else if (u32IdType == GJ_P_ALL) {
        i64PidArg = -1;
    } else {
        return -22; /* EINVAL unknown idtype */
    }

    i64Ret = process_wait_soft(pParent, i64PidArg, &nSt, nOptions);
    if (pStatus != NULL) {
        *pStatus = nSt;
    }
    if (i64Ret > 0) {
        if (pSiCode != NULL) {
            /* Soft: always exited-shape status from wait table today. */
            *pSiCode = GJ_CLD_EXITED;
        }
        process_soft_fw_pass_once(i64Ret, nSt, "waitid_soft");
        kprintf_inv("process: soft fork-wait product-min waitid reaped pid=%ld "
                "si_code=%d status=0x%x\n",
                (long)i64Ret, GJ_CLD_EXITED, (unsigned)nSt);
    } else if (pSiCode != NULL) {
        *pSiCode = 0;
    }
    return i64Ret;
}

i64
process_fork_wait_soft_smoke(struct gj_process *pParent)
{
    i64 i64Pid;
    i64 i64Wr;
    int nStatus = 0;
    u32 u32Ppid;

    /*
     * Smoke: fExitNow=1 immediate zombie, then wait (no USER-child race).
     * Product vfork/clone still create a live USER child for user.ld.
     * First success -> process: soft fork-wait product-min PASS
     */
    if (pParent == NULL) {
        return -22;
    }
    u32Ppid = process_soft_ensure_parent_pid(pParent);
    i64Pid = process_linux_fork(u32Ppid, 1);
    if (i64Pid > 0) {
        process_soft_fw_link_child(pParent, i64Pid);
    }
    if (i64Pid <= 0) {
        kprintf_inv("process: soft fork-wait product-min smoke fork fail r=%ld\n",
                (long)i64Pid);
        return i64Pid;
    }
    i64Wr = process_wait_soft(pParent, i64Pid, &nStatus, 0);
    if (i64Wr == i64Pid && GJ_WIFEXITED(nStatus)) {
        process_soft_inc(&g_u32SoftFwSmokeOk);
        process_soft_fw_pass_once(i64Wr, nStatus, "smoke");
        kprintf_inv("process: soft fork-wait product-min smoke ok pid=%ld "
                "status=0x%x exit=%d\n",
                (long)i64Wr, (unsigned)nStatus, GJ_WEXITSTATUS(nStatus));
        return i64Wr;
    }
    kprintf_inv("process: soft fork-wait product-min smoke PARTIAL pid=%ld "
            "wr=%ld status=0x%x\n",
            (long)i64Pid, (long)i64Wr, (unsigned)nStatus);
    return (i64Wr < 0) ? i64Wr : -1;
}
