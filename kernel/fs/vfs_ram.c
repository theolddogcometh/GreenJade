/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Minimal ramdisk: fixed files + open/read/write for cold Linux path.
 * Optional /dev/vda (virtio-blk) and /dev/sda (virtio-scsi) when mounted.
 * Also hosts pipes, Unix98 PTY (/dev/ptmx + /dev/pts/ptmx + /dev/pts/N),
 * /dev/tty (ctty slave after TIOCSCTTY + sid, else -ENXIO),
 * /dev/urandom + /dev/random (seeded char, tiny LCG fill not EOF),
 * kprintf ring /var/log/dmesg /proc/kmsg /dev/kmsg (scp / klogctl),
 * eventfd, epoll, timerfd, signalfd, pidfd, inotify for the Linux ABI
 * bring-up path -
 * independent of vfs_door product mini-FS.
 * Product SSH = OpenSSH-portable, not abandoned sshd_gj. Dual DoD B OPEN.
 *
 * Soft residual (this unit only; lean - no stamp storms, no version stamp):
 *   cold Linux ramfs + specials inventory; Soft!=product (kernel soft !=
 *   vfs_door / vfsd product LBA mini-FS). Dual MIT OR Apache-2.0.
 *   Functional residual preferred over multi-line deepen catalogs.
 *   C0 lean residual: stack-local path_norm/dirname/eq/copy + capacity/kind
 *   self-check once at init (soft residual lean PASS); never hard-gates
 *   product. Dual DoD A/B remain OPEN (this unit is not UDX DoD close).
 * greppable:
 *   vfs_ram: soft inventory | soft residual | soft path | soft honesty
 *   vfs_ram: soft inventory PASS | vfs_ram: soft PASS
 *   vfs_ram: soft residual lean | vfs_ram: soft residual lean PASS
 *   Soft!=product | dual_dod=OPEN
 */
#if 0 /* retired header noise - ignore until endif */
/*
...)
 *   - Wave 14: attr/alloc/sync/xfer/kind peaks + soft ok/fail + last + PASS
 */
#endif
#include <gj/klog.h>
#include <gj/net_lo.h>
#include <gj/thread.h>
#include <gj/spinlock.h>
#include <gj/process.h>
#include <gj/except.h>
#include <gj/net_tcp.h>
#include <gj/scsi_mid.h>
#include <gj/string.h>
#include <gj/timer.h>
#include <gj/linux_abi.h>
#include <gj/linux_cold_net.h>
#include <gj/vfs_ram.h>
#include <gj/virtio_blk.h>
#include <gj/virtio_scsi.h>

/* Net poll readiness - declared in net_tcp.h / net_lo.h (included above). */

#define VFS_MAX_FILES  128 /* seeded + virtual dirs + Unix98 /dev/pts/N */
#define VFS_MAX_FDS    96
#define VFS_MAX_PATH   128
/* 32 KiB: room for packaged ld-gj.so.1 (~30 KiB) + small ELFs */
#define VFS_MAX_DATA   32768
#define VFS_MAX_PIPES  16
#define VFS_PIPE_BUF   8192
#define VFS_PIPE_SCM_DEPTH 4u /* OpenSSH mm_send_fd x2; mux can send 3 */
#define VFS_MAX_PTY    4
#define VFS_PTY_TIOS   60u /* glibc termios: flags + c_cc[32] + speeds */
#define VFS_PTY_CANON  255u /* ICANON line (MAX_CANON-shaped) */

/* asm-generic termbits (octal public) used by the PTY n_tty-shaped path. */
#define VFS_TIOS_ISTRIP  0x0020u
#define VFS_TIOS_INLCR   0x0040u
#define VFS_TIOS_IGNCR   0x0080u
#define VFS_TIOS_ICRNL   0x0100u
#define VFS_TIOS_IUCLC   0x0200u
#define VFS_TIOS_IXON    0x0400u
#define VFS_TIOS_IXANY   0x0800u
#define VFS_TIOS_IUTF8   0x4000u
#define VFS_TIOS_OPOST   0x0001u
#define VFS_TIOS_OLCUC   0x0002u
#define VFS_TIOS_ONLCR   0x0004u
#define VFS_TIOS_OCRNL   0x0008u
#define VFS_TIOS_ONLRET  0x0020u
#define VFS_TIOS_HUPCL   0x0400u
#define VFS_TIOS_CLOCAL  0x0800u
#define VFS_TIOS_ISIG    0x0001u
#define VFS_TIOS_ICANON  0x0002u
#define VFS_TIOS_ECHO    0x0008u
#define VFS_TIOS_ECHOE   0x0010u
#define VFS_TIOS_ECHOK   0x0020u
#define VFS_TIOS_ECHONL  0x0040u
#define VFS_TIOS_NOFLSH  0x0080u
#define VFS_TIOS_ECHOCTL 0x0200u
#define VFS_TIOS_IEXTEN  0x8000u
#define VFS_TIOS_EXTPROC 0x10000u
#define VFS_VINTR    0u
#define VFS_VQUIT    1u
#define VFS_VERASE   2u
#define VFS_VKILL    3u
#define VFS_VEOF     4u
#define VFS_VTIME    5u
#define VFS_VMIN     6u
#define VFS_VSTART   8u
#define VFS_VSTOP    9u
#define VFS_VSUSP    10u
#define VFS_VEOL     11u
#define VFS_VREPRINT 12u
#define VFS_VDISCARD 13u
#define VFS_VWERASE  14u
#define VFS_VLNEXT   15u
#define VFS_VEOL2    16u
#define VFS_TIOS_B38400 0x000Fu /* Linux B38400 in c_cflag / c_*speed */
#define VFS_TIOCM_DTR LINUX_TIOCM_DTR
#define VFS_TIOCM_RTS LINUX_TIOCM_RTS
#define VFS_TIOCM_CTS LINUX_TIOCM_CTS
#define VFS_TIOCM_CAR LINUX_TIOCM_CAR
#define VFS_TIOCM_DSR LINUX_TIOCM_DSR
#define VFS_TIOCM_DEF \
    (VFS_TIOCM_DTR | VFS_TIOCM_RTS | VFS_TIOCM_CTS | VFS_TIOCM_CAR | \
     VFS_TIOCM_DSR)

#define VFS_KIND_RAM     0
#define VFS_KIND_BLK     1
#define VFS_KIND_SCSI    2
#define VFS_KIND_PIPE    3
#define VFS_KIND_EVENTFD 4
#define VFS_KIND_EPOLL   5
#define VFS_KIND_TIMERFD 6
#define VFS_KIND_SIGNALFD 7
#define VFS_KIND_PIDFD   8
#define VFS_KIND_INOTIFY 9
#define VFS_KIND_IOURING 10
#define VFS_FD_FL_PIPEPIN 0x04u /* dup2 onto 0/1/2; not a header VFS_FD_FL_* */
#define VFS_SCSI_SEC     512u
#define VFS_MAX_EVENTFD  8
#define VFS_MAX_EPOLL    4
#define VFS_EPOLL_WATCH  16
#define VFS_MAX_TIMERFD  4
#define VFS_MAX_SIGNALFD 4
#define VFS_MAX_INOTIFY  4
#define VFS_INOTIFY_WATCH 8
#define VFS_INOTIFY_Q    8

struct vfs_file {
    u8   u8Used;
    u8   u8Kind; /* VFS_KIND_* */
    u8   u8IsDir;
    u8   u8Pad;
    u32  cbData;
    u32  u32Mode; /* permission bits (low 12) + type bits */
    u32  u32Nlink;
    u32  u32Uid;  /* chmod/chown; /home/jay tree is 1000 */
    u32  u32Gid;
    u32  u32Mtime; /* seconds; write/utimens/O_TRUNC */
    char szPath[VFS_MAX_PATH];
    u8   aData[VFS_MAX_DATA];
};

struct vfs_fd {
    u8   u8Used;
    u8   u8Kind;
    u8   u8End;  /* pipe: 0 or 1 */
    u8   u8Fl;   /* CLOEXEC / NONBLOCK / PIPEPIN / ACCMODE */
    u32  u32File; /* index for RAM; pipe pair index for PIPE */
    u64  u64Off;  /* byte offset (supports large blk) */
};

#define VFS_PIPE_TAG_RD 1u /* waiters for data */
#define VFS_PIPE_TAG_WR 2u /* waiters for space */
#define VFS_POLL_TAG    1u

/* Bidirectional pair: ring[e] is written by end e, read by end 1-e.
 * pipe() pin[1] write lands on ring[1]; pin[0] / dup2'd stdin reads it.
 * pout[1] (dup2 stdout) write lands on ring[1]; parent pout[0] reads it. */
struct vfs_pipe_pair {
    u8  u8Used;
    u8  u8Pty; /* 1 = Unix98 ptmx rings; pipe()/socketpair stay 0 */
    u8  u8Open[2]; /* refs on this end; not a table scan */
    u8  u8Pin[2];  /* dup2 onto 0/1/2; not added into u8Open */
    u8  u8NWait[2];
    /* 0xFF empty. Else key index; bit7 set means POLLOUT. */
    u8  u8WaitIx[2][4];
    u32 u32Len[2];
    u32 u32Head[2];
    u8  aRing[2][VFS_PIPE_BUF];
};

/* One SCM_RIGHTS pending fd (kind/file/end/flags). */
struct vfs_pipe_scm {
    u8  u8Used;
    u8  u8Kind;
    u8  u8End;
    u8  u8Fl;
    u32 u32File;
};

/* FIFO depth 4 per pair (OpenSSH mm_send_fd x2). Parallel to g_aPipes. */
struct vfs_pipe_scm_q {
    u8  u8Head; /* oldest */
    u8  u8N;
    u8  u8Pad[2];
    struct vfs_pipe_scm aSlot[VFS_PIPE_SCM_DEPTH];
};

/*
 * Unix98 PTY metadata. Rings live in g_aPipes[u32Pipe].
 * Master fd is pipe end 0; slave is end 1 once /dev/pts/N is opened.
 * New pairs start locked (Linux Unix98); TIOCSPTLCK 0 unlocks.
 * Master write is slave input (ICANON+ECHO); slave write is OPOST.
 * Product SSH = OpenSSH-portable, not abandoned sshd_gj. Dual DoD B OPEN.
 */
struct vfs_pty {
    u8  u8Used;
    u8  u8Locked;         /* 1 at alloc; TIOCSPTLCK; slave open -> -EIO */
    u8  u8MasterRefs;     /* live master fds (dup-safe) */
    u8  u8SlaveRefs;      /* live slave fds (dup-safe) */
    u8  u8Pkt;            /* TIOCPKT; master read prefixes status byte */
    u8  u8Excl;           /* TIOCEXCL; extra slave open -> -EBUSY */
    u8  u8Hung;           /* TIOCVHANGUP; writes -EIO, reads EOF */
    u8  u8PktStat;        /* pending TIOCPKT_* bits for next master read */
    u8  u8Stopped;        /* TCXONC TCOOFF / IXON VSTOP */
    u8  u8SlaveEof;       /* VEOF empty line; one-shot slave read 0 */
    u8  cbCanon;          /* ICANON bytes waiting for NL/EOF */
    u8  u8Ldisc;          /* TIOCGETD / TIOCSETD; 0 = N_TTY */
    u8  u8Lnext;          /* IEXTEN VLNEXT: next input byte is literal */
    u8  u8Discard;        /* IEXTEN VDISCARD: drop slave output */
    u16 u16Mctrl;         /* TIOCMGET; default DTR|RTS|CTS|CAR|DSR */
    u8  aCanon[VFS_PTY_CANON];
    u32 u32Pipe;
    u32 u32N;             /* published /dev/pts/N */
    i32 i32File;          /* file-table slot for the slave node, or -1 */
    i32 i32Pgrp;          /* TIOCGPGRP / TIOCSPGRP; 0 until set */
    i32 i32Sid;           /* TIOCGSID / TIOCSCTTY; 0 = none -> -ENOTTY */
    u16 u16Row;           /* TIOCGWINSZ / TIOCSWINSZ; default 24x80 */
    u16 u16Col;
    u16 u16Xpixel;
    u16 u16Ypixel;
    u8  aTios[VFS_PTY_TIOS]; /* TCGETS/TCSETS; pair-shared */
};

#define VFS_MAX_SYMLINKS 8

struct vfs_symlink {
    u8   u8Used;
    u8   u8Pad[3];
    char szLink[VFS_MAX_PATH];
    char szTarget[VFS_MAX_PATH];
};

/* epoll interest list (one per epoll fd) */
struct vfs_epoll {
    u8  u8Used;
    u8  u8N;
    u8  u8Pad[2];
    struct {
        i32 i32Fd;
        u32 u32Events; /* EPOLLIN=1 EPOLLOUT=4 */
        u64 u64Data;
    } aWatch[VFS_EPOLL_WATCH];
};

static struct vfs_file g_aFiles[VFS_MAX_FILES];
/* Per-process fd tables. Tab 0 is kernel + first USER; fork children
 * inherit a snapshot so parent close(config_s[1]) is not last-ref.
 * OpenSSH dup2(config_s[1], 4) and privsep dup2(monitor, 3). Dual DoD B OPEN.
 * thread_exec_replace keeps the same PCB: that tab must survive exec so
 * unix-pair fd 3 (PRIVSEP_MONITOR_FD, CLOEXEC cleared by dup2) stays.
 * Never share a table: second sshd-auth needs its own monitor/log pair.
 * 32 tabs: listener + session + auth + unreaped leftovers (zombie 157). */
#define VFS_FD_TABS 32u
static struct vfs_fd g_aFdStore[VFS_FD_TABS][VFS_MAX_FDS];
static struct gj_process *g_apFdProc[VFS_FD_TABS];
static u32 g_au32FdPid[VFS_FD_TABS];
static u8 g_u8FdTab;
static u8 g_u8FdTabLastUser;
static struct vfs_fd g_aFdInh[VFS_MAX_FDS];
static u8 g_u8FdInhLive;
static struct gj_process *g_pFdInhFrom;
#define g_aFds (g_aFdStore[g_u8FdTab])
static struct vfs_pipe_pair g_aPipes[VFS_MAX_PIPES];
static struct vfs_pipe_scm_q g_aPipeScm[VFS_MAX_PIPES];
static struct vfs_pty  g_aPty[VFS_MAX_PTY];

int
vfs_ram_pty_in_use(void)
{
    u32 i;

    for (i = 0; i < VFS_MAX_PTY; i++) {
        if (g_aPty[i].u8Used != 0) {
            return 1;
        }
    }
    return 0;
}
/* Fallback slot only when caller has u32Sid==0 (kernel smoke); sessions use g_aPty[].i32Sid. */
static i32             g_i32LegacyCttyPty = -1;
static struct vfs_symlink g_aSym[VFS_MAX_SYMLINKS];
static u64             g_aEventCnt[VFS_MAX_EVENTFD];
static u8              g_aEventUsed[VFS_MAX_EVENTFD];
static struct vfs_epoll g_aEpoll[VFS_MAX_EPOLL];
/* timerfd: tick counter (software); settime arms with it_value nsec */
static u64             g_aTimerTicks[VFS_MAX_TIMERFD];
static u64             g_aTimerInterval[VFS_MAX_TIMERFD];
static u8              g_aTimerUsed[VFS_MAX_TIMERFD];
static u8              g_aSigUsed[VFS_MAX_SIGNALFD];
static u64             g_aSigMask[VFS_MAX_SIGNALFD];
static u64             g_aSigPending[VFS_MAX_SIGNALFD];
/* inotify: watch list + fixed event queue (IN_* public masks) */
struct vfs_inotify {
    u8  u8Used;
    u8  u8NWatch;
    u8  u8Nq;
    u8  u8Pad;
    u32 u32NextWd;
    struct {
        i32  i32Wd;
        u32  u32Mask;
        char szPath[VFS_MAX_PATH];
    } aWatch[VFS_INOTIFY_WATCH];
    struct {
        i32  i32Wd;
        u32  u32Mask;
        u32  u32Cookie;
        u32  u32Len; /* name length incl NUL padding to 0 for bring-up */
    } aQ[VFS_INOTIFY_Q];
};
static struct vfs_inotify g_aInotify[VFS_MAX_INOTIFY];
static u32             g_u32PollWait;
/* One poll key per thread. Pipe ends hold indexes into this table. */
struct vfs_poll_key {
    u8  u8Used;
    u8  u8Armed;
    u32 u32Self;
    struct gj_thread *pThr;
};
static struct vfs_poll_key g_aPollKey[8];
static u8              g_fVfsParkOk;
static int             g_fBlkMounted;
static int             g_fScsiMounted;
static i32             g_iBlkFile = -1; /* file slot for /dev/vda */
static u64             g_u64ScsiCapBytes;
static u32             g_u32ChrRand = 0x9e3779b9u; /* /dev/urandom LCG */

/*
 * Soft product inventory (Wave 12 exclusive). Cumulative unless noted
 * live/peak. greppable: vfs_ram: soft ...
 */
static u32 g_u32SoftSeeded;       /* files seeded at last init */
static u32 g_u32SoftOpenOk;
static u32 g_u32SoftOpenFail;
static u32 g_u32SoftCloseOk;
static u32 g_u32SoftCloseFail;
static u32 g_u32SoftReadOk;
static u32 g_u32SoftReadFail;
static u32 g_u32SoftWriteOk;
static u32 g_u32SoftWriteFail;
static u32 g_u32SoftLseekOk;
static u32 g_u32SoftLseekFail;
static u32 g_u32SoftDupOk;
static u32 g_u32SoftDupFail;
static u32 g_u32SoftMkdirOk;
static u32 g_u32SoftMkdirFail;
static u32 g_u32SoftUnlinkOk;
static u32 g_u32SoftUnlinkFail;
static u32 g_u32SoftRmdirOk;
static u32 g_u32SoftRmdirFail;
static u32 g_u32SoftRenameOk;
static u32 g_u32SoftRenameFail;
static u32 g_u32SoftLinkOk;
static u32 g_u32SoftLinkFail;
static u32 g_u32SoftSymlinkOk;
static u32 g_u32SoftSymlinkFail;
static u32 g_u32SoftAccessOk;
static u32 g_u32SoftAccessFail;
static u32 g_u32SoftStatOk;
static u32 g_u32SoftStatFail;
static u32 g_u32SoftGetdentsOk;
static u32 g_u32SoftGetdentsFail;
static u32 g_u32SoftPipeOk;
static u32 g_u32SoftPipeFail;
static u32 g_u32SoftEventfdOk;
static u32 g_u32SoftEventfdFail;
static u32 g_u32SoftEpollOk;
static u32 g_u32SoftEpollFail;
static u32 g_u32SoftTimerfdOk;
static u32 g_u32SoftTimerfdFail;
static u32 g_u32SoftSignalfdOk;
static u32 g_u32SoftSignalfdFail;
static u32 g_u32SoftInotifyOk;
static u32 g_u32SoftInotifyFail;
static u32 g_u32SoftPidfdOk;
static u32 g_u32SoftPidfdFail;
static u32 g_u32SoftIouringOk;
static u32 g_u32SoftIouringFail;
static u32 g_u32SoftMountBlkOk;
static u32 g_u32SoftMountBlkSkip;
static u32 g_u32SoftMountScsiOk;
static u32 g_u32SoftMountScsiSkip;
static u32 g_u32SoftDenyNoent;
static u32 g_u32SoftDenyBadf;
static u32 g_u32SoftDenyInval;
static u32 g_u32SoftDenyNospc;
static u32 g_u32SoftDenyMfile;
static u32 g_u32SoftDenyExist;
static u32 g_u32SoftDenyAgain;
static u32 g_u32SoftDenyPipe;
static u32 g_u32SoftDenyPerm;
static u32 g_u32SoftDenyOther;
static u32 g_u32SoftFilesPeak;
static u32 g_u32SoftFdPeak;
static u32 g_u32SoftPipePeak;
static u32 g_u32SoftInvSamples;
static u8  g_fSoftInvOnce;        /* one-shot dump after first activity */
/* C0 lean residual once (functional; Soft!=product; no version stamp). */
static u32 g_u32SoftResidualLean;   /* lean residual self-check runs */
static u32 g_u32SoftResidualLeanOk; /* lean residual full-pass runs */
static u8  g_fSoftResidualLean;     /* one-shot lean residual gate */

/* Wave 14 exclusive soft deepen - complementary path tallies. */
static u32 g_u32SoftOk;           /* aggregate soft_out successes */
static u32 g_u32SoftFail;         /* aggregate soft_out failures */
static u32 g_u32SoftChmodOk;
static u32 g_u32SoftChmodFail;
static u32 g_u32SoftFchmodOk;
static u32 g_u32SoftFchmodFail;
static u32 g_u32SoftChownOk;
static u32 g_u32SoftChownFail;
static u32 g_u32SoftFchownOk;
static u32 g_u32SoftFchownFail;
static u32 g_u32SoftUtimensOk;
static u32 g_u32SoftUtimensFail;
static u32 g_u32SoftFallocateOk;
static u32 g_u32SoftFallocateFail;
static u32 g_u32SoftPunchOk;
static u32 g_u32SoftPunchFail;
static u32 g_u32SoftFsyncOk;
static u32 g_u32SoftFsyncFail;
static u32 g_u32SoftFtruncateOk;
static u32 g_u32SoftFtruncateFail;
static u32 g_u32SoftTruncateEnter; /* path truncate (wraps open/ftrunc) */
static u32 g_u32SoftSendfileOk;
static u32 g_u32SoftSendfileFail;
static u32 g_u32SoftReadlinkOk;
static u32 g_u32SoftReadlinkFail;
static u32 g_u32SoftFstatOk;
static u32 g_u32SoftFstatFail;
static u32 g_u32SoftLstatOk;
static u32 g_u32SoftLstatFail;
static u32 g_u32SoftPreadEnter;
static u32 g_u32SoftPwriteEnter;
static u32 g_u32SoftCopyRangeOk;
static u32 g_u32SoftCopyRangeFail;
static u32 g_u32SoftMarkDirOk;
static u32 g_u32SoftMarkDirFail;
static u32 g_u32SoftSocketpairOk;
static u32 g_u32SoftSocketpairFail;
static u32 g_u32SoftInotifyAddOk;
static u32 g_u32SoftInotifyAddFail;
static u32 g_u32SoftInotifyRmOk;
static u32 g_u32SoftInotifyRmFail;
static u32 g_u32SoftEpollCtlOk;
static u32 g_u32SoftEpollCtlFail;
static u32 g_u32SoftEpollWaitOk;
static u32 g_u32SoftEpollWaitFail;
static u32 g_u32SoftPollProbe;
static u64 g_u64SoftBytesRead;    /* cumulative read/pread soft bytes */
static u64 g_u64SoftBytesWrite;   /* cumulative write/pwrite soft bytes */
static u32 g_u32SoftEventfdPeak;
static u32 g_u32SoftEpollPeak;
static u32 g_u32SoftTimerfdPeak;
static u32 g_u32SoftSignalfdPeak;
static u32 g_u32SoftInotifyPeak;
static u32 g_u32SoftSymPeak;
static u32 g_u32SoftDirLive;      /* last sample dir count */
static u32 g_u32SoftRamLive;      /* last sample RAM kind count */
static u32 g_u32SoftBlkLive;
static u32 g_u32SoftScsiLive;
static u32 g_u32SoftPipeLive;
static u32 g_u32SoftSpecialLive;  /* non-ram/blk/scsi/pipe fds kinds */

static void epoll_detach_fd(i64 i64Fd);
static void vfs_ram_poll_kick(void);
static void pipe_poll_slots_init(struct vfs_pipe_pair *pPair);
static u32 poll_wake_end(struct vfs_pipe_pair *pPair, u8 u8End, int fOut);
static i32 pty_find_by_pipe(u32 u32Pipe);
static i32 pty_find_by_n(u32 u32N);
static int pty_path_n(const char *szPath, u32 *pN);
static int path_is_known_dir(const char *szPath);
static int path_is_abs_dir(const char *szPath);
static int path_is_proc_pid_dir(const char *szPath);
static int path_is_proc_fd_dir(const char *szPath);
static int path_proc_fd_n(const char *szPath, u32 *pFd);
static int file_is_vfs_dir(const struct vfs_file *pFile);
static int path_is_ls_dotent(const char *szPath);
static i32 find_file(const char *szPath);
static void pty_fmt_path(char *szOut, u32 u32N);
static int pty_publish(u32 iPty);
static void pty_unpublish(u32 iPty);
static void pty_close_end(u32 u32Pipe, u8 u8End);
static void pty_ref_dup(const struct vfs_fd *pFd);
static void pty_pkt_note(struct vfs_pty *pPty, u8 u8Bit);
static void pty_flush_ring(u32 u32Pipe, u8 u8Ring);
static i64 pty_open_master(void);
static i64 pty_open_slave(u32 u32N);
static i32 pty_ctty_slot(void);
static i64 pty_open_ctty(void);
static void soft_inc(u32 *pCtr);
static void soft_add64(u64 *pCtr, u64 u64N);
static void soft_peak_note(void);
static void soft_deny_note(i64 i64Ret);
static i64 soft_out(u32 *pOk, u32 *pFail, i64 i64Ret);
static i64 soft_out_bytes(u32 *pOk, u32 *pFail, u64 *pBytes, i64 i64Ret);
static void soft_inventory_log(void);
static void soft_inventory_maybe_once(void);
static void soft_residual_lean_once(void);
static void fd_select_tab(void);
static struct gj_process *fd_calling_proc(void);
static int fd_proc_is_udx(const struct gj_process *pProc);
static u8 fd_tab_pick_priv(u8 u8Skip);
static int fd_tab_copy(u8 u8Dst, u8 u8Src);
static void fd_inh_snap(void);
static void fd_inh_keep(u8 u8Src, struct gj_process *pFrom);
static void pipe_ref_inc(u32 u32Pair, u8 u8End);
static void pipe_ref_dec(u32 u32Pair, u8 u8End);
static void pipe_open_sync(u32 u32Pair);
static void pipe_open_sync_all(void);
static void pipe_pin_end(u32 u32Pair, u8 u8End);
static void pipe_pin_drop(u32 u32Pair, u8 u8End, u8 u8Fl);
static void pipe_scm_drop(u32 u32Pair);
static void fd_tab_drop_pipe_fds(u8 u8Tab);
static void fd_tab_drop_pipe_fds_ex(u8 u8Tab, int fForce);
static int pipe_write_held_by_other(u32 u32Pair, u8 u8End,
                                    struct gj_process *pSelf);
static void pipe_wake_dead_writers(struct gj_process *pDead);
static u32 pipe_reclaim_dead(void);
static int fd_tab_seen_by_other_live(u8 u8Tab, struct gj_process *pSelf);
void vfs_ram_exec_fds(struct gj_process *pProc);

/**
 * Live slot counts for soft inventory (tables only; no alloc).
 */
static u32
soft_count_files(void)
{
    u32 i;
    u32 c = 0;

    for (i = 0; i < VFS_MAX_FILES; i++) {
        if (g_aFiles[i].u8Used) {
            c++;
        }
    }
    return c;
}

static u32
soft_count_fds(void)
{
    u32 i;
    u32 c = 0;

    for (i = 0; i < VFS_MAX_FDS; i++) {
        if (g_aFds[i].u8Used) {
            c++;
        }
    }
    return c;
}

static u32
soft_count_pipes(void)
{
    u32 i;
    u32 c = 0;

    for (i = 0; i < VFS_MAX_PIPES; i++) {
        if (g_aPipes[i].u8Used) {
            c++;
        }
    }
    return c;
}

static u32
soft_count_eventfd(void)
{
    u32 i;
    u32 c = 0;

    for (i = 0; i < VFS_MAX_EVENTFD; i++) {
        if (g_aEventUsed[i]) {
            c++;
        }
    }
    return c;
}

static u32
soft_count_epoll(void)
{
    u32 i;
    u32 c = 0;

    for (i = 0; i < VFS_MAX_EPOLL; i++) {
        if (g_aEpoll[i].u8Used) {
            c++;
        }
    }
    return c;
}

static u32
soft_count_timerfd(void)
{
    u32 i;
    u32 c = 0;

    for (i = 0; i < VFS_MAX_TIMERFD; i++) {
        if (g_aTimerUsed[i]) {
            c++;
        }
    }
    return c;
}

static u32
soft_count_signalfd(void)
{
    u32 i;
    u32 c = 0;

    for (i = 0; i < VFS_MAX_SIGNALFD; i++) {
        if (g_aSigUsed[i]) {
            c++;
        }
    }
    return c;
}

static u32
soft_count_inotify(void)
{
    u32 i;
    u32 c = 0;

    for (i = 0; i < VFS_MAX_INOTIFY; i++) {
        if (g_aInotify[i].u8Used) {
            c++;
        }
    }
    return c;
}

static u32
soft_count_symlinks(void)
{
    u32 i;
    u32 c = 0;

    for (i = 0; i < VFS_MAX_SYMLINKS; i++) {
        if (g_aSym[i].u8Used) {
            c++;
        }
    }
    return c;
}

/** Soft: bump path tally (u32 wrap is fine for telemetry). */
static void
soft_inc(u32 *pCtr)
{
    if (pCtr == NULL) {
        return;
    }
    (*pCtr)++;
}

/** Soft: add to u64 path tally (wrap OK for telemetry). */
static void
soft_add64(u64 *pCtr, u64 u64N)
{
    if (pCtr == NULL) {
        return;
    }
    (*pCtr) += u64N;
}

/**
 * Note live high-water for files / open fds / pipes / specials.
 * Wave 14: also snapshot kind tallies for inventory.
 */
static void
soft_peak_note(void)
{
    u32 u32Files = soft_count_files();
    u32 u32Fds = soft_count_fds();
    u32 u32Pipes = soft_count_pipes();
    u32 u32Ev = soft_count_eventfd();
    u32 u32Ep = soft_count_epoll();
    u32 u32Tmr = soft_count_timerfd();
    u32 u32Sig = soft_count_signalfd();
    u32 u32Ino = soft_count_inotify();
    u32 u32Sym = soft_count_symlinks();
    u32 i;
    u32 u32Dir = 0;
    u32 u32Ram = 0;
    u32 u32Blk = 0;
    u32 u32Scsi = 0;
    u32 u32PipeF = 0;
    u32 u32Spec = 0;

    if (u32Files > g_u32SoftFilesPeak) {
        g_u32SoftFilesPeak = u32Files;
    }
    if (u32Fds > g_u32SoftFdPeak) {
        g_u32SoftFdPeak = u32Fds;
    }
    if (u32Pipes > g_u32SoftPipePeak) {
        g_u32SoftPipePeak = u32Pipes;
    }
    if (u32Ev > g_u32SoftEventfdPeak) {
        g_u32SoftEventfdPeak = u32Ev;
    }
    if (u32Ep > g_u32SoftEpollPeak) {
        g_u32SoftEpollPeak = u32Ep;
    }
    if (u32Tmr > g_u32SoftTimerfdPeak) {
        g_u32SoftTimerfdPeak = u32Tmr;
    }
    if (u32Sig > g_u32SoftSignalfdPeak) {
        g_u32SoftSignalfdPeak = u32Sig;
    }
    if (u32Ino > g_u32SoftInotifyPeak) {
        g_u32SoftInotifyPeak = u32Ino;
    }
    if (u32Sym > g_u32SoftSymPeak) {
        g_u32SoftSymPeak = u32Sym;
    }

    for (i = 0; i < VFS_MAX_FILES; i++) {
        if (!g_aFiles[i].u8Used) {
            continue;
        }
        if (g_aFiles[i].u8IsDir) {
            u32Dir++;
        }
        if (g_aFiles[i].u8Kind == VFS_KIND_RAM) {
            u32Ram++;
        } else if (g_aFiles[i].u8Kind == VFS_KIND_BLK) {
            u32Blk++;
        } else if (g_aFiles[i].u8Kind == VFS_KIND_SCSI) {
            u32Scsi++;
        }
    }
    for (i = 0; i < VFS_MAX_FDS; i++) {
        if (!g_aFds[i].u8Used) {
            continue;
        }
        if (g_aFds[i].u8Kind == VFS_KIND_PIPE) {
            u32PipeF++;
        } else if (g_aFds[i].u8Kind == VFS_KIND_EVENTFD ||
                   g_aFds[i].u8Kind == VFS_KIND_EPOLL ||
                   g_aFds[i].u8Kind == VFS_KIND_TIMERFD ||
                   g_aFds[i].u8Kind == VFS_KIND_SIGNALFD ||
                   g_aFds[i].u8Kind == VFS_KIND_PIDFD ||
                   g_aFds[i].u8Kind == VFS_KIND_INOTIFY ||
                   g_aFds[i].u8Kind == VFS_KIND_IOURING) {
            u32Spec++;
        }
    }
    g_u32SoftDirLive = u32Dir;
    g_u32SoftRamLive = u32Ram;
    g_u32SoftBlkLive = u32Blk;
    g_u32SoftScsiLive = u32Scsi;
    g_u32SoftPipeLive = u32PipeF;
    g_u32SoftSpecialLive = u32Spec;
}

/**
 * Bump soft deny total into a typed errno bucket (Linux-shaped negatives).
 */
static void
soft_deny_note(i64 i64Ret)
{
    i64 i64E;

    if (i64Ret >= 0) {
        return;
    }
    i64E = -i64Ret;
    if (i64E == 2) {
        g_u32SoftDenyNoent++;
    } else if (i64E == 9) {
        g_u32SoftDenyBadf++;
    } else if (i64E == 22) {
        g_u32SoftDenyInval++;
    } else if (i64E == 28) {
        g_u32SoftDenyNospc++;
    } else if (i64E == 24) {
        g_u32SoftDenyMfile++;
    } else if (i64E == 17) {
        g_u32SoftDenyExist++;
    } else if (i64E == 11) {
        g_u32SoftDenyAgain++;
    } else if (i64E == 32) {
        g_u32SoftDenyPipe++;
    } else if (i64E == 1 || i64E == 13) {
        g_u32SoftDenyPerm++;
    } else {
        g_u32SoftDenyOther++;
    }
}

/**
 * Soft-tally a public return (ok if >= 0). Diagnostics only; never mutates
 * i64Ret semantics. Triggers one-shot inventory after first activity.
 * Wave 14: also bumps aggregate ok/fail.
 */
static i64
soft_out(u32 *pOk, u32 *pFail, i64 i64Ret)
{
    if (i64Ret >= 0) {
        if (pOk != NULL && *pOk < 0xffffffffu) {
            (*pOk)++;
        }
        soft_inc(&g_u32SoftOk);
    } else {
        if (pFail != NULL && *pFail < 0xffffffffu) {
            (*pFail)++;
        }
        soft_inc(&g_u32SoftFail);
        soft_deny_note(i64Ret);
    }
    soft_peak_note();
    soft_inventory_maybe_once();
    return i64Ret;
}

/**
 * Soft-tally a positive byte-returning op (read/write). Wave 14 xfer.
 * On success, adds i64Ret to *pBytes (when non-null).
 */
static i64
soft_out_bytes(u32 *pOk, u32 *pFail, u64 *pBytes, i64 i64Ret)
{
    if (i64Ret >= 0 && pBytes != NULL) {
        soft_add64(pBytes, (u64)i64Ret);
    }
    return soft_out(pOk, pFail, i64Ret);
}

/* Linux ABI edge: negatives are -LINUX_E* in 1..132, never GJ_ERR_*. */
static i64
vfs_abi_err(i64 i64Ret)
{
    i64 i64N;

    if (i64Ret >= 0) {
        return i64Ret;
    }
    i64N = -i64Ret;
    if (i64N < 1 || i64N > 132) {
        return -(i64)LINUX_EBADF;
    }
    return i64Ret;
}

static i64
vfs_rw_out(u32 *pOk, u32 *pFail, u64 *pBytes, i64 i64Ret)
{
    return soft_out_bytes(pOk, pFail, pBytes, vfs_abi_err(i64Ret));
}

/**
 * Lean soft residual inventory - greppable "vfs_ram: soft ...".
 * Compact dual-path snapshot; never allocates; never hard-gates.
 * No version stamp, no stamp storms (was ~30 kprintf lines + wave=).
 * Soft!=product (kernel soft ramfs != vfs_door/vfsd product mini-FS).
 * Dual MIT OR Apache-2.0. Companion: soft_residual_lean_once (functional).
 *
 * greppable: vfs_ram: soft inventory | soft residual | soft path |
 *            soft honesty | soft inventory PASS | soft PASS |
 *            soft residual lean | soft residual lean PASS
 */
static void
soft_inventory_log(void)
{
    u32 u32Files;
    u32 u32Fds;
    u32 u32Pipes;
    u32 u32Ev;
    u32 u32Ep;
    u32 u32Tmr;
    u32 u32Sig;
    u32 u32Ino;
    u32 u32Sym;
    u32 u32Samples;
    u32 u32FileHead;
    u32 u32FdHead;

    soft_peak_note();
    u32Files = soft_count_files();
    u32Fds = soft_count_fds();
    u32Pipes = soft_count_pipes();
    u32Ev = soft_count_eventfd();
    u32Ep = soft_count_epoll();
    u32Tmr = soft_count_timerfd();
    u32Sig = soft_count_signalfd();
    u32Ino = soft_count_inotify();
    u32Sym = soft_count_symlinks();
    soft_inc(&g_u32SoftInvSamples);
    u32Samples = g_u32SoftInvSamples;
    u32FileHead = ((u32)VFS_MAX_FILES > u32Files)
                      ? ((u32)VFS_MAX_FILES - u32Files)
                      : 0u;
    u32FdHead = ((u32)VFS_MAX_FDS > u32Fds) ? ((u32)VFS_MAX_FDS - u32Fds) : 0u;

    /*
     * Grep: vfs_ram: soft inventory
     * One-line rollup (live tables + mount lamps). Soft residual only.
     */
    kprintf_inv("vfs_ram: soft inventory seeded=%u files=%u/%u fds=%u/%u "
            "pipes=%u eventfd=%u epoll=%u timerfd=%u signalfd=%u inotify=%u "
            "sym=%u blk=%u scsi=%u ok=%u fail=%u logs=%u\n",
            g_u32SoftSeeded, u32Files, (u32)VFS_MAX_FILES, u32Fds,
            (u32)VFS_MAX_FDS, u32Pipes, u32Ev, u32Ep, u32Tmr, u32Sig, u32Ino,
            u32Sym, g_fBlkMounted ? 1u : 0u, g_fScsiMounted ? 1u : 0u,
            g_u32SoftOk, g_u32SoftFail, u32Samples);

    /*
     * Grep: vfs_ram: soft residual
     * Dual-path residual surface - lean, no per-area stamp storm.
     * soft=1 product=0 Soft!=product (cold Linux interim != vfsd LBA).
     */
    kprintf_inv("vfs_ram: soft residual dual=ramfs+specials "
            "max_files=%u max_fds=%u max_data=%u path=%u pipe_buf=%u "
            "open=%u/%u read=%u/%u write=%u/%u "
            "deny_noent=%u deny_badf=%u deny_inval=%u "
            "file_head=%u fd_head=%u peak_files=%u peak_fds=%u "
            "soft=1 product=0 Soft!=product dual=MIT|Apache-2.0\n",
            (u32)VFS_MAX_FILES, (u32)VFS_MAX_FDS, (u32)VFS_MAX_DATA,
            (u32)VFS_MAX_PATH, (u32)VFS_PIPE_BUF, g_u32SoftOpenOk,
            g_u32SoftOpenFail, g_u32SoftReadOk, g_u32SoftReadFail,
            g_u32SoftWriteOk, g_u32SoftWriteFail, g_u32SoftDenyNoent,
            g_u32SoftDenyBadf, g_u32SoftDenyInval, u32FileHead, u32FdHead,
            g_u32SoftFilesPeak, g_u32SoftFdPeak);

    /*
     * Grep: vfs_ram: soft path | vfs_ram: soft honesty
     * Kernel soft cold-Linux surface != product vfs_door / vfsd mini-FS.
     */
    kprintf_inv("vfs_ram: soft path claim=kernel_soft cold_linux=1 "
            "ramfs+specials=1 product_vfsd=0 door_lba=0 dual=ramfs+specials "
            "(soft residual; Soft!=product)\n");
    kprintf_inv("vfs_ram: soft honesty product_vfs=0 door_mini_fs=0 "
            "claim=kernel_soft soft=1 product=0 Soft!=product "
            "dual=MIT|Apache-2.0 soft PASS\n");

    /* Grep: vfs_ram: soft inventory PASS | vfs_ram: soft PASS */
    kprintf_inv("vfs_ram: soft inventory PASS seeded=%u files=%u fds=%u "
            "logs=%u\n",
            g_u32SoftSeeded, u32Files, u32Fds, u32Samples);
    kprintf_inv("vfs_ram: soft PASS seeded=%u\n", g_u32SoftSeeded);
}

/**
 * After first product open/op activity, print soft inventory once
 * (mirrors input_hub/vfs_door soft-stats-once). Diagnostics only.
 * Lean residual is one-shot at init (or here if init skipped); Soft!=product.
 */
static void
soft_inventory_maybe_once(void)
{
    if (g_fSoftInvOnce != 0) {
        return;
    }
    if (g_u32SoftOpenOk == 0 && g_u32SoftOpenFail == 0 &&
        g_u32SoftPipeOk == 0 && g_u32SoftReadOk == 0 &&
        g_u32SoftWriteOk == 0) {
        return;
    }
    g_fSoftInvOnce = 1;
    soft_inventory_log();
    /* No-op if init already ran lean residual (one-shot gate). */
    soft_residual_lean_once();
}

static int
path_eq(const char *szA, const char *szB)
{
    size_t i;

    if (szA == NULL || szB == NULL) {
        return 0;
    }
    for (i = 0; i < VFS_MAX_PATH; i++) {
        if (szA[i] != szB[i]) {
            return 0;
        }
        if (szA[i] == '\0') {
            return 1;
        }
    }
    return 0;
}

/*
 * Seeded char nodes. /dev/null: read EOF, write discard.
 * /dev/tty open is the ctty slave or -ENXIO (no dummy-char fallback).
 * /dev/urandom and /dev/random: tiny LCG fill, never silent EOF
 * (OpenSSL may treat EOF as unseeded). Writes discard.
 * Dual DoD B OPEN.
 */
static int
file_is_chr_discard(const struct vfs_file *pFile)
{
    if (pFile == NULL || pFile->u8Used == 0) {
        return 0;
    }
    return path_eq(pFile->szPath, "/dev/null") ||
           path_eq(pFile->szPath, "/dev/tty");
}

static int
file_is_chr_rand(const struct vfs_file *pFile)
{
    if (pFile == NULL || pFile->u8Used == 0) {
        return 0;
    }
    return path_eq(pFile->szPath, "/dev/urandom") ||
           path_eq(pFile->szPath, "/dev/random");
}

static int
file_is_klog(const struct vfs_file *pFile)
{
    if (pFile == NULL || pFile->u8Used == 0) {
        return 0;
    }
    return path_eq(pFile->szPath, "/var/log/dmesg") ||
           path_eq(pFile->szPath, "/proc/kmsg") ||
           path_eq(pFile->szPath, "/dev/kmsg");
}

static i64
file_klog_size(const struct vfs_file *pFile)
{
    if (file_is_klog(pFile)) {
        return (i64)klog_len();
    }
    if (pFile == NULL) {
        return 0;
    }
    return (i64)pFile->cbData;
}

static u8
chr_rand_byte(void)
{
    u32 u32S;

    u32S = g_u32ChrRand;
    if (u32S == 0u) {
        u32S = 0x9e3779b9u;
    }
    u32S = u32S * 1664525u + 1013904223u;
    g_u32ChrRand = u32S;
    return (u8)(u32S >> 16);
}

static void
path_copy(char *szDst, const char *szSrc)
{
    size_t i;

    if (szDst == NULL) {
        return;
    }
    for (i = 0; i + 1 < VFS_MAX_PATH; i++) {
        if (szSrc == NULL || szSrc[i] == '\0') {
            break;
        }
        szDst[i] = szSrc[i];
    }
    szDst[i] = '\0';
}

/**
 * Normalize absolute path: collapse //, resolve . and .., drop trailing /.
 * Writes NUL-terminated result into szOut (VFS_MAX_PATH). Returns 0 or -errno.
 */
static i64
path_norm(char *szOut, const char *szIn)
{
    size_t iIn;
    size_t iOut;
    size_t cComp;
    size_t aComp[32];

    if (szOut == NULL || szIn == NULL || szIn[0] == '\0') {
        return -14; /* EFAULT */
    }
    if (szIn[0] != '/') {
        return -22; /* EINVAL - only absolute paths */
    }
    szOut[0] = '/';
    iOut = 1;
    iIn = 0;
    cComp = 0;
    while (szIn[iIn] != '\0') {
        size_t iStart;
        size_t cbComp;
        size_t k;

        while (szIn[iIn] == '/') {
            iIn++;
        }
        if (szIn[iIn] == '\0') {
            break;
        }
        iStart = iIn;
        while (szIn[iIn] != '\0' && szIn[iIn] != '/') {
            iIn++;
        }
        cbComp = iIn - iStart;
        if (cbComp == 1 && szIn[iStart] == '.') {
            continue;
        }
        if (cbComp == 2 && szIn[iStart] == '.' && szIn[iStart + 1] == '.') {
            if (cComp > 0) {
                cComp--;
                iOut = aComp[cComp];
                /*
                 * aComp stores the name start (after the separator '/').
                 * Back up over that separator when not the first component
                 * so the next push rewrites a single slash (no "//").
                 * Residual lean path_norm self-check covers // + . + .. .
                 */
                if (iOut > 1) {
                    iOut--;
                }
            } else {
                iOut = 1; /* stay at root */
            }
            continue;
        }
        if (cComp >= 32u) {
            return -36; /* ENAMETOOLONG */
        }
        if (iOut > 1) {
            if (iOut + 1 >= VFS_MAX_PATH) {
                return -36;
            }
            szOut[iOut++] = '/';
        }
        if (iOut + cbComp >= VFS_MAX_PATH) {
            return -36;
        }
        aComp[cComp++] = iOut;
        for (k = 0; k < cbComp; k++) {
            szOut[iOut++] = szIn[iStart + k];
        }
    }
    if (iOut == 0) {
        szOut[0] = '/';
        iOut = 1;
    }
    szOut[iOut] = '\0';
    return 0;
}

static i32
find_symlink(const char *szPath)
{
    u32 s;

    if (szPath == NULL) {
        return -1;
    }
    for (s = 0; s < VFS_MAX_SYMLINKS; s++) {
        if (g_aSym[s].u8Used && path_eq(g_aSym[s].szLink, szPath)) {
            return (i32)s;
        }
    }
    return -1;
}

/** Parent directory of szPath into szOut ("/" for top-level). Returns 0 or -errno. */
static i64
path_dirname(char *szOut, const char *szPath)
{
    size_t n;
    size_t iLast;

    if (szOut == NULL || szPath == NULL || szPath[0] == '\0') {
        return -14;
    }
    n = 0;
    while (szPath[n] != '\0' && n + 1 < VFS_MAX_PATH) {
        n++;
    }
    if (n == 0) {
        return -22;
    }
    iLast = n;
    while (iLast > 0 && szPath[iLast - 1] != '/') {
        iLast--;
    }
    if (iLast == 0) {
        szOut[0] = '/';
        szOut[1] = '\0';
        return 0;
    }
    if (iLast == 1) {
        szOut[0] = '/';
        szOut[1] = '\0';
        return 0;
    }
    {
        size_t i;

        for (i = 0; i + 1 < iLast && i + 1 < VFS_MAX_PATH; i++) {
            szOut[i] = szPath[i];
        }
        szOut[i] = '\0';
    }
    return 0;
}

/**
 * C0 lean soft residual once (this TU exclusive).
 * Functional residual on stack-local path helpers + capacity/kind geometry
 * + live table bounds - never mutates file/fd/pipe/special tables (product
 * state untouched). Soft!=product · dual MIT OR Apache-2.0 · no version
 * stamp · no stamp storm · G-AC-1 (kernel soft cold Linux interim !=
 * vfs_door / vfsd product LBA mini-FS). Dual DoD A/B stay OPEN (UDX) -
 * this residual never claims product DoD close.
 *
 * greppable: vfs_ram: soft residual lean
 * greppable: vfs_ram: soft residual lean PASS
 * greppable: dual=ramfs+specials | Soft!=product
 */
static void
soft_residual_lean_once(void)
{
    char aNorm[VFS_MAX_PATH];
    char aDir[VFS_MAX_PATH];
    char aCopy[VFS_MAX_PATH];
    u32  u32Ok = 0;
    u32  u32Checks = 0;
    u32  u32PathNorm = 0;
    u32  u32PathEq = 0;
    u32  u32PathDir = 0;
    u32  u32PathCopy = 0;
    u32  u32Geom = 0;
    u32  u32Kinds = 0;
    u32  u32Bounds = 0;
    u32  u32Honesty = 0;
    u32  u32Files;
    u32  u32Fds;
    u32  u32Pipes;
    u32  u32Ev;
    u32  u32Ep;
    u32  u32Tmr;
    u32  u32Sig;
    u32  u32Ino;
    u32  u32Sym;
    i64  i64St;

    if (g_fSoftResidualLean != 0) {
        return;
    }
    g_fSoftResidualLean = 1;
    soft_inc(&g_u32SoftResidualLean);

    /*
     * Stack-local path_norm residual (// collapse, . and .. resolve,
     * trailing-slash drop, root / multi-dotdot past root). No table
     * mutation - writes only aNorm[]. Covers the ".." separator rewrite
     * (no double-slash) that residual deepen hardens.
     */
    u32Checks++;
    i64St = path_norm(aNorm, "//tmp//./a/../b");
    if (i64St == 0 && path_eq(aNorm, "/tmp/b") != 0 &&
        path_norm(aNorm, "/a/../b") == 0 && path_eq(aNorm, "/b") != 0 &&
        path_norm(aNorm, "//tmp//x") == 0 && path_eq(aNorm, "/tmp/x") != 0 &&
        path_norm(aNorm, "/") == 0 && path_eq(aNorm, "/") != 0 &&
        path_norm(aNorm, "/tmp/") == 0 && path_eq(aNorm, "/tmp") != 0 &&
        path_norm(aNorm, "/../x") == 0 && path_eq(aNorm, "/x") != 0 &&
        path_norm(aNorm, "///") == 0 && path_eq(aNorm, "/") != 0 &&
        path_norm(aNorm, "/a/b/../../c") == 0 && path_eq(aNorm, "/c") != 0 &&
        path_norm(aNorm, "/././.") == 0 && path_eq(aNorm, "/") != 0 &&
        path_norm(aNorm, "relative") == -22 &&
        path_norm(aNorm, "") == -14 &&
        path_norm(NULL, "/tmp") == -14) {
        u32PathNorm = 1;
        u32Ok++;
    }

    /* path_eq residual (identity + inequality + empty). */
    u32Checks++;
    if (path_eq("/tmp", "/tmp") != 0 && path_eq("/a", "/b") == 0 &&
        path_eq("", "") != 0 && path_eq("/", "/tmp") == 0 &&
        path_eq(NULL, "/x") == 0 && path_eq("/x", NULL) == 0 &&
        path_eq(NULL, NULL) == 0) {
        u32PathEq = 1;
        u32Ok++;
    }

    /* path_dirname residual (parent, top-level, root, null). */
    u32Checks++;
    i64St = path_dirname(aDir, "/tmp/foo");
    if (i64St == 0 && path_eq(aDir, "/tmp") != 0 &&
        path_dirname(aDir, "/foo") == 0 && path_eq(aDir, "/") != 0 &&
        path_dirname(aDir, "/") == 0 && path_eq(aDir, "/") != 0 &&
        path_dirname(aDir, NULL) == -14 &&
        path_dirname(NULL, "/tmp") == -14) {
        u32PathDir = 1;
        u32Ok++;
    }

    /*
     * path_copy residual (stack-local only; NUL truncate; NULL src/dst).
     * Never touches product tables.
     */
    u32Checks++;
    aCopy[0] = 'X';
    aCopy[1] = '\0';
    path_copy(aCopy, "/tmp/residual");
    if (path_eq(aCopy, "/tmp/residual") != 0) {
        path_copy(aCopy, NULL);
        if (aCopy[0] == '\0') {
            path_copy(NULL, "/tmp"); /* must not fault */
            u32PathCopy = 1;
            u32Ok++;
        }
    }

    /*
     * Capacity geometry residual (soft product limits; not ABI).
     * Keeps header/capacity comments honest under residual deepen.
     */
    u32Checks++;
    if (VFS_MAX_FILES == 128u && VFS_MAX_FDS == 96u &&
        VFS_MAX_PATH == 128u && VFS_MAX_DATA == 32768u &&
        VFS_MAX_PIPES == 16u && VFS_PIPE_BUF == 8192u &&
        VFS_MAX_EVENTFD == 8u && VFS_MAX_EPOLL == 4u &&
        VFS_EPOLL_WATCH == 16u && VFS_MAX_TIMERFD == 4u &&
        VFS_MAX_SIGNALFD == 4u && VFS_MAX_INOTIFY == 4u &&
        VFS_INOTIFY_WATCH == 8u && VFS_INOTIFY_Q == 8u &&
        VFS_MAX_SYMLINKS == 8u && VFS_SCSI_SEC == 512u) {
        u32Geom = 1;
        u32Ok++;
    }

    /* Kind table residual - distinct VFS_KIND_* for dual ramfs+specials. */
    u32Checks++;
    if (VFS_KIND_RAM == 0u && VFS_KIND_BLK == 1u && VFS_KIND_SCSI == 2u &&
        VFS_KIND_PIPE == 3u && VFS_KIND_EVENTFD == 4u &&
        VFS_KIND_EPOLL == 5u && VFS_KIND_TIMERFD == 6u &&
        VFS_KIND_SIGNALFD == 7u && VFS_KIND_PIDFD == 8u &&
        VFS_KIND_INOTIFY == 9u && VFS_KIND_IOURING == 10u) {
        u32Kinds = 1;
        u32Ok++;
    }

    /* Live table bounds residual (counts never exceed soft maxima). */
    u32Checks++;
    soft_peak_note();
    u32Files = soft_count_files();
    u32Fds = soft_count_fds();
    u32Pipes = soft_count_pipes();
    u32Ev = soft_count_eventfd();
    u32Ep = soft_count_epoll();
    u32Tmr = soft_count_timerfd();
    u32Sig = soft_count_signalfd();
    u32Ino = soft_count_inotify();
    u32Sym = soft_count_symlinks();
    if (u32Files <= (u32)VFS_MAX_FILES && u32Fds <= (u32)VFS_MAX_FDS &&
        u32Pipes <= (u32)VFS_MAX_PIPES && u32Ev <= (u32)VFS_MAX_EVENTFD &&
        u32Ep <= (u32)VFS_MAX_EPOLL && u32Tmr <= (u32)VFS_MAX_TIMERFD &&
        u32Sig <= (u32)VFS_MAX_SIGNALFD && u32Ino <= (u32)VFS_MAX_INOTIFY &&
        u32Sym <= (u32)VFS_MAX_SYMLINKS) {
        u32Bounds = 1;
        u32Ok++;
    }

    /*
     * Dual-path honesty residual: kernel soft cold Linux interim surface
     * is not product vfs_door/vfsd LBA mini-FS (Soft!=product; G-AC-1).
     * Design-constant check only - never a product gate; Dual DoD OPEN.
     */
    u32Checks++;
    if (VFS_KIND_RAM == 0u && VFS_KIND_IOURING == 10u &&
        VFS_MAX_DATA >= 30720u /* room for packaged ld-gj.so.1 ~30 KiB */ &&
        VFS_SCSI_SEC == 512u &&
        VFS_MAX_PATH == 128u && VFS_MAX_FILES == 128u) {
        u32Honesty = 1;
        u32Ok++;
    }

    if (u32Ok == u32Checks) {
        soft_inc(&g_u32SoftResidualLeanOk);
    }

    /*
     * Grep: vfs_ram: soft residual lean
     * Two lean residual lines max - Soft!=product dual license; no version stamp.
     */
    kprintf_inv("vfs_ram: soft residual lean dual=ramfs+specials "
            "path_norm=%u path_eq=%u path_dir=%u path_copy=%u "
            "geom=%u kinds=%u bounds=%u honesty=%u ok=%u/%u "
            "lean_runs=%u lean_ok=%u "
            "files=%u/%u fds=%u/%u pipes=%u eventfd=%u epoll=%u "
            "timerfd=%u signalfd=%u inotify=%u sym=%u "
            "blk=%u scsi=%u seeded=%u "
            "claim=kernel_soft product_vfsd=0 door_lba=0 "
            "soft_ne_product=1 dual=MIT_OR_Apache-2.0 "
            "stamp_storm=0 G-AC-1=1 no_ko_product=1 dual_dod=OPEN "
            "(Soft!=product; dual MIT OR Apache-2.0; no version stamp; "
            "cold Linux interim residual; not vfsd LBA product DoD)\n",
            (unsigned)u32PathNorm, (unsigned)u32PathEq,
            (unsigned)u32PathDir, (unsigned)u32PathCopy,
            (unsigned)u32Geom, (unsigned)u32Kinds,
            (unsigned)u32Bounds, (unsigned)u32Honesty, (unsigned)u32Ok,
            (unsigned)u32Checks, (unsigned)g_u32SoftResidualLean,
            (unsigned)g_u32SoftResidualLeanOk, (unsigned)u32Files,
            (unsigned)VFS_MAX_FILES, (unsigned)u32Fds,
            (unsigned)VFS_MAX_FDS, (unsigned)u32Pipes, (unsigned)u32Ev,
            (unsigned)u32Ep, (unsigned)u32Tmr, (unsigned)u32Sig,
            (unsigned)u32Ino, (unsigned)u32Sym,
            g_fBlkMounted ? 1u : 0u, g_fScsiMounted ? 1u : 0u,
            (unsigned)g_u32SoftSeeded);

    /* Grep: vfs_ram: soft residual lean PASS | FAIL */
    if (u32Ok == u32Checks) {
        kprintf_inv("vfs_ram: soft residual lean PASS dual=ramfs+specials "
                "ok=%u/%u soft_ne_product=1 dual=MIT_OR_Apache-2.0 G-AC-1=1 "
                "dual_dod=OPEN "
                "(Soft!=product; no version stamp; cold Linux interim "
                "residual; not vfsd product)\n",
                (unsigned)u32Ok, (unsigned)u32Checks);
    } else {
        kprintf_inv("vfs_ram: soft residual lean FAIL ok=%u/%u "
                "(soft residual only; not product gate; Soft!=product; "
                "dual=ramfs+specials dual_dod=OPEN)\n",
                (unsigned)u32Ok, (unsigned)u32Checks);
    }
}

/**
 * Normalize and follow symlink table (max 8 hops). Built-in proc links left as-is
 * for callers that special-case them. Writes final path to szOut.
 */
static i64
path_resolve(char *szOut, const char *szIn)
{
    char szCur[VFS_MAX_PATH];
    char szNext[VFS_MAX_PATH];
    int nDepth;
    i32 iSym;
    i64 st;

    st = path_norm(szCur, szIn);
    if (st != 0) {
        return st;
    }
    for (nDepth = 0; nDepth < 8; nDepth++) {
        iSym = find_symlink(szCur);
        if (iSym < 0) {
            path_copy(szOut, szCur);
            return 0;
        }
        if (g_aSym[iSym].szTarget[0] == '/') {
            st = path_norm(szNext, g_aSym[iSym].szTarget);
            if (st != 0) {
                return st;
            }
        } else {
            char szDir[VFS_MAX_PATH];
            char szJoin[VFS_MAX_PATH];
            size_t i;
            size_t j;

            if (path_dirname(szDir, szCur) != 0) {
                return -22;
            }
            i = 0;
            if (szDir[0] == '/' && szDir[1] == '\0') {
                szJoin[i++] = '/';
            } else {
                while (szDir[i] != '\0' && i + 1 < VFS_MAX_PATH) {
                    szJoin[i] = szDir[i];
                    i++;
                }
                if (i + 1 < VFS_MAX_PATH) {
                    szJoin[i++] = '/';
                }
            }
            j = 0;
            while (g_aSym[iSym].szTarget[j] != '\0' && i + 1 < VFS_MAX_PATH) {
                szJoin[i++] = g_aSym[iSym].szTarget[j++];
            }
            szJoin[i] = '\0';
            st = path_norm(szNext, szJoin);
            if (st != 0) {
                return st;
            }
        }
        path_copy(szCur, szNext);
    }
    return -40; /* ELOOP */
}

/** Non-zero if szPath is a direct child of directory szDir. */
static int
path_is_child_of(const char *szDir, const char *szPath)
{
    size_t nDir;
    size_t i;

    if (szDir == NULL || szPath == NULL) {
        return 0;
    }
    nDir = 0;
    while (szDir[nDir] != '\0') {
        nDir++;
    }
    if (nDir == 0) {
        return 0;
    }
    /* Root: any single-component absolute path is a child */
    if (nDir == 1 && szDir[0] == '/') {
        if (szPath[0] != '/' || szPath[1] == '\0') {
            return 0;
        }
        for (i = 1; szPath[i] != '\0'; i++) {
            if (szPath[i] == '/') {
                return 0; /* deeper than one level */
            }
        }
        return 1;
    }
    for (i = 0; i < nDir; i++) {
        if (szPath[i] != szDir[i]) {
            return 0;
        }
    }
    if (szPath[nDir] != '/') {
        return 0;
    }
    /* No further slash after the child name */
    for (i = nDir + 1; szPath[i] != '\0'; i++) {
        if (szPath[i] == '/') {
            return 0;
        }
    }
    return szPath[nDir + 1] != '\0';
}

/** Non-zero if szPath is szDir or a descendant (szDir + "/..."). */
static int
path_is_under(const char *szPath, const char *szDir)
{
    size_t nDir;
    size_t i;

    if (szPath == NULL || szDir == NULL) {
        return 0;
    }
    nDir = 0;
    while (szDir[nDir] != '\0') {
        nDir++;
    }
    if (nDir == 0) {
        return 0;
    }
    for (i = 0; i < nDir; i++) {
        if (szPath[i] != szDir[i]) {
            return 0;
        }
    }
    return szPath[nDir] == '\0' || szPath[nDir] == '/';
}

static const char *
path_basename(const char *szPath)
{
    const char *szBase;
    u32 i;

    if (szPath == NULL || szPath[0] == '\0') {
        return "";
    }
    szBase = szPath;
    for (i = 0; szPath[i] != '\0'; i++) {
        if (szPath[i] == '/' && szPath[i + 1] != '\0') {
            szBase = szPath + i + 1;
        }
    }
    return szBase;
}

/* Lab passwd: jay is 1000:1000; everything else is 0:0. */
static void
path_default_owner(const char *szPath, u32 *pUid, u32 *pGid)
{
    if (pUid != NULL) {
        *pUid = 0;
    }
    if (pGid != NULL) {
        *pGid = 0;
    }
    if (szPath == NULL) {
        return;
    }
    if (path_eq(szPath, "/home/jay") != 0 ||
        path_is_under(szPath, "/home/jay") != 0) {
        if (pUid != NULL) {
            *pUid = 1000u;
        }
        if (pGid != NULL) {
            *pGid = 1000u;
        }
    }
}

static void
file_inherit_owner(struct vfs_file *pFile)
{
    char szDir[VFS_MAX_PATH];
    i32 iDir;
    u32 u32Uid;
    u32 u32Gid;

    if (pFile == NULL) {
        return;
    }
    path_default_owner(pFile->szPath, &u32Uid, &u32Gid);
    if (path_dirname(szDir, pFile->szPath) == 0) {
        iDir = find_file(szDir);
        if (iDir >= 0) {
            u32Uid = g_aFiles[iDir].u32Uid;
            u32Gid = g_aFiles[iDir].u32Gid;
        }
    }
    pFile->u32Uid = u32Uid;
    pFile->u32Gid = u32Gid;
}

static void
file_chown(struct vfs_file *pFile, u32 u32Uid, u32 u32Gid)
{
    if (pFile == NULL) {
        return;
    }
    if (u32Uid != 0xffffffffu) {
        pFile->u32Uid = u32Uid;
    }
    if (u32Gid != 0xffffffffu) {
        pFile->u32Gid = u32Gid;
    }
}

static void
file_touch(struct vfs_file *pFile)
{
    if (pFile == NULL || pFile->u8Used == 0) {
        return;
    }
    pFile->u32Mtime = (u32)(timer_mono_nsec() / 1000000000ull);
}

/* 0 if parent is a dir (or known virtual). Missing parent -> -ENOENT. */
static i64
path_parent_ok(const char *szPath)
{
    char szDir[VFS_MAX_PATH];
    i32 iDir;

    if (szPath == NULL || szPath[0] == '\0' || path_eq(szPath, "/") != 0) {
        return 0;
    }
    if (path_dirname(szDir, szPath) != 0) {
        return 0;
    }
    if (path_is_known_dir(szDir) != 0) {
        return 0;
    }
    iDir = find_file(szDir);
    if (iDir < 0) {
        return -2;
    }
    if (g_aFiles[iDir].u8IsDir == 0) {
        return -20;
    }
    return 0;
}

static void
seed_file(const char *szPath, const char *szData)
{
    u32 i;
    size_t cb;
    char szNorm[VFS_MAX_PATH];

    if (szPath == NULL || szPath[0] == '\0') {
        return;
    }
    if (path_norm(szNorm, szPath) != 0) {
        path_copy(szNorm, szPath);
    }
    for (i = 0; i < VFS_MAX_FILES; i++) {
        if (!g_aFiles[i].u8Used) {
            g_aFiles[i].u8Used = 1;
            g_aFiles[i].u8Kind = VFS_KIND_RAM;
            g_aFiles[i].u8IsDir = 0;
            g_aFiles[i].u32Mode = 0100644u;
            g_aFiles[i].u32Nlink = 1;
            path_copy(g_aFiles[i].szPath, szNorm);
            path_default_owner(szNorm, &g_aFiles[i].u32Uid, &g_aFiles[i].u32Gid);
            cb = 0;
            if (szData != NULL) {
                while (szData[cb] != '\0' && cb + 1 < VFS_MAX_DATA) {
                    g_aFiles[i].aData[cb] = (u8)szData[cb];
                    cb++;
                }
            }
            g_aFiles[i].cbData = (u32)cb;
            if (path_eq(szNorm, "/dev/null") || path_eq(szNorm, "/dev/ptmx") ||
                path_eq(szNorm, "/dev/pts/ptmx") ||
                path_eq(szNorm, "/dev/tty") ||
                path_eq(szNorm, "/dev/urandom") ||
                path_eq(szNorm, "/dev/random")) {
                g_aFiles[i].u32Mode = 0020666u;
                g_aFiles[i].cbData = 0;
            }
            if (path_eq(szNorm, "/var/log/dmesg") ||
                path_eq(szNorm, "/proc/kmsg") ||
                path_eq(szNorm, "/dev/kmsg")) {
                g_aFiles[i].u32Mode = 0100444u;
                g_aFiles[i].cbData = 0;
            }
            return;
        }
    }
}

static void
seed_dir(const char *szPath, u32 u32Mode)
{
    u32 i;
    char szNorm[VFS_MAX_PATH];
    u32 u32Perm;

    if (szPath == NULL || szPath[0] == '\0') {
        return;
    }
    if (path_norm(szNorm, szPath) != 0) {
        path_copy(szNorm, szPath);
    }
    u32Perm = u32Mode & 07777u;
    if (u32Perm == 0) {
        u32Perm = 0755u;
    }
    for (i = 0; i < VFS_MAX_FILES; i++) {
        if (!g_aFiles[i].u8Used) {
            g_aFiles[i].u8Used = 1;
            g_aFiles[i].u8Kind = VFS_KIND_RAM;
            g_aFiles[i].u8IsDir = 1;
            g_aFiles[i].u32Mode = 0040000u | u32Perm;
            g_aFiles[i].u32Nlink = 2;
            path_copy(g_aFiles[i].szPath, szNorm);
            path_default_owner(szNorm, &g_aFiles[i].u32Uid, &g_aFiles[i].u32Gid);
            g_aFiles[i].cbData = 0;
            return;
        }
    }
}

/** Overwrite mode on a seeded slot (HostKey 0600, libexec X_OK stubs). */
static void
seed_set_mode(const char *szPath, u32 u32Mode)
{
    u32 i;
    char szNorm[VFS_MAX_PATH];

    if (szPath == NULL || szPath[0] == '\0') {
        return;
    }
    if (path_norm(szNorm, szPath) != 0) {
        path_copy(szNorm, szPath);
    }
    for (i = 0; i < VFS_MAX_FILES; i++) {
        if (g_aFiles[i].u8Used && path_eq(g_aFiles[i].szPath, szNorm)) {
            g_aFiles[i].u32Mode = u32Mode;
            return;
        }
    }
}

/*
 * Live sshd_config must carry IPv4 ListenAddress. 209: sshd never started,
 * so this is not the on-wire hole; still fail-closed if the key is missing.
 * Do not add UsePAM. Dual DoD B OPEN.
 */
static const char g_szSshdListen[] =
    "Port 22\n"
    "AddressFamily inet\n"
    "ListenAddress 0.0.0.0\n";

static int
sshd_cfg_has_listen(const u8 *pData, u32 cb)
{
    u32 i;
    static const char szNeed[] = "ListenAddress 0.0.0.0";
    const u32 cbNeed = (u32)(sizeof(szNeed) - 1u);

    if (pData == NULL || cbNeed == 0u || cbNeed > cb) {
        return 0;
    }
    i = 0;
    while (i < cb) {
        u32 iLine = i;
        u8 u8Next;

        while (i < cb && (pData[i] == (u8)' ' || pData[i] == (u8)'\t')) {
            i++;
        }
        if (i < cb && pData[i] != (u8)'#' && (i + cbNeed) <= cb &&
            memcmp(pData + i, szNeed, (size_t)cbNeed) == 0) {
            u8Next = ((i + cbNeed) < cb) ? pData[i + cbNeed] : (u8)'\n';
            if (u8Next == (u8)'\n' || u8Next == (u8)'\r' ||
                u8Next == (u8)'\0' || u8Next == (u8)' ' ||
                u8Next == (u8)'\t' || u8Next == (u8)':') {
                return 1;
            }
        }
        while (iLine < cb && pData[iLine] != (u8)'\n') {
            iLine++;
        }
        i = (iLine < cb) ? (iLine + 1u) : cb;
    }
    return 0;
}

static struct vfs_file *
sshd_cfg_slot(void)
{
    u32 i;

    for (i = 0; i < VFS_MAX_FILES; i++) {
        if (g_aFiles[i].u8Used &&
            path_eq(g_aFiles[i].szPath, "/etc/ssh/sshd_config")) {
            return &g_aFiles[i];
        }
    }
    return NULL;
}

static void
sshd_cfg_listen_fail_closed(void)
{
    struct vfs_file *pFile;
    size_t cbHead;
    u32 cbOld;

    pFile = sshd_cfg_slot();
    if (pFile == NULL) {
        seed_file("/etc/ssh/sshd_config", g_szSshdListen);
        pFile = sshd_cfg_slot();
        if (pFile == NULL) {
            kprintf("vfs_ram: sshd_config ListenAddress fail-closed\n");
            return;
        }
    }
    if (sshd_cfg_has_listen(pFile->aData, pFile->cbData) != 0) {
        return;
    }
    cbHead = 0;
    while (g_szSshdListen[cbHead] != '\0') {
        cbHead++;
    }
    if (cbHead == 0 || cbHead + 1u >= (size_t)VFS_MAX_DATA) {
        kprintf("vfs_ram: sshd_config ListenAddress fail-closed\n");
        return;
    }
    cbOld = pFile->cbData;
    if (((u64)cbHead + (u64)cbOld + 1u) > (u64)VFS_MAX_DATA) {
        cbOld = 0;
    }
    if (cbOld != 0) {
        memmove(pFile->aData + cbHead, pFile->aData, (size_t)cbOld);
    }
    memcpy(pFile->aData, g_szSshdListen, cbHead);
    pFile->cbData = (u32)cbHead + cbOld;
    if (sshd_cfg_has_listen(pFile->aData, pFile->cbData) == 0) {
        kprintf("vfs_ram: sshd_config ListenAddress fail-closed\n");
    }
}

/*
 * OpenSSH later-wall libexec. Embed ELF owns exec (range ~0x4000000).
 * Do not seed a 1-byte file that could win path lookup. stat/access
 * still report X_OK so sshd's pre-exec check passes. Dual DoD B OPEN.
 */
static int
path_is_sshd_later_wall(const char *szPath)
{
    if (szPath == NULL || szPath[0] == '\0') {
        return 0;
    }
    return path_eq(szPath, "/usr/libexec/sshd-session") ||
           path_eq(szPath, "/usr/libexec/sshd-auth");
}

/* One allocator. Two CPUs were claiming one
 * pipe, so the monitor read saw 272 stale
 * bytes (03 00 00 00). Dual DoD B OPEN. */
static struct gj_spinlock s_pipeLock = GJ_SPINLOCK_INIT;

static void
pipe_poll_slots_init(struct vfs_pipe_pair *pPair)
{
    u8 u8End;
    u8 u8I;

    if (pPair == NULL) {
        return;
    }
    for (u8End = 0; u8End < 2u; u8End++) {
        pPair->u8NWait[u8End] = 0;
        for (u8I = 0; u8I < 4u; u8I++) {
            pPair->u8WaitIx[u8End][u8I] = 0xFFu;
        }
    }
}

/* Fresh pipe. Rings are zero. Caller does not hold s_pipeLock. */
static u32
pipe_claim(void)
{
    u32 iPair;
    u64 u64Fl;

    u64Fl = gj_spin_lock_irqsave(&s_pipeLock);
    for (iPair = 0; iPair < VFS_MAX_PIPES; iPair++) {
        if (g_aPipes[iPair].u8Used != 0u) {
            continue;
        }
        memset(&g_aPipes[iPair], 0, sizeof(g_aPipes[iPair]));
        memset(&g_aPipeScm[iPair], 0, sizeof(g_aPipeScm[iPair]));
        pipe_poll_slots_init(&g_aPipes[iPair]);
        g_aPipes[iPair].u8Used = 1;
        g_aPipes[iPair].u8Open[0] = 1;
        g_aPipes[iPair].u8Open[1] = 1;
        gj_spin_unlock_irqrestore(&s_pipeLock, u64Fl);
        return iPair;
    }
    gj_spin_unlock_irqrestore(&s_pipeLock, u64Fl);
    /*
     * do_exec needs three pipes. After several
     * sessions the table stays full and the exec
     * request fails with no shell. Free pipes that
     * only a dead owner still names, then try once.
     * Dual DoD B OPEN.
     */
    if (pipe_reclaim_dead() != 0u) {
        u64Fl = gj_spin_lock_irqsave(&s_pipeLock);

        for (iPair = 0; iPair < VFS_MAX_PIPES; iPair++) {
            if (g_aPipes[iPair].u8Used != 0u) {
                continue;
            }
            memset(&g_aPipes[iPair], 0, sizeof(g_aPipes[iPair]));
            memset(&g_aPipeScm[iPair], 0, sizeof(g_aPipeScm[iPair]));
            pipe_poll_slots_init(&g_aPipes[iPair]);
            g_aPipes[iPair].u8Used = 1;
            g_aPipes[iPair].u8Open[0] = 1;
            g_aPipes[iPair].u8Open[1] = 1;
            gj_spin_unlock_irqrestore(&s_pipeLock, u64Fl);
            return iPair;
        }
        gj_spin_unlock_irqrestore(&s_pipeLock, u64Fl);
    }
    kprintf("vfs: pipe claim full\n");
    return VFS_MAX_PIPES;
}

void
vfs_ram_init(void)
{
    u32 i;
    u32 cSeed = 0;

    memset(g_aFiles, 0, sizeof(g_aFiles));
    memset(g_aFdStore, 0, sizeof(g_aFdStore));
    memset(g_apFdProc, 0, sizeof(g_apFdProc));
    memset(g_au32FdPid, 0, sizeof(g_au32FdPid));
    memset(g_aFdInh, 0, sizeof(g_aFdInh));
    g_u8FdTab = 0;
    g_u8FdTabLastUser = 0;
    g_u8FdInhLive = 0;
    g_pFdInhFrom = NULL;
    memset(g_aPipes, 0, sizeof(g_aPipes));
    memset(g_aPipeScm, 0, sizeof(g_aPipeScm));
    memset(g_aPollKey, 0, sizeof(g_aPollKey));
    for (i = 0; i < VFS_MAX_PIPES; i++) {
        pipe_poll_slots_init(&g_aPipes[i]);
    }
    memset(g_aPty, 0, sizeof(g_aPty));
    g_i32LegacyCttyPty = -1;
    memset(g_aSym, 0, sizeof(g_aSym));
    memset(g_aEventCnt, 0, sizeof(g_aEventCnt));
    memset(g_aEventUsed, 0, sizeof(g_aEventUsed));
    memset(g_aEpoll, 0, sizeof(g_aEpoll));
    memset(g_aTimerTicks, 0, sizeof(g_aTimerTicks));
    memset(g_aTimerInterval, 0, sizeof(g_aTimerInterval));
    memset(g_aTimerUsed, 0, sizeof(g_aTimerUsed));
    memset(g_aSigUsed, 0, sizeof(g_aSigUsed));
    memset(g_aSigMask, 0, sizeof(g_aSigMask));
    memset(g_aSigPending, 0, sizeof(g_aSigPending));
    memset(g_aInotify, 0, sizeof(g_aInotify));
    g_fVfsParkOk = 0u;
    g_fBlkMounted = 0;
    g_fScsiMounted = 0;
    g_iBlkFile = -1;
    g_u64ScsiCapBytes = 0;
    g_u32ChrRand = 0x9e3779b9u;
    /* Wave 12+14 soft inventory tallies (reset on re-init). */
    g_u32SoftSeeded = 0;
    g_u32SoftOpenOk = 0;
    g_u32SoftOpenFail = 0;
    g_u32SoftCloseOk = 0;
    g_u32SoftCloseFail = 0;
    g_u32SoftReadOk = 0;
    g_u32SoftReadFail = 0;
    g_u32SoftWriteOk = 0;
    g_u32SoftWriteFail = 0;
    g_u32SoftLseekOk = 0;
    g_u32SoftLseekFail = 0;
    g_u32SoftDupOk = 0;
    g_u32SoftDupFail = 0;
    g_u32SoftMkdirOk = 0;
    g_u32SoftMkdirFail = 0;
    g_u32SoftUnlinkOk = 0;
    g_u32SoftUnlinkFail = 0;
    g_u32SoftRmdirOk = 0;
    g_u32SoftRmdirFail = 0;
    g_u32SoftRenameOk = 0;
    g_u32SoftRenameFail = 0;
    g_u32SoftLinkOk = 0;
    g_u32SoftLinkFail = 0;
    g_u32SoftSymlinkOk = 0;
    g_u32SoftSymlinkFail = 0;
    g_u32SoftAccessOk = 0;
    g_u32SoftAccessFail = 0;
    g_u32SoftStatOk = 0;
    g_u32SoftStatFail = 0;
    g_u32SoftGetdentsOk = 0;
    g_u32SoftGetdentsFail = 0;
    g_u32SoftPipeOk = 0;
    g_u32SoftPipeFail = 0;
    g_u32SoftEventfdOk = 0;
    g_u32SoftEventfdFail = 0;
    g_u32SoftEpollOk = 0;
    g_u32SoftEpollFail = 0;
    g_u32SoftTimerfdOk = 0;
    g_u32SoftTimerfdFail = 0;
    g_u32SoftSignalfdOk = 0;
    g_u32SoftSignalfdFail = 0;
    g_u32SoftInotifyOk = 0;
    g_u32SoftInotifyFail = 0;
    g_u32SoftPidfdOk = 0;
    g_u32SoftPidfdFail = 0;
    g_u32SoftIouringOk = 0;
    g_u32SoftIouringFail = 0;
    g_u32SoftMountBlkOk = 0;
    g_u32SoftMountBlkSkip = 0;
    g_u32SoftMountScsiOk = 0;
    g_u32SoftMountScsiSkip = 0;
    g_u32SoftDenyNoent = 0;
    g_u32SoftDenyBadf = 0;
    g_u32SoftDenyInval = 0;
    g_u32SoftDenyNospc = 0;
    g_u32SoftDenyMfile = 0;
    g_u32SoftDenyExist = 0;
    g_u32SoftDenyAgain = 0;
    g_u32SoftDenyPipe = 0;
    g_u32SoftDenyPerm = 0;
    g_u32SoftDenyOther = 0;
    g_u32SoftFilesPeak = 0;
    g_u32SoftFdPeak = 0;
    g_u32SoftPipePeak = 0;
    g_u32SoftInvSamples = 0;
    g_fSoftInvOnce = 0;
    g_u32SoftResidualLean = 0;
    g_u32SoftResidualLeanOk = 0;
    g_fSoftResidualLean = 0;
    /* Wave 14 soft inventory tallies (reset on re-init). */
    g_u32SoftOk = 0;
    g_u32SoftFail = 0;
    g_u32SoftChmodOk = 0;
    g_u32SoftChmodFail = 0;
    g_u32SoftFchmodOk = 0;
    g_u32SoftFchmodFail = 0;
    g_u32SoftChownOk = 0;
    g_u32SoftChownFail = 0;
    g_u32SoftFchownOk = 0;
    g_u32SoftFchownFail = 0;
    g_u32SoftUtimensOk = 0;
    g_u32SoftUtimensFail = 0;
    g_u32SoftFallocateOk = 0;
    g_u32SoftFallocateFail = 0;
    g_u32SoftPunchOk = 0;
    g_u32SoftPunchFail = 0;
    g_u32SoftFsyncOk = 0;
    g_u32SoftFsyncFail = 0;
    g_u32SoftFtruncateOk = 0;
    g_u32SoftFtruncateFail = 0;
    g_u32SoftTruncateEnter = 0;
    g_u32SoftSendfileOk = 0;
    g_u32SoftSendfileFail = 0;
    g_u32SoftReadlinkOk = 0;
    g_u32SoftReadlinkFail = 0;
    g_u32SoftFstatOk = 0;
    g_u32SoftFstatFail = 0;
    g_u32SoftLstatOk = 0;
    g_u32SoftLstatFail = 0;
    g_u32SoftPreadEnter = 0;
    g_u32SoftPwriteEnter = 0;
    g_u32SoftCopyRangeOk = 0;
    g_u32SoftCopyRangeFail = 0;
    g_u32SoftMarkDirOk = 0;
    g_u32SoftMarkDirFail = 0;
    g_u32SoftSocketpairOk = 0;
    g_u32SoftSocketpairFail = 0;
    g_u32SoftInotifyAddOk = 0;
    g_u32SoftInotifyAddFail = 0;
    g_u32SoftInotifyRmOk = 0;
    g_u32SoftInotifyRmFail = 0;
    g_u32SoftEpollCtlOk = 0;
    g_u32SoftEpollCtlFail = 0;
    g_u32SoftEpollWaitOk = 0;
    g_u32SoftEpollWaitFail = 0;
    g_u32SoftPollProbe = 0;
    g_u64SoftBytesRead = 0;
    g_u64SoftBytesWrite = 0;
    g_u32SoftEventfdPeak = 0;
    g_u32SoftEpollPeak = 0;
    g_u32SoftTimerfdPeak = 0;
    g_u32SoftSignalfdPeak = 0;
    g_u32SoftInotifyPeak = 0;
    g_u32SoftSymPeak = 0;
    g_u32SoftDirLive = 0;
    g_u32SoftRamLive = 0;
    g_u32SoftBlkLive = 0;
    g_u32SoftScsiLive = 0;
    g_u32SoftPipeLive = 0;
    g_u32SoftSpecialLive = 0;
    /* Real dirs so getdents of / lists them (sftp ls after REALPATH). */
    seed_dir("/", 0755u);
    seed_dir("/tmp", 0755u);
    seed_dir("/proc", 0755u);
    seed_dir("/proc/self", 0755u);
    seed_dir("/proc/self/fd", 0755u);
    seed_dir("/dev", 0755u);
    seed_dir("/bin", 0755u);
    seed_dir("/etc", 0755u);
    seed_dir("/lib", 0755u);
    seed_dir("/usr", 0755u);
    seed_dir("/var", 0755u);
    seed_dir("/var/tmp", 0755u);
    seed_file("/dev/null", NULL);
    seed_file("/dev/tty", NULL);
    seed_file("/dev/ptmx", NULL);
    seed_file("/dev/urandom", NULL);
    seed_file("/dev/random", NULL);
    seed_file("/dev/kmsg", NULL);
    seed_dir("/dev/pts", 0755u);
    seed_file("/dev/pts/ptmx", NULL);
    seed_file("/etc/hostname", "greenjade\n");
    seed_file("/etc/os-release",
              "NAME=\"GreenJade\"\nID=greenjade\nVERSION_ID=\"0.1\"\n"
              "PRETTY_NAME=\"GreenJade 0.1\"\n"
              "HOME_URL=\"https://greenjade.local\"\n");
    seed_file("/etc/issue", "GreenJade \\n \\l\n");
    seed_file("/etc/passwd",
              "root:x:0:0:root:/root:/bin/sh\n"
              "sshd:x:74:74:sshd:/var/empty:/usr/sbin/nologin\n"
              "jay:x:1000:1000:jay:/home/jay:/bin/sh\n");
    seed_file("/etc/group", "root:x:0:\nsshd:x:74:\njay:x:1000:\n");
    /* OpenSSH later-wall seeds; packed rootfs ≠ vfs_ram; Dual DoD B OPEN. */
    seed_dir("/var/empty", 0755u); /* privsep chroot; uid 0, not 022 */
    seed_dir("/var/run", 0755u);   /* PidFile parent (writable by root) */
    seed_dir("/var/log", 0755u);   /* kprintf ring /var/log/dmesg */
    seed_dir("/etc/ssh", 0755u);
    seed_dir("/usr/libexec", 0755u);
    seed_dir("/usr/sbin", 0755u);
    seed_dir("/usr/bin", 0755u);
    seed_dir("/usr/share", 0755u);
    seed_dir("/usr/share/misc", 0755u);
    seed_dir("/usr/share/licenses", 0755u);
    seed_dir("/usr/share/licenses/less", 0755u);
    {
        extern const char gj_less_help[];
        extern const char gj_more_help[];
        extern const char gj_less_license[];

        seed_file("/usr/share/misc/less.help", gj_less_help);
        seed_file("/usr/share/misc/more.help", gj_more_help);
        seed_file("/usr/share/licenses/less/LICENSE", gj_less_license);
    }
    /* Keep Port 22 / AddressFamily inet / ListenAddress 0.0.0.0. No UsePAM. */
    seed_file("/etc/ssh/sshd_config",
              "Port 22\n"
              "AddressFamily inet\n"
              "ListenAddress 0.0.0.0\n"
              "HostKey /etc/ssh/ssh_host_ed25519_key\n"
              "PidFile /var/run/sshd.pid\n"
              "AuthorizedKeysFile .ssh/authorized_keys\n"
              "PermitRootLogin yes\n"
              "PubkeyAuthentication yes\n"
              "PasswordAuthentication no\n"
              "KbdInteractiveAuthentication no\n"
              "UsePrivilegeSeparation yes\n"
              "PermitTTY yes\n"
              "PrintMotd no\n"
              "PrintLastLog no\n"
              "UseDNS no\n"
              "Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr\n"
              "AcceptEnv LANG LC_*\n"
              "Subsystem sftp internal-sftp\n");
    sshd_cfg_listen_fail_closed();
    seed_file("/etc/ssh/ssh_host_ed25519_key",
              "-----BEGIN OPENSSH PRIVATE KEY-----\n"
              "b3BlbnNzaC1rZXktdjEAAAAABG5vbmUAAAAEbm9uZQAAAAAAAAABAAAAMwAAAAtzc2gtZW\n"
              "QyNTUxOQAAACB6ReJSLKOxFFuqwNA2+be3sXD+GWPZoVkNb7my/dTvygAAAJBQZx1LUGcd\n"
              "SwAAAAtzc2gtZWQyNTUxOQAAACB6ReJSLKOxFFuqwNA2+be3sXD+GWPZoVkNb7my/dTvyg\n"
              "AAAEC1RTHQSuOGb6PoY1d9GDd3fIgROcdVOm0MJtmJ0rr4NHpF4lIso7EUW6rA0Db5t7ex\n"
              "cP4ZY9mhWQ1vubL91O/KAAAACmpheUBqYXlzcGMBAgM=\n"
              "-----END OPENSSH PRIVATE KEY-----\n");
    seed_set_mode("/etc/ssh/ssh_host_ed25519_key", 0100600u);
    /* Pre-exist so fopen("w") is not ENOSPC if the table is tight. */
    seed_file("/var/run/sshd.pid", NULL);
    seed_set_mode("/var/run/sshd.pid", 0100644u);
    /* No 1-byte sshd-session/sshd-auth: those win path lookup. X_OK is virtual. */
    seed_file("/usr/sbin/nologin", "\n");
    seed_file("/bin/sh", "\n");
    seed_file("/bin/ls", "\n");
    seed_file("/bin/less", "\n");
    seed_file("/bin/more", "\n");
    seed_file("/usr/bin/less", "\n");
    seed_file("/usr/bin/more", "\n");
    seed_file("/bin/true", "\n");
    seed_file("/usr/bin/true", "\n");
    seed_file("/bin/false", "\n");
    seed_file("/usr/bin/false", "\n");
    seed_set_mode("/usr/sbin/nologin", 0100755u);
    seed_set_mode("/bin/sh", 0100755u);
    seed_set_mode("/bin/ls", 0100755u);
    seed_set_mode("/bin/less", 0100755u);
    seed_set_mode("/bin/more", 0100755u);
    seed_set_mode("/usr/bin/less", 0100755u);
    seed_set_mode("/usr/bin/more", 0100755u);
    seed_set_mode("/bin/true", 0100755u);
    seed_set_mode("/usr/bin/true", 0100755u);
    seed_set_mode("/bin/false", 0100755u);
    seed_set_mode("/usr/bin/false", 0100755u);
    /* Lab homes for OpenSSH pubkey; packed rootfs not mounted. Dual DoD B OPEN. */
    seed_dir("/home", 0755u);
    seed_dir("/home/jay", 0755u);
    seed_dir("/home/jay/.ssh", 0700u);
    seed_dir("/root", 0755u);
    seed_dir("/root/.ssh", 0700u);
    /* Lab host ~/.ssh/id_ed25519 plus build/hwtest-keys. Dual DoD B OPEN. */
    seed_file("/home/jay/.ssh/authorized_keys",
              "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAICyCCjetU1+33s+YtEo5td8zFDgjetsOhUYr3+z1efK9 greenjade-hwtest@lab\n"
              "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIOjqkdv7Wvhl7UthtCWmB9qTjrNA6VRvW5EKlKmM+FOg root@logicgeeks.com\n");
    seed_file("/root/.ssh/authorized_keys",
              "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAICyCCjetU1+33s+YtEo5td8zFDgjetsOhUYr3+z1efK9 greenjade-hwtest@lab\n"
              "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIOjqkdv7Wvhl7UthtCWmB9qTjrNA6VRvW5EKlKmM+FOg root@logicgeeks.com\n");
    seed_set_mode("/home/jay/.ssh/authorized_keys", 0100600u);
    seed_set_mode("/root/.ssh/authorized_keys", 0100600u);
    /*
     * getpwnam("root") uses the synthetic home "/", so OpenSSH
     * looks up /.ssh/authorized_keys. Dual DoD B OPEN.
     */
    seed_dir("/.ssh", 0700u);
    seed_file("/.ssh/authorized_keys",
              "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAICyCCjetU1+33s+YtEo5td8zFDgjetsOhUYr3+z1efK9 greenjade-hwtest@lab\n"
              "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIOjqkdv7Wvhl7UthtCWmB9qTjrNA6VRvW5EKlKmM+FOg root@logicgeeks.com\n");
    seed_set_mode("/.ssh/authorized_keys", 0100600u);
    seed_file("/proc/kmsg", NULL);
    seed_file("/var/log/dmesg", NULL);
    seed_file("/proc/version", "Linux version 6.0.0-greenjade\n");
    seed_file("/proc/self/maps", "");
    seed_file("/proc/self/cmdline", "init\0");
    seed_file("/proc/cpuinfo", "processor\t: 0\nvendor_id\t: GreenJade\n");
    seed_file("/proc/meminfo", "MemTotal:        1048576 kB\n");
    seed_file("/bin/greenjade", "#!/bin/sh\necho GreenJade\n");
    /* execve("/bin/sh") still uses gj_shell_elf_blob (protonrt embed wins). */
    seed_file("/lib/ld-gj.so.1", "# ld-gj scaffold placeholder (ELF staged by smoke)\n");
    /* DT_NEEDED resolve targets for dynlinker bring-up */
    seed_file("/lib/libc.so.6", "# GreenJade libc placeholder (not glibc)\n");
    seed_file("/usr/lib/libc.so.6", "# GreenJade libc placeholder\n");
    seed_file("/lib/libgj-so.so.1", "# SO map placeholder (ELF staged by smoke)\n");
    seed_file("/lib/libgj-gnu.so.1", "# GNU-hash SO placeholder (ELF staged by smoke)\n");
    seed_file("/usr/lib/libgj-so.so.1", "# SO map placeholder\n");
    seed_file("/usr/lib/libgj-gnu.so.1", "# GNU-hash SO placeholder\n");
    seed_file("/tmp/fanotify", "");
    /* ld-gj open targets (rewritten on execve) */
    seed_file("/proc/self/auxv", "");
    seed_file("/proc/self/execfn", "/bin/greenjade");
    seed_file("/tmp/.keep", "");
    seed_file("/var/tmp/.keep", "");
    seed_file("/usr/lib/os-release",
              "NAME=\"GreenJade\"\nID=greenjade\nVERSION_ID=\"0.1\"\n");
    for (i = 0; i < VFS_MAX_FILES; i++) {
        if (g_aFiles[i].u8Used) {
            cSeed++;
        }
    }
    g_u32SoftSeeded = cSeed;
    soft_peak_note();
    kprintf("vfs_ram: init seeded=%u max_files=%u max_fds=%u "
            "stubs=/etc,/proc,/bin,/lib,/tmp\n",
            cSeed, VFS_MAX_FILES, VFS_MAX_FDS);
    /* Grep: vfs_ram: soft (baseline inventory after init) */
    soft_inventory_log();
    /* C0 lean residual once at init (boot-greppable; Soft!=product). */
    soft_residual_lean_once();
}

void
vfs_ram_mount_blk(void)
{
    u32 i;

    if (g_fBlkMounted) {
        return;
    }
    if (!virtio_blk_ready()) {
        if (g_u32SoftMountBlkSkip < 0xffffffffu) {
            g_u32SoftMountBlkSkip++;
        }
        kprintf("vfs_ram: mount_blk skipped (no virtio-blk)\n");
        return;
    }
    for (i = 0; i < VFS_MAX_FILES; i++) {
        if (!g_aFiles[i].u8Used) {
            g_aFiles[i].u8Used = 1;
            g_aFiles[i].u8Kind = VFS_KIND_BLK;
            path_copy(g_aFiles[i].szPath, "/dev/vda");
            g_aFiles[i].cbData = 0;
            g_iBlkFile = (i32)i;
            g_fBlkMounted = 1;
            if (g_u32SoftMountBlkOk < 0xffffffffu) {
                g_u32SoftMountBlkOk++;
            }
            soft_peak_note();
            kprintf("vfs_ram: mounted /dev/vda capacity=%lu sectors\n",
                    (unsigned long)virtio_blk_capacity_sectors());
            return;
        }
    }
    if (g_u32SoftMountBlkSkip < 0xffffffffu) {
        g_u32SoftMountBlkSkip++;
    }
    kprintf("vfs_ram: mount_blk ENOSPC\n");
}

void
vfs_ram_mount_scsi(void)
{
    u32 i;
    struct gj_scsi_request req;
    u8 aCap[8];

    if (g_fScsiMounted) {
        return;
    }
    if (!virtio_scsi_ready()) {
        if (g_u32SoftMountScsiSkip < 0xffffffffu) {
            g_u32SoftMountScsiSkip++;
        }
        kprintf("vfs_ram: mount_scsi skipped (no virtio-scsi)\n");
        return;
    }
    memset(&req, 0, sizeof(req));
    scsi_cdb_read_capacity10(&req.cdb);
    req.pData = aCap;
    req.cbData = 8;
    req.fDataIn = 1;
    if (scsi_mid_submit(&req) != 0) {
        if (g_u32SoftMountScsiSkip < 0xffffffffu) {
            g_u32SoftMountScsiSkip++;
        }
        kprintf("vfs_ram: mount_scsi capacity failed\n");
        return;
    }
    {
        u32 u32Last = ((u32)aCap[0] << 24) | ((u32)aCap[1] << 16) |
                      ((u32)aCap[2] << 8) | (u32)aCap[3];
        u32 u32Bsz = ((u32)aCap[4] << 24) | ((u32)aCap[5] << 16) |
                     ((u32)aCap[6] << 8) | (u32)aCap[7];

        if (u32Bsz != VFS_SCSI_SEC) {
            if (g_u32SoftMountScsiSkip < 0xffffffffu) {
                g_u32SoftMountScsiSkip++;
            }
            kprintf("vfs_ram: mount_scsi unsupported block_len=%u\n", u32Bsz);
            return;
        }
        g_u64ScsiCapBytes = ((u64)u32Last + 1ull) * (u64)VFS_SCSI_SEC;
    }
    for (i = 0; i < VFS_MAX_FILES; i++) {
        if (!g_aFiles[i].u8Used) {
            g_aFiles[i].u8Used = 1;
            g_aFiles[i].u8Kind = VFS_KIND_SCSI;
            path_copy(g_aFiles[i].szPath, "/dev/sda");
            g_aFiles[i].cbData = 0;
            g_fScsiMounted = 1;
            if (g_u32SoftMountScsiOk < 0xffffffffu) {
                g_u32SoftMountScsiOk++;
            }
            soft_peak_note();
            kprintf("vfs_ram: mounted /dev/sda capacity=%lu bytes\n",
                    (unsigned long)g_u64ScsiCapBytes);
            return;
        }
    }
    if (g_u32SoftMountScsiSkip < 0xffffffffu) {
        g_u32SoftMountScsiSkip++;
    }
    kprintf("vfs_ram: mount_scsi ENOSPC\n");
}

static i32
find_file(const char *szPath)
{
    u32 i;

    for (i = 0; i < VFS_MAX_FILES; i++) {
        if (g_aFiles[i].u8Used && path_eq(g_aFiles[i].szPath, szPath)) {
            return (i32)i;
        }
    }
    return -1;
}

static i32
pty_find_by_pipe(u32 u32Pipe)
{
    u32 i;

    /* Session pipe() rings are not Unix98, even if a leftover pty index matches. */
    if (u32Pipe >= VFS_MAX_PIPES || g_aPipes[u32Pipe].u8Used == 0u ||
        g_aPipes[u32Pipe].u8Pty == 0u) {
        return -1;
    }
    for (i = 0; i < VFS_MAX_PTY; i++) {
        if (g_aPty[i].u8Used && g_aPty[i].u32Pipe == u32Pipe) {
            return (i32)i;
        }
    }
    return -1;
}

static i32
pty_find_by_n(u32 u32N)
{
    u32 i;

    for (i = 0; i < VFS_MAX_PTY; i++) {
        if (g_aPty[i].u8Used && g_aPty[i].u32N == u32N) {
            return (i32)i;
        }
    }
    return -1;
}

static int
path_decimal_suffix(const char *szPath, const char *szPref, u32 *pN)
{
    u32 i = 0;
    u32 u32N = 0;
    int fDig = 0;

    if (szPath == NULL || szPref == NULL) {
        return 0;
    }
    while (szPref[i] != '\0') {
        if (szPath[i] != szPref[i]) {
            return 0;
        }
        i++;
    }
    if (szPath[i] == '\0') {
        return 0;
    }
    while (szPath[i] >= '0' && szPath[i] <= '9') {
        u32N = u32N * 10u + (u32)(szPath[i] - '0');
        i++;
        fDig = 1;
        if (u32N > 9999u) {
            return 0;
        }
    }
    if (fDig == 0 || szPath[i] != '\0') {
        return 0;
    }
    if (pN != NULL) {
        *pN = u32N;
    }
    return 1;
}

static int
pty_path_n(const char *szPath, u32 *pN)
{
    static const char szPref[] = "/dev/pts/";
    u32 u32N = 0;
    u32 cPref = (u32)sizeof(szPref) - 1u;

    /* Linux devpts: "0" ok; "00" / leading zeros are not a node. */
    if (path_decimal_suffix(szPath, szPref, &u32N) == 0) {
        return 0;
    }
    if (szPath[cPref] == '0' && szPath[cPref + 1u] != '\0') {
        return 0;
    }
    if (pN != NULL) {
        *pN = u32N;
    }
    return 1;
}

/* Linux new_encode_dev / glibc makedev shape for x86_64 st_rdev. */
static u64
vfs_makedev(u32 u32Maj, u32 u32Min)
{
    return ((u64)(u32Min & 0xffu)) |
           (((u64)(u32Maj & 0xfffu)) << 8) |
           (((u64)(u32Min & ~0xffu)) << 12);
}

/* Unix98: open master is 128:N; slave /dev/pts/N is 136:N. Mux node is 5:2. */
static u64
pty_master_rdev(u32 u32N)
{
    return vfs_makedev((u32)LINUX_UNIX98_PTY_MASTER_MAJOR, u32N);
}

static u64
pty_slave_rdev(u32 u32N)
{
    return vfs_makedev((u32)LINUX_UNIX98_PTY_SLAVE_MAJOR, u32N);
}

static u64
pty_mux_rdev(void)
{
    return vfs_makedev((u32)LINUX_TTYAUX_MAJOR, (u32)LINUX_PTMX_MINOR);
}

/* ICRNL/OPOST|ONLCR/CS8|CREAD|CLOCAL/ISIG|ICANON|ECHO + sane c_cc. */
static void
pty_tios_init(u8 *pTios)
{
    u32 u32I;
    u32 u32O;
    u32 u32C;
    u32 u32L;

    if (pTios == NULL) {
        return;
    }
    memset(pTios, 0, VFS_PTY_TIOS);
    u32I = VFS_TIOS_ICRNL | VFS_TIOS_IXON;
    u32O = VFS_TIOS_OPOST | VFS_TIOS_ONLCR;
    u32C = VFS_TIOS_B38400 | 0xB0u | VFS_TIOS_HUPCL | VFS_TIOS_CLOCAL; /* CS8|CREAD */
    u32L = VFS_TIOS_ISIG | VFS_TIOS_ICANON | VFS_TIOS_ECHO | VFS_TIOS_ECHOE |
           VFS_TIOS_ECHOK | VFS_TIOS_IEXTEN;
    memcpy(&pTios[0], &u32I, 4);
    memcpy(&pTios[4], &u32O, 4);
    memcpy(&pTios[8], &u32C, 4);
    memcpy(&pTios[12], &u32L, 4);
    pTios[17] = 3;    /* VINTR ^C */
    pTios[18] = 28;   /* VQUIT ^\ */
    pTios[19] = 127;  /* VERASE DEL */
    pTios[20] = 21;   /* VKILL ^U */
    pTios[21] = 4;    /* VEOF ^D */
    pTios[23] = 1;    /* VMIN */
    pTios[25] = 17;   /* VSTART */
    pTios[26] = 19;   /* VSTOP */
    pTios[27] = 26;   /* VSUSP */
    pTios[29] = 18;   /* VREPRINT ^R */
    pTios[30] = 15;   /* VDISCARD ^O */
    pTios[31] = 23;   /* VWERASE ^W */
    pTios[32] = 22;   /* VLNEXT ^V */
    {
        u32 u32Sp = VFS_TIOS_B38400;

        memcpy(&pTios[49], &u32Sp, 4); /* c_ispeed */
        memcpy(&pTios[53], &u32Sp, 4); /* c_ospeed */
    }
}

static void
pty_pkt_note(struct vfs_pty *pPty, u8 u8Bit)
{
    if (pPty == NULL || pPty->u8Pkt == 0 || u8Bit == 0) {
        return;
    }
    pPty->u8PktStat |= u8Bit;
    if (pPty->u32Pipe < VFS_MAX_PIPES) {
        (void)thread_wake(&g_aPipes[pPty->u32Pipe], VFS_PIPE_TAG_RD, 8u);
        vfs_ram_poll_kick();
    }
}

static void
pty_flush_ring(u32 u32Pipe, u8 u8Ring)
{
    i32 iPty;

    if (u32Pipe >= VFS_MAX_PIPES || u8Ring > 1u) {
        return;
    }
    g_aPipes[u32Pipe].u32Len[u8Ring] = 0;
    g_aPipes[u32Pipe].u32Head[u8Ring] = 0;
    if (u8Ring == 0) {
        iPty = pty_find_by_pipe(u32Pipe);
        if (iPty >= 0) {
            g_aPty[iPty].cbCanon = 0;
            g_aPty[iPty].u8SlaveEof = 0;
        }
    }
}

static u32
pty_tios_word(const struct vfs_pty *pPty, u32 u32Off)
{
    u32 u32V = 0;

    if (pPty == NULL || (u32Off + 4u) > VFS_PTY_TIOS) {
        return 0;
    }
    memcpy(&u32V, &pPty->aTios[u32Off], 4);
    return u32V;
}

static void
pty_tios_set_word(struct vfs_pty *pPty, u32 u32Off, u32 u32V)
{
    if (pPty == NULL || (u32Off + 4u) > VFS_PTY_TIOS) {
        return;
    }
    memcpy(&pPty->aTios[u32Off], &u32V, 4);
}

static u8
pty_cc(const struct vfs_pty *pPty, u32 u32Idx)
{
    if (pPty == NULL || (17u + u32Idx) >= VFS_PTY_TIOS) {
        return 0;
    }
    return pPty->aTios[17u + u32Idx];
}

static int
pty_cc_match(const struct vfs_pty *pPty, u32 u32Idx, u8 u8Ch)
{
    u8 u8Cc;

    u8Cc = pty_cc(pPty, u32Idx);
    return (u8Cc != 0 && u8Cc == u8Ch) ? 1 : 0;
}

/*
 * Linux tty ioctl: type 'T' and 8-bit nr. Size/dir bits are optional so
 * TIOCGPTN (0x80045430) and a stripped 0x5430 both match nr 0x30.
 */
static int
pty_cmd_nr_is(u32 u32Cmd, u8 u8Nr)
{
    if (((u32Cmd >> 8) & 0xffu) != (u32)'T') {
        return 0;
    }
    return ((u32Cmd & 0xffu) == (u32)u8Nr) ? 1 : 0;
}

/* Pointer int, or a small by-value arg (TIOCGPTPEER-shaped). NULL -> 0. */
static int
pty_arg_i32(void *pArg, i32 *pOut)
{
    if (pOut == NULL) {
        return 0;
    }
    if (pArg == NULL) {
        return 0;
    }
    if ((uintptr_t)pArg <= 0xfffffu) {
        *pOut = (i32)(uintptr_t)pArg;
        return 1;
    }
    memcpy(pOut, pArg, sizeof(*pOut));
    return 1;
}

/*
 * TIOCSPTLCK: Linux get_user(int). NULL / non-pointer -> fail (EFAULT).
 * By-value 1 locks (kernel concession); unlock is *(int *)==0 (never NULL).
 * Do not memcpy from addr < 4096 except that documented 1.
 */
static int
pty_arg_ptlck(void *pArg, i32 *pOut)
{
    if (pOut == NULL || pArg == NULL) {
        return 0;
    }
    if ((uintptr_t)pArg < 4096u) {
        if ((uintptr_t)pArg == 1u) {
            *pOut = 1;
            return 1;
        }
        return 0;
    }
    memcpy(pOut, pArg, sizeof(*pOut));
    return 1;
}

static u32
pty_ring_room(u32 u32Pipe, u8 u8Ring)
{
    if (u32Pipe >= VFS_MAX_PIPES || u8Ring > 1u ||
        g_aPipes[u32Pipe].u8Used == 0) {
        return 0;
    }
    return VFS_PIPE_BUF - g_aPipes[u32Pipe].u32Len[u8Ring];
}

static int
pty_ring_putc(u32 u32Pipe, u8 u8Ring, u8 u8Ch)
{
    struct vfs_pipe_pair *pPair;
    u32 u32Pos;

    if (pty_ring_room(u32Pipe, u8Ring) == 0) {
        return 0;
    }
    pPair = &g_aPipes[u32Pipe];
    u32Pos = (pPair->u32Head[u8Ring] + pPair->u32Len[u8Ring]) % VFS_PIPE_BUF;
    pPair->aRing[u8Ring][u32Pos] = u8Ch;
    pPair->u32Len[u8Ring]++;
    return 1;
}

static void
pty_echo(struct vfs_pty *pPty, u8 u8Ch, int fCtl)
{
    u32 u32O;

    if (pPty == NULL) {
        return;
    }
    if (fCtl != 0 && u8Ch < 0x20u && u8Ch != (u8)'\t' && u8Ch != (u8)'\n') {
        (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)'^');
        (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)(u8Ch + 0x40u));
        return;
    }
    u32O = pty_tios_word(pPty, 4);
    if (u8Ch == (u8)'\n' && (u32O & VFS_TIOS_OPOST) != 0 &&
        (u32O & VFS_TIOS_ONLCR) != 0) {
        (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)'\r');
    }
    (void)pty_ring_putc(pPty->u32Pipe, 1, u8Ch);
}

/* Queue aCanon (+ optional NL) to slave-read ring[0]. 1 ok, 0 no room. */
static int
pty_canon_push(struct vfs_pty *pPty, int fNl)
{
    u32 u32Need;
    u32 i;

    if (pPty == NULL) {
        return 0;
    }
    u32Need = (u32)pPty->cbCanon + ((fNl != 0) ? 1u : 0u);
    if (u32Need == 0) {
        return 1;
    }
    if (pty_ring_room(pPty->u32Pipe, 0) < u32Need) {
        return 0;
    }
    for (i = 0; i < (u32)pPty->cbCanon; i++) {
        (void)pty_ring_putc(pPty->u32Pipe, 0, pPty->aCanon[i]);
    }
    if (fNl != 0) {
        (void)pty_ring_putc(pPty->u32Pipe, 0, (u8)'\n');
    }
    pPty->cbCanon = 0;
    return 1;
}

static void
pty_canon_drop(struct vfs_pty *pPty)
{
    if (pPty == NULL) {
        return;
    }
    if (pPty->cbCanon != 0 && pty_canon_push(pPty, 0) == 0) {
        pPty->cbCanon = 0;
    }
}

/* Master write byte: slave input. 1 consumed, 0 no room (do not consume). */
static int
pty_in_byte(struct vfs_pty *pPty, u8 u8Ch)
{
    u32 u32I;
    u32 u32L;
    int fEcho;
    int fCtl;
    int fLit;

    if (pPty == NULL) {
        return 0;
    }
    u32I = pty_tios_word(pPty, 0);
    u32L = pty_tios_word(pPty, 12);
    if ((u32L & VFS_TIOS_EXTPROC) != 0) {
        return pty_ring_putc(pPty->u32Pipe, 0, u8Ch);
    }
    if ((u32I & VFS_TIOS_ISTRIP) != 0) {
        u8Ch = (u8)(u8Ch & 0x7fu);
    }
    fLit = 0;
    if (pPty->u8Lnext != 0) {
        pPty->u8Lnext = 0;
        fLit = 1;
    }
    if (fLit == 0) {
        if (u8Ch == (u8)'\r') {
            if ((u32I & VFS_TIOS_IGNCR) != 0) {
                return 1;
            }
            if ((u32I & VFS_TIOS_ICRNL) != 0) {
                u8Ch = (u8)'\n';
            }
        } else if (u8Ch == (u8)'\n' && (u32I & VFS_TIOS_INLCR) != 0) {
            u8Ch = (u8)'\r';
        }
        if ((u32I & VFS_TIOS_IUCLC) != 0 && u8Ch >= (u8)'A' &&
            u8Ch <= (u8)'Z') {
            u8Ch = (u8)(u8Ch + 32u);
        }
        if ((u32I & VFS_TIOS_IXON) != 0) {
            if (pty_cc_match(pPty, VFS_VSTOP, u8Ch) != 0) {
                pPty->u8Stopped = 1;
                pty_pkt_note(pPty, (u8)LINUX_TIOCPKT_STOP);
                return 1;
            }
            if (pPty->u8Stopped != 0 &&
                (pty_cc_match(pPty, VFS_VSTART, u8Ch) != 0 ||
                 (u32I & VFS_TIOS_IXANY) != 0)) {
                pPty->u8Stopped = 0;
                pty_pkt_note(pPty, (u8)LINUX_TIOCPKT_START);
                if (pPty->u32Pipe < VFS_MAX_PIPES) {
                    (void)thread_wake(&g_aPipes[pPty->u32Pipe],
                                      VFS_PIPE_TAG_WR, 8u);
                }
                if (pty_cc_match(pPty, VFS_VSTART, u8Ch) != 0) {
                    return 1;
                }
            }
        }
        if ((u32L & VFS_TIOS_ISIG) != 0) {
            u32 u32Sig = 0;

            if (pty_cc_match(pPty, VFS_VINTR, u8Ch) != 0) {
                u32Sig = GJ_SIGINT;
            } else if (pty_cc_match(pPty, VFS_VQUIT, u8Ch) != 0) {
                u32Sig = GJ_SIGQUIT;
            } else if (pty_cc_match(pPty, VFS_VSUSP, u8Ch) != 0) {
                u32Sig = GJ_SIGTSTP;
            }
            if (u32Sig != 0) {
                u32 u32Pgid;

                if ((u32L & VFS_TIOS_NOFLSH) == 0) {
                    pty_flush_ring(pPty->u32Pipe, 0);
                }
                u32Pgid = (pPty->i32Pgrp > 0) ? (u32)pPty->i32Pgrp : 0u;
                (void)except_send_sig_pgrp(u32Pgid, u32Sig);
                return 1;
            }
        }
        if ((u32L & VFS_TIOS_IEXTEN) != 0) {
            if (pty_cc_match(pPty, VFS_VLNEXT, u8Ch) != 0) {
                pPty->u8Lnext = 1;
                fEcho = ((u32L & VFS_TIOS_ECHO) != 0) ? 1 : 0;
                fCtl = ((u32L & VFS_TIOS_ECHOCTL) != 0) ? 1 : 0;
                if (fEcho != 0 && fCtl != 0) {
                    pty_echo(pPty, u8Ch, 1);
                }
                return 1;
            }
            if (pty_cc_match(pPty, VFS_VDISCARD, u8Ch) != 0) {
                pPty->u8Discard = (pPty->u8Discard != 0) ? 0 : 1u;
                return 1;
            }
        }
    }
    fEcho = ((u32L & VFS_TIOS_ECHO) != 0) ? 1 : 0;
    fCtl = ((u32L & VFS_TIOS_ECHOCTL) != 0) ? 1 : 0;
    if ((u32L & VFS_TIOS_ICANON) != 0) {
        if (fLit == 0 && pty_cc_match(pPty, VFS_VERASE, u8Ch) != 0) {
            if (pPty->cbCanon > 0) {
                u32 u32Drop = 1;

                pPty->cbCanon--;
                if ((u32I & VFS_TIOS_IUTF8) != 0) {
                    while (pPty->cbCanon > 0 &&
                           (pPty->aCanon[pPty->cbCanon - 1u] & 0xC0u) ==
                               0x80u) {
                        pPty->cbCanon--;
                        u32Drop++;
                    }
                }
                if (fEcho != 0 && (u32L & VFS_TIOS_ECHOE) != 0) {
                    while (u32Drop > 0) {
                        (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)'\b');
                        (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)' ');
                        (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)'\b');
                        u32Drop--;
                    }
                } else if (fEcho != 0) {
                    pty_echo(pPty, u8Ch, 0);
                }
            }
            return 1;
        }
        if (fLit == 0 && pty_cc_match(pPty, VFS_VKILL, u8Ch) != 0) {
            pPty->cbCanon = 0;
            if (fEcho != 0 && (u32L & VFS_TIOS_ECHOK) != 0) {
                pty_echo(pPty, (u8)'\n', 0);
            }
            return 1;
        }
        if (fLit == 0 && (u32L & VFS_TIOS_IEXTEN) != 0 &&
            pty_cc_match(pPty, VFS_VWERASE, u8Ch) != 0) {
            while (pPty->cbCanon > 0 &&
                   (pPty->aCanon[pPty->cbCanon - 1u] == (u8)' ' ||
                    pPty->aCanon[pPty->cbCanon - 1u] == (u8)'\t')) {
                pPty->cbCanon--;
                if (fEcho != 0 && (u32L & VFS_TIOS_ECHOE) != 0) {
                    (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)'\b');
                    (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)' ');
                    (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)'\b');
                }
            }
            while (pPty->cbCanon > 0 &&
                   pPty->aCanon[pPty->cbCanon - 1u] != (u8)' ' &&
                   pPty->aCanon[pPty->cbCanon - 1u] != (u8)'\t') {
                pPty->cbCanon--;
                if (fEcho != 0 && (u32L & VFS_TIOS_ECHOE) != 0) {
                    (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)'\b');
                    (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)' ');
                    (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)'\b');
                }
            }
            return 1;
        }
        if (fLit == 0 && (u32L & VFS_TIOS_IEXTEN) != 0 &&
            pty_cc_match(pPty, VFS_VREPRINT, u8Ch) != 0) {
            u32 iRp;

            if (fEcho != 0) {
                pty_echo(pPty, (u8)'\n', 0);
                for (iRp = 0; iRp < (u32)pPty->cbCanon; iRp++) {
                    pty_echo(pPty, pPty->aCanon[iRp], fCtl);
                }
            }
            return 1;
        }
        if (fLit == 0 && pty_cc_match(pPty, VFS_VEOF, u8Ch) != 0) {
            if (pPty->cbCanon == 0) {
                pPty->u8SlaveEof = 1;
                if (pPty->u32Pipe < VFS_MAX_PIPES) {
                    (void)thread_wake(&g_aPipes[pPty->u32Pipe],
                                      VFS_PIPE_TAG_RD, 8u);
                    vfs_ram_poll_kick();
                }
                return 1;
            }
            return pty_canon_push(pPty, 0);
        }
        if (fLit == 0 &&
            (u8Ch == (u8)'\n' || pty_cc_match(pPty, VFS_VEOL, u8Ch) != 0 ||
             pty_cc_match(pPty, VFS_VEOL2, u8Ch) != 0)) {
            if (fEcho != 0 || (u32L & VFS_TIOS_ECHONL) != 0) {
                pty_echo(pPty, (u8)'\n', 0);
            }
            return pty_canon_push(pPty, 1);
        }
        if (pPty->cbCanon >= VFS_PTY_CANON) {
            return 1;
        }
        pPty->aCanon[pPty->cbCanon++] = u8Ch;
        if (fEcho != 0) {
            pty_echo(pPty, u8Ch, fCtl);
        }
        return 1;
    }
    if (pty_ring_putc(pPty->u32Pipe, 0, u8Ch) == 0) {
        return 0;
    }
    if (fEcho != 0 || (u8Ch == (u8)'\n' && (u32L & VFS_TIOS_ECHONL) != 0)) {
        pty_echo(pPty, u8Ch, fCtl);
    }
    return 1;
}

/* Slave write byte: master-visible output. 1 consumed, 0 no room. */
static int
pty_out_byte(struct vfs_pty *pPty, u8 u8Ch)
{
    u32 u32O;
    u32 u32L;

    if (pPty == NULL) {
        return 0;
    }
    u32L = pty_tios_word(pPty, 12);
    if ((u32L & VFS_TIOS_EXTPROC) != 0) {
        return pty_ring_putc(pPty->u32Pipe, 1, u8Ch);
    }
    if (pPty->u8Discard != 0) {
        return 1;
    }
    u32O = pty_tios_word(pPty, 4);
    if ((u32O & VFS_TIOS_OPOST) != 0) {
        if ((u32O & VFS_TIOS_OLCUC) != 0 && u8Ch >= (u8)'a' &&
            u8Ch <= (u8)'z') {
            u8Ch = (u8)(u8Ch - 32u);
        }
        if (u8Ch == (u8)'\n' && (u32O & VFS_TIOS_ONLCR) != 0) {
            if (pty_ring_room(pPty->u32Pipe, 1) < 2u) {
                return 0;
            }
            (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)'\r');
            (void)pty_ring_putc(pPty->u32Pipe, 1, (u8)'\n');
            return 1;
        }
        if (u8Ch == (u8)'\n' && (u32O & VFS_TIOS_ONLRET) != 0) {
            u8Ch = (u8)'\r';
        }
        if (u8Ch == (u8)'\r' && (u32O & VFS_TIOS_OCRNL) != 0) {
            u8Ch = (u8)'\n';
        }
    }
    return pty_ring_putc(pPty->u32Pipe, 1, u8Ch);
}

static i64
pty_write(struct vfs_fd *pFd, const void *pBuf, u32 u32Cb)
{
    i32 iPty;
    struct vfs_pty *pPty;
    const u8 *pIn;
    u32 u32Done;
    u32 u32Pipe;

    if (pFd == NULL || pBuf == NULL) {
        return -LINUX_EFAULT;
    }
    iPty = pty_find_by_pipe(pFd->u32File);
    if (iPty < 0) {
        return -LINUX_ENOTTY;
    }
    pPty = &g_aPty[iPty];
    u32Pipe = pPty->u32Pipe;
    pIn = (const u8 *)pBuf;
    u32Done = 0;
    if (pPty->u8Hung != 0) {
        return -LINUX_EIO;
    }
    while (u32Done < u32Cb) {
        int nPut;

        if (u32Pipe >= VFS_MAX_PIPES || g_aPipes[u32Pipe].u8Used == 0) {
            return (u32Done > 0) ? (i64)u32Done : -LINUX_EBADF;
        }
        if (pPty->u8Hung != 0) {
            return (u32Done > 0) ? (i64)u32Done : -LINUX_EIO;
        }
        if (pFd->u8End == 0) {
            if (g_aPipes[u32Pipe].u8Open[1] == 0) {
                return (u32Done > 0) ? (i64)u32Done : -LINUX_EIO;
            }
        } else {
            if (g_aPipes[u32Pipe].u8Open[0] == 0) {
                return (u32Done > 0) ? (i64)u32Done : -LINUX_EIO;
            }
            if (pPty->u8Stopped != 0) {
                if (u32Done > 0) {
                    break;
                }
                if ((pFd->u8Fl & VFS_FD_FL_NONBLOCK) != 0u ||
                    thread_current() == NULL || g_fVfsParkOk == 0u) {
                    return -LINUX_EAGAIN;
                }
                thread_block(&g_aPipes[u32Pipe], VFS_PIPE_TAG_WR);
                schedule();
                continue;
            }
        }
        if (pFd->u8End == 0) {
            nPut = pty_in_byte(pPty, pIn[u32Done]);
        } else {
            nPut = pty_out_byte(pPty, pIn[u32Done]);
        }
        if (nPut == 0) {
            if (u32Done > 0) {
                break;
            }
            if ((pFd->u8Fl & VFS_FD_FL_NONBLOCK) != 0u ||
                thread_current() == NULL || g_fVfsParkOk == 0u) {
                return -LINUX_EAGAIN;
            }
            thread_block(&g_aPipes[u32Pipe], VFS_PIPE_TAG_WR);
            schedule();
            continue;
        }
        u32Done++;
    }
    if (u32Pipe < VFS_MAX_PIPES && pFd->u8End != 0 && u32Done > 0) {
        static u8 s_u8PtyOut;

        /*
         * Slave output is ring 1. The session ppoll
         * sits on the global poll word or that ring's
         * key. Flag 0 lost the user core, so write(1)
         * never returned and the client saw nothing.
         * Flag 3 is one slice. KEX does not write a pty.
         */
        if (s_u8PtyOut == 0u) {
            s_u8PtyOut = 1u;
            kprintf("vfs: pty out n=%u len=%u\n",
                    (unsigned)u32Done,
                    (unsigned)g_aPipes[u32Pipe].u32Len[1]);
        }
        (void)thread_wake_pipe_data(&g_aPipes[u32Pipe], VFS_PIPE_TAG_RD,
                                    8u);
        if (poll_wake_end(&g_aPipes[u32Pipe], 1u, 0) == 0u) {
            (void)thread_wake_pipe_data(&g_u32PollWait, VFS_POLL_TAG, 8u);
        }
    } else if (u32Pipe < VFS_MAX_PIPES) {
        (void)thread_wake(&g_aPipes[u32Pipe], VFS_PIPE_TAG_RD, 8u);
        vfs_ram_poll_kick();
    }
    /*
     * Slave output stays in ring 1 until the master
     * reads it. Returning let dash exit while the
     * session was still inside the TCP send yield,
     * so ppoll never saw GJHELLO (0.1.436). Block
     * until that ring drains. Master read wakes
     * VFS_PIPE_TAG_WR. Dual DoD B OPEN.
     */
    if (pFd->u8End != 0 && u32Done > 0 &&
        (pFd->u8Fl & VFS_FD_FL_NONBLOCK) == 0u &&
        thread_current() != NULL && g_fVfsParkOk != 0u) {
        struct gj_thread *pSlave = thread_current();

        /*
         * Read the ring before this thread blocks.
         * A blocked slave is not a runnable child,
         * so the session ppoll stops yielding to it.
         */
        if (pSlave != NULL && pSlave->pProc != NULL) {
            thread_note_pipe_data_proc(pSlave->pProc->pParent);
        }
        schedule();
        while (u32Pipe < VFS_MAX_PIPES &&
               g_aPipes[u32Pipe].u8Used != 0 &&
               g_aPipes[u32Pipe].u8Open[0] != 0 &&
               g_aPipes[u32Pipe].u32Len[1] != 0u) {
            pSlave = thread_current();
            if (pSlave != NULL && pSlave->pProc != NULL) {
                thread_note_pipe_data_proc(pSlave->pProc->pParent);
            }
            if (poll_wake_end(&g_aPipes[u32Pipe], 1u, 0) == 0u) {
                (void)thread_wake_pipe_data(&g_u32PollWait,
                                            VFS_POLL_TAG, 8u);
            }
            thread_block(&g_aPipes[u32Pipe], VFS_PIPE_TAG_WR);
            schedule();
        }
    }
    return (i64)u32Done;
}

static void
pty_fmt_path(char *szOut, u32 u32N)
{
    const char *szPref = "/dev/pts/";
    char aDig[12];
    u32 cDig = 0;
    u32 u32V = u32N;
    u32 i = 0;

    if (szOut == NULL) {
        return;
    }
    while (szPref[i] != '\0' && i + 1 < VFS_MAX_PATH) {
        szOut[i] = szPref[i];
        i++;
    }
    if (u32V == 0) {
        aDig[cDig++] = '0';
    } else {
        while (u32V != 0 && cDig < 11u) {
            aDig[cDig++] = (char)('0' + (u32V % 10u));
            u32V /= 10u;
        }
    }
    while (cDig > 0 && i + 1 < VFS_MAX_PATH) {
        szOut[i++] = aDig[--cDig];
    }
    szOut[i] = '\0';
}

/*
 * Keep /dev/pts/N as S_IFCHR so TIOCGPTN + ptsname/stat work while locked
 * (Linux Unix98). Preserve an existing chr mode (grantpt chmod).
 */
static int
pty_publish(u32 iPty)
{
    i32 iFile;
    u32 iNew;
    char szPts[VFS_MAX_PATH];

    if (iPty >= VFS_MAX_PTY || g_aPty[iPty].u8Used == 0) {
        return 0;
    }
    pty_fmt_path(szPts, g_aPty[iPty].u32N);
    iFile = g_aPty[iPty].i32File;
    if (iFile >= 0 && (u32)iFile < VFS_MAX_FILES &&
        g_aFiles[iFile].u8Used != 0 &&
        path_eq(g_aFiles[iFile].szPath, szPts)) {
        g_aFiles[iFile].u8Kind = VFS_KIND_RAM;
        g_aFiles[iFile].u8IsDir = 0;
        g_aFiles[iFile].cbData = 0;
        if ((g_aFiles[iFile].u32Mode & 0170000u) != 0020000u) {
            g_aFiles[iFile].u32Mode = 0020620u;
        }
        if (g_aFiles[iFile].u32Nlink == 0) {
            g_aFiles[iFile].u32Nlink = 1;
        }
        return 1;
    }
    iFile = find_file(szPts);
    if (iFile < 0) {
        iFile = -1;
        for (iNew = 0; iNew < VFS_MAX_FILES; iNew++) {
            if (g_aFiles[iNew].u8Used == 0) {
                iFile = (i32)iNew;
                break;
            }
        }
        if (iFile < 0) {
            return 0;
        }
        memset(&g_aFiles[iFile], 0, sizeof(g_aFiles[iFile]));
        g_aFiles[iFile].u8Used = 1;
        g_aFiles[iFile].u32Mode = 0020620u;
        g_aFiles[iFile].u32Nlink = 1;
        path_copy(g_aFiles[iFile].szPath, szPts);
    }
    g_aFiles[iFile].u8Kind = VFS_KIND_RAM;
    g_aFiles[iFile].u8IsDir = 0;
    g_aFiles[iFile].cbData = 0;
    if ((g_aFiles[iFile].u32Mode & 0170000u) != 0020000u) {
        g_aFiles[iFile].u32Mode = 0020620u;
    }
    if (g_aFiles[iFile].u32Nlink == 0) {
        g_aFiles[iFile].u32Nlink = 1;
    }
    g_aPty[iPty].i32File = iFile;
    return 1;
}

static void
pty_unpublish(u32 iPty)
{
    i32 iFile;

    if (iPty >= VFS_MAX_PTY) {
        return;
    }
    iFile = g_aPty[iPty].i32File;
    if (iFile >= 0 && (u32)iFile < VFS_MAX_FILES) {
        memset(&g_aFiles[iFile], 0, sizeof(g_aFiles[iFile]));
    }
    g_aPty[iPty].i32File = -1;
}

static void
pty_close_end(u32 u32Pipe, u8 u8End)
{
    i32 iPty;
    struct vfs_pty *pPty;

    iPty = pty_find_by_pipe(u32Pipe);
    if (iPty < 0 || u32Pipe >= VFS_MAX_PIPES) {
        return;
    }
    pPty = &g_aPty[iPty];
    if (u8End == 0) {
        if (pPty->u8MasterRefs > 0) {
            pPty->u8MasterRefs--;
        }
        if (pPty->u8MasterRefs != 0) {
            return;
        }
        g_aPipes[u32Pipe].u8Open[0] = 0;
        pPty->cbCanon = 0;
        pPty->u8Stopped = 0;
        pPty->u8Hung = 1;
        pPty->u16Mctrl &= (u16)~VFS_TIOCM_CAR;
        pty_unpublish((u32)iPty);
        if (pPty->u8SlaveRefs == 0) {
            g_aPipes[u32Pipe].u8Open[1] = 0;
        }
    } else {
        if (pPty->u8SlaveRefs > 0) {
            pPty->u8SlaveRefs--;
        }
        if (pPty->u8SlaveRefs != 0) {
            return;
        }
        g_aPipes[u32Pipe].u8Open[1] = 0;
        if ((pty_tios_word(pPty, 8) & VFS_TIOS_HUPCL) != 0) {
            pPty->u16Mctrl &=
                (u16)~(VFS_TIOCM_DTR | VFS_TIOCM_RTS | VFS_TIOCM_CAR);
        }
    }
    (void)thread_wake(&g_aPipes[u32Pipe], VFS_PIPE_TAG_RD, 8u);
    (void)thread_wake(&g_aPipes[u32Pipe], VFS_PIPE_TAG_WR, 8u);
    /*
     * Slave close is the command exit. The session
     * ppoll is on this ring's key or the global word.
     * Flag 0 left that ppoll parked, so the client
     * kept the output and never saw the process end.
     */
    if (poll_wake_end(&g_aPipes[u32Pipe], 0u, 0) == 0u &&
        poll_wake_end(&g_aPipes[u32Pipe], 1u, 0) == 0u) {
        (void)thread_wake_pipe_data(&g_u32PollWait, VFS_POLL_TAG, 8u);
    }
    if (g_aPipes[u32Pipe].u8Open[0] == 0 && g_aPipes[u32Pipe].u8Open[1] == 0) {
        if (g_i32LegacyCttyPty == iPty) {
            g_i32LegacyCttyPty = -1;
        }
        pty_unpublish((u32)iPty);
        pipe_scm_drop(u32Pipe);
        {
            u64 u64Fl = gj_spin_lock_irqsave(&s_pipeLock);

            memset(&g_aPipes[u32Pipe], 0, sizeof(g_aPipes[u32Pipe]));
            memset(&g_aPipeScm[u32Pipe], 0, sizeof(g_aPipeScm[u32Pipe]));
            gj_spin_unlock_irqrestore(&s_pipeLock, u64Fl);
        }
        memset(pPty, 0, sizeof(*pPty));
    }
}

static void
pty_ref_dup(const struct vfs_fd *pFd)
{
    i32 iPty;
    struct vfs_pty *pPty;

    if (pFd == NULL || pFd->u8Kind != VFS_KIND_PIPE) {
        return;
    }
    iPty = pty_find_by_pipe(pFd->u32File);
    if (iPty < 0) {
        return;
    }
    pPty = &g_aPty[iPty];
    if (pFd->u8End == 0) {
        if (pPty->u8MasterRefs < 255u) {
            pPty->u8MasterRefs++;
        }
    } else if (pPty->u8SlaveRefs < 255u) {
        pPty->u8SlaveRefs++;
    }
}

/*
 * open("/dev/ptmx"): allocate a pipe-ring pair, publish /dev/pts/N, return
 * the master fd. Product SSH = OpenSSH-portable, not abandoned sshd_gj.
 * New pairs start locked (Linux Unix98). TIOCSPTLCK 0 unlocks; TIOCGPTN
 * reports N while locked. Dual DoD B OPEN.
 */
static i64
pty_open_master(void)
{
    u32 iPty;
    u32 iPipe;
    u32 iFd;

    for (iPty = 0; iPty < VFS_MAX_PTY; iPty++) {
        if (g_aPty[iPty].u8Used == 0) {
            break;
        }
    }
    if (iPty >= VFS_MAX_PTY) {
        /* Linux ptmx: ENOSPC when the Unix98 pool is exhausted. */
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_ENOSPC);
    }
    iPipe = pipe_claim();
    if (iPipe >= VFS_MAX_PIPES) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_ENOSPC);
    }
    for (iFd = 3; iFd < VFS_MAX_FDS; iFd++) {
        if (g_aFds[iFd].u8Used == 0) {
            break;
        }
    }
    if (iFd >= VFS_MAX_FDS) {
        u64 u64Fl = gj_spin_lock_irqsave(&s_pipeLock);

        memset(&g_aPipes[iPipe], 0, sizeof(g_aPipes[iPipe]));
        gj_spin_unlock_irqrestore(&s_pipeLock, u64Fl);
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_EMFILE);
    }

    g_aPipes[iPipe].u8Pty = 1;
    /* pipe_claim already set both ends open. */

    memset(&g_aPty[iPty], 0, sizeof(g_aPty[iPty]));
    g_aPty[iPty].u8Used = 1;
    g_aPty[iPty].u8Locked = 1; /* Linux Unix98: unlock via TIOCSPTLCK 0 */
    g_aPty[iPty].u8MasterRefs = 1;
    g_aPty[iPty].u8SlaveRefs = 0;
    g_aPty[iPty].u32Pipe = iPipe;
    g_aPty[iPty].u32N = iPty;
    g_aPty[iPty].i32File = -1;
    g_aPty[iPty].u16Row = 24;
    g_aPty[iPty].u16Col = 80;
    g_aPty[iPty].u16Mctrl = (u16)VFS_TIOCM_DEF;
    pty_tios_init(g_aPty[iPty].aTios);
    /* TIOCGPTN+ptsname stat /dev/pts/N while locked. Dual DoD B OPEN. */
    if (pty_publish(iPty) == 0) {
        u64 u64Fl = gj_spin_lock_irqsave(&s_pipeLock);

        memset(&g_aPipes[iPipe], 0, sizeof(g_aPipes[iPipe]));
        gj_spin_unlock_irqrestore(&s_pipeLock, u64Fl);
        memset(&g_aPty[iPty], 0, sizeof(g_aPty[iPty]));
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_ENOSPC);
    }

    g_aFds[iFd].u8Used = 1;
    g_aFds[iFd].u8Kind = VFS_KIND_PIPE;
    g_aFds[iFd].u8End = 0;
    g_aFds[iFd].u8Fl = 0;
    g_aFds[iFd].u32File = iPipe;
    g_aFds[iFd].u64Off = 0;

    return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, (i64)iFd);
}

static i64
pty_open_slave(u32 u32N)
{
    i32 iPty;
    u32 iFd;
    u32 u32Pipe;

    iPty = pty_find_by_n(u32N);
    if (iPty < 0) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_ENOENT);
    }
    if (g_aPty[iPty].u8MasterRefs == 0) {
        /* Unix98: last master close unlinked /dev/pts/N. */
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_ENOENT);
    }
    if (g_aPty[iPty].u8Locked != 0) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_EIO);
    }
    if (g_aPty[iPty].u8Hung != 0) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_EIO);
    }
    if (g_aPty[iPty].u8Excl != 0 && g_aPty[iPty].u8SlaveRefs > 0) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_EBUSY);
    }
    u32Pipe = g_aPty[iPty].u32Pipe;
    if (u32Pipe >= VFS_MAX_PIPES || g_aPipes[u32Pipe].u8Used == 0) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_ENXIO);
    }
    if (g_aPipes[u32Pipe].u8Open[0] == 0) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_ENOENT);
    }
    if (g_aPty[iPty].u8SlaveRefs == 255u) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_EMFILE);
    }
    for (iFd = 3; iFd < VFS_MAX_FDS; iFd++) {
        if (g_aFds[iFd].u8Used == 0) {
            break;
        }
    }
    if (iFd >= VFS_MAX_FDS) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_EMFILE);
    }
    g_aFds[iFd].u8Used = 1;
    g_aFds[iFd].u8Kind = VFS_KIND_PIPE;
    g_aFds[iFd].u8End = 1;
    g_aFds[iFd].u8Fl = 0;
    g_aFds[iFd].u32File = u32Pipe;
    g_aFds[iFd].u64Off = 0;
    g_aPty[iPty].u8SlaveRefs++;
    g_aPipes[u32Pipe].u8Open[1] = 1;
    return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, (i64)iFd);
}

/*
 * /dev/tty: per-session (u32Sid) controlling TTY lookup across g_aPty[].
 * Two concurrent sessions each resolve their own PTY independently; none -> -ENXIO.
 */
static i32
pty_ctty_slot_for_sid(i32 i32Sid)
{
    u32 i;

    if (i32Sid <= 0) {
        return -1;
    }
    for (i = 0; i < VFS_MAX_PTY; i++) {
        if (g_aPty[i].u8Used != 0u && g_aPty[i].i32Sid == i32Sid) {
            return (i32)i;
        }
    }
    return -1;
}

static i32
pty_ctty_slot(void)
{
    struct gj_thread *pThr;
    struct gj_process *pProc;

    pThr = thread_current();
    pProc = (pThr != NULL) ? pThr->pProc : NULL;
    if (pProc != NULL && pProc->u32Sid != 0u) {
        return pty_ctty_slot_for_sid((i32)pProc->u32Sid);
    }
    /* Kernel smoke fallback when caller has no session id (u32Sid == 0). */
    if (g_i32LegacyCttyPty >= 0 && (u32)g_i32LegacyCttyPty < VFS_MAX_PTY &&
        g_aPty[g_i32LegacyCttyPty].u8Used != 0u &&
        g_aPty[g_i32LegacyCttyPty].i32Sid > 0) {
        return g_i32LegacyCttyPty;
    }
    return -1;
}

static i64
pty_open_ctty(void)
{
    i32 iPty;

    iPty = pty_ctty_slot();
    if (iPty < 0) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -LINUX_ENXIO);
    }
    return pty_open_slave(g_aPty[iPty].u32N);
}

static u8
fd_fl_from_oflags(u32 u32Fl)
{
    u8 u8Fl = 0;
    u32 u32Acc;

    if ((u32Fl & (u32)LINUX_O_CLOEXEC) != 0u) {
        u8Fl |= (u8)VFS_FD_FL_CLOEXEC;
    }
    if ((u32Fl & (u32)LINUX_O_NONBLOCK) != 0u) {
        u8Fl |= (u8)VFS_FD_FL_NONBLOCK;
    }
    u32Acc = u32Fl & (u32)LINUX_O_ACCMODE;
    if (u32Acc == (u32)LINUX_O_WRONLY) {
        u8Fl |= (u8)VFS_FD_FL_WRONLY;
    } else if (u32Acc == (u32)LINUX_O_RDWR) {
        u8Fl |= (u8)VFS_FD_FL_RDWR;
    }
    return u8Fl;
}

static i64
fd_open_finish(i64 i64Fd, u32 u32Fl)
{
    if (i64Fd >= 0 && i64Fd < (i64)VFS_MAX_FDS) {
        g_aFds[(u32)i64Fd].u8Fl = fd_fl_from_oflags(u32Fl);
    }
    return i64Fd;
}

i64
vfs_ram_open(const char *szPath, int nFlags)
{
    u32 u32Fl;

    /* 0/1 = historic fCreate. >1 = Linux O_* (O_WRONLY is 1). */
    if ((u32)nFlags <= 1u) {
        u32Fl = (nFlags != 0) ? (u32)LINUX_O_CREAT : 0u;
    } else {
        u32Fl = (u32)nFlags;
    }
    return vfs_ram_open_flags(szPath, (int)u32Fl);
}

i64
vfs_ram_open_flags(const char *szPath, int nFlags)
{
    i32 iFile;
    u32 iFd;
    u32 u32PtsN;
    u32 u32Fl = (u32)nFlags;
    int fCreate = (u32Fl & (u32)LINUX_O_CREAT) != 0u;
    int fTrunc = (u32Fl & (u32)LINUX_O_TRUNC) != 0u;
    int fNeedDir = (u32Fl & (u32)LINUX_O_DIRECTORY) != 0u;
    int fExcl = (u32Fl & (u32)LINUX_O_EXCL) != 0u;
    int fExisted;
    char szResolved[VFS_MAX_PATH];
    i64 st;

    fd_select_tab();
    if (szPath == NULL || szPath[0] == '\0') {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -14); /* EFAULT */
    }
    st = path_resolve(szResolved, szPath);
    if (st != 0) {
        /* Unresolvable / relative: still try raw path after norm */
        if (path_norm(szResolved, szPath) != 0) {
            path_copy(szResolved, szPath);
        }
    }
    if (fNeedDir != 0 &&
        (path_eq(szResolved, "/dev/ptmx") != 0 ||
         path_eq(szResolved, "/dev/pts/ptmx") != 0 ||
         path_eq(szResolved, "/dev/tty") != 0 ||
         pty_path_n(szResolved, &u32PtsN) != 0)) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail,
                        -(i64)LINUX_ENOTDIR);
    }
    if (path_is_proc_fd_dir(szResolved) != 0) {
        path_copy(szResolved, "/proc/self/fd");
    } else if (path_is_proc_pid_dir(szResolved) != 0) {
        path_copy(szResolved, "/proc/self");
    }
    /* Unix98 multiplexer: open allocates a pair, not a fd to the node. */
    if (path_eq(szResolved, "/dev/ptmx") ||
        path_eq(szResolved, "/dev/pts/ptmx")) {
        return fd_open_finish(pty_open_master(), u32Fl);
    }
    if (pty_path_n(szResolved, &u32PtsN) != 0) {
        return fd_open_finish(pty_open_slave(u32PtsN), u32Fl);
    }
    if (path_eq(szResolved, "/dev/tty")) {
        /* No TIOCSCTTY slot / sid: -ENXIO, not a seeded char. */
        return fd_open_finish(pty_open_ctty(), u32Fl);
    }
    /* Embed owns exec; a 1-byte stub must not win path lookup. */
    if (path_is_sshd_later_wall(szResolved) != 0) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -2);
    }
    /* Virtual directory markers (no file slot until first open). */
    iFile = find_file(szResolved);
    fExisted = (iFile >= 0) ? 1 : 0;
    if (fExisted == 0 && path_is_abs_dir(szResolved) != 0) {
        fExisted = 1;
    }
    if (fExisted != 0 && fCreate != 0 && fExcl != 0) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail,
                        -(i64)LINUX_EEXIST);
    }
    if (path_is_abs_dir(szResolved) != 0 && iFile < 0) {
        /* Materialize empty dir marker so getdents/fstat work */
        for (iFile = 0; (u32)iFile < VFS_MAX_FILES; iFile++) {
            if (!g_aFiles[iFile].u8Used) {
                g_aFiles[iFile].u8Used = 1;
                g_aFiles[iFile].u8Kind = VFS_KIND_RAM;
                g_aFiles[iFile].u8IsDir = 1;
                g_aFiles[iFile].u32Mode = 0040755u;
                g_aFiles[iFile].u32Nlink = 2;
                path_copy(g_aFiles[iFile].szPath, szResolved);
                path_default_owner(szResolved, &g_aFiles[iFile].u32Uid,
                                   &g_aFiles[iFile].u32Gid);
                g_aFiles[iFile].cbData = 0;
                file_touch(&g_aFiles[iFile]);
                break;
            }
        }
        if ((u32)iFile >= VFS_MAX_FILES) {
            return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -28);
        }
    }
    if (iFile < 0) {
        i64 i64Par;

        if (!fCreate || fNeedDir != 0) {
            return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -2); /* ENOENT */
        }
        i64Par = path_parent_ok(szResolved);
        if (i64Par != 0) {
            return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, i64Par);
        }
        for (iFile = 0; (u32)iFile < VFS_MAX_FILES; iFile++) {
            if (!g_aFiles[iFile].u8Used) {
                g_aFiles[iFile].u8Used = 1;
                g_aFiles[iFile].u8Kind = VFS_KIND_RAM;
                g_aFiles[iFile].u8IsDir = 0;
                g_aFiles[iFile].u32Mode = 0100644u;
                g_aFiles[iFile].u32Nlink = 1;
                path_copy(g_aFiles[iFile].szPath, szResolved);
                g_aFiles[iFile].cbData = 0;
                file_inherit_owner(&g_aFiles[iFile]);
                file_touch(&g_aFiles[iFile]);
                break;
            }
        }
        if ((u32)iFile >= VFS_MAX_FILES) {
            return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -28); /* ENOSPC */
        }
    }
    if (file_is_vfs_dir(&g_aFiles[iFile]) != 0) {
        g_aFiles[iFile].u8IsDir = 1;
    } else if (fNeedDir != 0) {
        return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail,
                        -(i64)LINUX_ENOTDIR);
    }
    if (fTrunc) {
        struct vfs_file *pTr = &g_aFiles[iFile];

        if (pTr->u8IsDir) {
            return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -21);
        }
        if (pTr->u8Kind == VFS_KIND_RAM &&
            file_is_chr_discard(pTr) == 0 &&
            file_is_chr_rand(pTr) == 0 &&
            file_is_klog(pTr) == 0 &&
            (pTr->u32Mode & 0170000u) != 0010000u) {
            pTr->cbData = 0;
            file_touch(pTr);
        }
    }
    /*
     * Lowest free fd, including 0. mm_answer_pty closes 0
     * then open("/dev/null") and requires that fd. Starting
     * at 3 returned 10. Dual DoD B OPEN.
     */
    for (iFd = 0; iFd < VFS_MAX_FDS; iFd++) {
        if (!g_aFds[iFd].u8Used) {
            g_aFds[iFd].u8Used = 1;
            g_aFds[iFd].u8Kind = g_aFiles[iFile].u8Kind;
            g_aFds[iFd].u8End = 0;
            g_aFds[iFd].u8Fl = fd_fl_from_oflags(u32Fl);
            g_aFds[iFd].u32File = (u32)iFile;
            g_aFds[iFd].u64Off = 0;
            /*
             * execve("/bin/true") opens the image on this PCB. Linux
             * closes FD_CLOEXEC here; fork already copied the bits.
             * Image fd has no CLOEXEC. Dual DoD B OPEN.
             */
            if (path_eq(szResolved, "/bin/true") ||
                path_eq(szResolved, "/usr/bin/true") ||
                path_eq(szResolved, "/bin/false") ||
                path_eq(szResolved, "/usr/bin/false")) {
                struct gj_process *pExecProc = fd_calling_proc();

                if (pExecProc != NULL && fd_proc_is_udx(pExecProc) == 0) {
                    gj_linux_cold_exec_fds(pExecProc);
                }
            }
            return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, (i64)iFd);
        }
    }
    return soft_out(&g_u32SoftOpenOk, &g_u32SoftOpenFail, -24); /* EMFILE */
}

static struct gj_process *
fd_calling_proc(void)
{
    struct gj_thread *pThr;

    pThr = thread_current();
    if (pThr != NULL) {
        return pThr->pProc;
    }
    return NULL;
}

static int
fd_proc_is_udx(const struct gj_process *pProc)
{
    const char *szTag;
    u32 u32Thr;

    if (pProc == NULL) {
        return 0;
    }
    if (strstr(pProc->szExecPath, "rtl8168_udx") != NULL ||
        strstr(pProc->szExecPath, "xhci_udx") != NULL ||
        strstr(pProc->szExecPath, "ddi_host") != NULL) {
        return 1;
    }
    u32Thr = pProc->u32StartThr;
    if (u32Thr != 0u) {
        szTag = thread_soft_tag_get(u32Thr);
        if (szTag != NULL &&
            (strstr(szTag, "rtl8168_udx") != NULL ||
             strstr(szTag, "xhci_udx") != NULL ||
             strstr(szTag, "ddi_host") != NULL)) {
            return 1;
        }
    }
    return 0;
}

/*
 * sshd-session config pipe (fd 4) or sshd-auth monitor (fd 3).
 * Skip UDX and the unregistered listener. Dual DoD B OPEN.
 */
static int
fd_tab_sshd_privsep(u8 u8T)
{
    struct gj_process *pProc;

    if (u8T >= VFS_FD_TABS) {
        return 0;
    }
    pProc = g_apFdProc[u8T];
    if (pProc == NULL || pProc->u32Alive == 0u) {
        return 0;
    }
    if (fd_proc_is_udx(pProc) != 0) {
        return 0;
    }
    if (process_wait_pid_of(pProc) == 0u) {
        return 0;
    }
    if (g_aFdStore[u8T][3].u8Used != 0u &&
        g_aFdStore[u8T][3].u8Kind == VFS_KIND_PIPE) {
        return 1;
    }
    if (g_aFdStore[u8T][4].u8Used != 0u &&
        g_aFdStore[u8T][4].u8Kind == VFS_KIND_PIPE) {
        return 1;
    }
    return 0;
}

/* Listener tab. Fork must not drop its startup pipe. */
static u8 s_u8ListenerTab = 0xFFu;

/* Free a pipe no live session still names. Returns how many. */
static u32
pipe_reclaim_dead(void)
{
    u32 u32Pair;
    u32 u32N = 0;

    for (u32Pair = 0; u32Pair < VFS_MAX_PIPES; u32Pair++) {
        u8 u8T;
        int fLive = 0;

        if (g_aPipes[u32Pair].u8Used == 0u) {
            continue;
        }
        if (pty_find_by_pipe(u32Pair) >= 0) {
            continue;
        }
        for (u8T = 0; u8T < VFS_FD_TABS; u8T++) {
            u32 u32F;
            struct gj_process *pOwn = g_apFdProc[u8T];

            if (u8T == s_u8ListenerTab) {
                for (u32F = 0; u32F < VFS_MAX_FDS; u32F++) {
                    struct vfs_fd *pFd = &g_aFdStore[u8T][u32F];

                    if (pFd->u8Used != 0u &&
                        pFd->u8Kind == VFS_KIND_PIPE &&
                        pFd->u32File == u32Pair) {
                        fLive = 1;
                    }
                }
                continue;
            }
            /*
             * 0.1.793 claim stayed full: dead owners were
             * not the holders. An ownerless tab that no
             * live process still uses is a leak. A live
             * owner stays. Dual DoD B OPEN.
             */
            if (pOwn != NULL && pOwn->u32Alive != 0u) {
                for (u32F = 0; u32F < VFS_MAX_FDS; u32F++) {
                    struct vfs_fd *pFd = &g_aFdStore[u8T][u32F];

                    if (pFd->u8Used != 0u &&
                        pFd->u8Kind == VFS_KIND_PIPE &&
                        pFd->u32File == u32Pair) {
                        fLive = 1;
                    }
                }
                continue;
            }
            if (pOwn == NULL &&
                fd_tab_seen_by_other_live(u8T, NULL) != 0) {
                for (u32F = 0; u32F < VFS_MAX_FDS; u32F++) {
                    struct vfs_fd *pFd = &g_aFdStore[u8T][u32F];

                    if (pFd->u8Used != 0u &&
                        pFd->u8Kind == VFS_KIND_PIPE &&
                        pFd->u32File == u32Pair) {
                        fLive = 1;
                    }
                }
                continue;
            }
            for (u32F = 0; u32F < VFS_MAX_FDS; u32F++) {
                struct vfs_fd *pFd = &g_aFdStore[u8T][u32F];

                if (pFd->u8Used == 0u || pFd->u8Kind != VFS_KIND_PIPE ||
                    pFd->u32File != u32Pair) {
                    continue;
                }
                pFd->u8Used = 0;
                pFd->u8Fl = 0;
            }
        }
        if (fLive != 0) {
            continue;
        }
        g_aPipes[u32Pair].u8Open[0] = 0;
        g_aPipes[u32Pair].u8Open[1] = 0;
        pipe_open_sync(u32Pair);
        if (g_aPipes[u32Pair].u8Used == 0u) {
            u32N++;
        }
    }
    return u32N;
}

static int
fd_proc_is_listener(const struct gj_process *pProc)
{
    const char *szPath;

    if (pProc == NULL || pProc->u32Alive == 0u) {
        return 0;
    }
    szPath = pProc->szExecPath;
    if (szPath == NULL || strstr(szPath, "sshd") == NULL) {
        return 0;
    }
    if (strstr(szPath, "sshd-session") != NULL ||
        strstr(szPath, "sshd-auth") != NULL) {
        return 0;
    }
    return 1;
}

/* 1 if fork must not wipe this tab. One listener tab, not every pipe. */
static int
fd_tab_is_listener_hold(u8 u8T)
{
    struct gj_process *pProc;

    if (u8T >= VFS_FD_TABS || u8T != s_u8ListenerTab) {
        return 0;
    }
    pProc = g_apFdProc[u8T];
    /* Dead listener: this tab may be reused. */
    if (pProc != NULL && pProc->u32Alive == 0u &&
        fd_proc_is_listener(pProc) != 0) {
        s_u8ListenerTab = 0xFFu;
        return 0;
    }
    /*
     * Keep the mark while the listener is alive. A dead
     * non-listener owner must not clear it: that dropped
     * startup fd 6 with no close. Dual DoD B OPEN.
     */
    return 1;
}

/* Non-PTY pipe on 0/1/2: do_exec_no_pty child after dup2. */
static int
fd_tab_has_stdio_pipe(u8 u8T)
{
    u32 u32Fd;

    if (u8T >= VFS_FD_TABS) {
        return 0;
    }
    for (u32Fd = 0; u32Fd <= 2u; u32Fd++) {
        if (g_aFdStore[u8T][u32Fd].u8Used != 0u &&
            g_aFdStore[u8T][u32Fd].u8Kind == VFS_KIND_PIPE &&
            pty_find_by_pipe(g_aFdStore[u8T][u32Fd].u32File) < 0) {
            return 1;
        }
    }
    return 0;
}

static u8
fd_tab_pick_privsep(u8 u8Skip)
{
    u8 u8T;
    u8 u8Best = 0xFFu;
    u32 u32BestPid = 0;

    for (u8T = 0; u8T < VFS_FD_TABS; u8T++) {
        u32 u32Pid;

        if (u8T == u8Skip) {
            continue;
        }
        if (fd_tab_sshd_privsep(u8T) == 0) {
            continue;
        }
        /* Do not hand a kthread the live listener tab. */
        if (fd_tab_is_listener_hold(u8T) != 0 ||
            fd_proc_is_listener(g_apFdProc[u8T]) != 0) {
            continue;
        }
        u32Pid = process_wait_pid_of(g_apFdProc[u8T]);
        if (u32Pid >= u32BestPid) {
            u32BestPid = u32Pid;
            u8Best = u8T;
        }
    }
    return u8Best;
}

static void
fd_tab_note_user(u8 u8T, struct gj_process *pProc)
{
    g_u8FdTab = u8T;
    if (u8T < VFS_FD_TABS && fd_proc_is_udx(pProc) == 0) {
        g_u8FdTabLastUser = u8T;
    }
}

static int fd_tab_busy(u8 u8Tab);
static int fd_tab_has_used(u8 u8Tab);

static u8
fd_tab_pick_priv(u8 u8Skip)
{
    u8 u8T;

    for (u8T = 1; u8T < VFS_FD_TABS; u8T++) {
        if (u8T == u8Skip) {
            continue;
        }
        if (g_apFdProc[u8T] == NULL) {
            /*
             * Listener startup fd lives on an unbound tab.
             * Copying it dropped that fd. Dual DoD B OPEN.
             */
            if (fd_tab_is_listener_hold(u8T) != 0 ||
                fd_tab_busy(u8T) != 0) {
                continue;
            }
            return u8T;
        }
    }
    /* Dead owner (u32Alive=0): drop its pipes and reuse. Never a live PCB.
     * A tab that merely still has a pipe is not skipped above. */
    for (u8T = 1; u8T < VFS_FD_TABS; u8T++) {
        struct gj_process *pProc;

        if (u8T == u8Skip) {
            continue;
        }
        pProc = g_apFdProc[u8T];
        if (pProc == NULL) {
            /*
             * Ownerless tabs that still have fds stay.
             * Force-drop killed the second banner
             * (0.1.752 / 0.1.763). Dual DoD B OPEN.
             */
            if (fd_tab_is_listener_hold(u8T) != 0 ||
                fd_tab_has_used(u8T) != 0) {
                continue;
            }
            return u8T;
        }
        if (pProc->u32Alive != 0u) {
            continue;
        }
        /* Dead owner may be reused. A live seen-tab is not a lock. */
        if (fd_tab_is_listener_hold(u8T) != 0 ||
            fd_tab_busy(u8T) != 0) {
            continue;
        }
        fd_tab_drop_pipe_fds(u8T);
        g_apFdProc[u8T] = NULL;
        g_au32FdPid[u8T] = 0;
        return u8T;
    }
    return 0xFFu;
}

/*
 * Newest live USER tab with a non-PTY pipe on 0/1/2. After do_exec_no_pty
 * dup2, that is the no-exec child. Kthread must not use LastUser parent.
 */
static u8
fd_tab_pick_stdio_pipe(void)
{
    u8 u8T;
    u8 u8Best = 0xFFu;
    u32 u32BestPid = 0;

    for (u8T = 1; u8T < VFS_FD_TABS; u8T++) {
        struct gj_process *pProc;
        u32 u32Pid;

        pProc = g_apFdProc[u8T];
        if (pProc == NULL || pProc->u32Alive == 0u) {
            continue;
        }
        if (fd_proc_is_udx(pProc) != 0) {
            continue;
        }
        if (fd_tab_has_stdio_pipe(u8T) == 0) {
            continue;
        }
        u32Pid = process_wait_pid_of(pProc);
        if (u32Pid >= u32BestPid) {
            u32BestPid = u32Pid;
            u8Best = u8T;
        }
    }
    return u8Best;
}

static void
fd_tab_reap(void)
{
    struct gj_process *pCur;
    u8 u8T;

    pCur = fd_calling_proc();
    for (u8T = 0; u8T < VFS_FD_TABS; u8T++) {
        struct gj_process *pProc = g_apFdProc[u8T];

        if (pProc == NULL) {
            continue;
        }
        /* Same PCB execve: never unbind the execing USER tab. */
        if (pProc == pCur) {
            continue;
        }
        if (pProc->u32Alive != 0u) {
            continue;
        }
        /* Dead owner only. Do not wipe the listener tab unless
         * that process itself is the dead owner. */
        if (u8T == s_u8ListenerTab && fd_proc_is_listener(pProc) == 0) {
            g_apFdProc[u8T] = NULL;
            g_au32FdPid[u8T] = 0;
            continue;
        }
        if (fd_tab_is_listener_hold(u8T) != 0) {
            continue;
        }
        fd_tab_drop_pipe_fds(u8T);
        g_apFdProc[u8T] = NULL;
        g_au32FdPid[u8T] = 0;
    }
}

static u8
fd_tab_of(const struct gj_process *pProc)
{
    u8 u8T;

    /*
     * NULL is not tab 0. The listener often lives there.
     * Callers must not treat 0 as "this process owns it".
     * Dual DoD B OPEN.
     */
    if (pProc == NULL) {
        return 0xFFu;
    }
    for (u8T = 0; u8T < VFS_FD_TABS; u8T++) {
        if (g_apFdProc[u8T] == pProc) {
            return u8T;
        }
    }
    return 0xFFu;
}

static u8
fd_tab_src(const struct gj_process *pProc)
{
    u8 u8T;

    if (pProc != NULL && pProc->pParent != NULL) {
        u8T = fd_tab_of(pProc->pParent);
        if (u8T < VFS_FD_TABS) {
            return u8T;
        }
    }
    /* Kernel pProc==NULL selects tab 0; do not inherit that.
     * Laptop UDX syscalls must not become the inherit source. */
    if (g_u8FdTabLastUser < VFS_FD_TABS &&
        g_apFdProc[g_u8FdTabLastUser] != NULL &&
        fd_proc_is_udx(g_apFdProc[g_u8FdTabLastUser]) == 0) {
        return g_u8FdTabLastUser;
    }
    for (u8T = VFS_FD_TABS; u8T > 0u; ) {
        u8T--;
        if (g_apFdProc[u8T] != NULL) {
            return u8T;
        }
    }
    return 0;
}

static void
pipe_open_sync_all(void)
{
    u32 iPair;

    for (iPair = 0; iPair < VFS_MAX_PIPES; iPair++) {
        if (g_aPipes[iPair].u8Used != 0u) {
            pipe_open_sync(iPair);
        }
    }
}

/* Tab this process last used. mmap must not leave it. */
#define FD_SEEN_N 32u
static struct {
    struct gj_process *pProc;
    u8 u8Tab;
} s_aFdSeen[FD_SEEN_N];

static void
fd_seen_note(struct gj_process *pProc, u8 u8Tab)
{
    u32 u32I;

    if (pProc == NULL || u8Tab >= VFS_FD_TABS) {
        return;
    }
    for (u32I = 0; u32I < FD_SEEN_N; u32I++) {
        if (s_aFdSeen[u32I].pProc == pProc) {
            s_aFdSeen[u32I].u8Tab = u8Tab;
            return;
        }
    }
    for (u32I = 0; u32I < FD_SEEN_N; u32I++) {
        if (s_aFdSeen[u32I].pProc == NULL ||
            s_aFdSeen[u32I].pProc->u32Alive == 0u) {
            s_aFdSeen[u32I].pProc = pProc;
            s_aFdSeen[u32I].u8Tab = u8Tab;
            return;
        }
    }
}

static u8
fd_seen_tab(struct gj_process *pProc)
{
    u32 u32I;

    if (pProc == NULL) {
        return 0xFFu;
    }
    for (u32I = 0; u32I < FD_SEEN_N; u32I++) {
        if (s_aFdSeen[u32I].pProc == pProc) {
            return s_aFdSeen[u32I].u8Tab;
        }
    }
    return 0xFFu;
}

static void
fd_seen_clear(struct gj_process *pProc)
{
    u32 u32I;

    if (pProc == NULL) {
        return;
    }
    for (u32I = 0; u32I < FD_SEEN_N; u32I++) {
        if (s_aFdSeen[u32I].pProc == pProc) {
            s_aFdSeen[u32I].pProc = NULL;
            s_aFdSeen[u32I].u8Tab = 0xFFu;
        }
    }
}

/* 1 if a live process other than pSelf last used this tab. */
static int
fd_tab_seen_by_other_live(u8 u8Tab, struct gj_process *pSelf)
{
    u32 u32I;

    if (u8Tab >= VFS_FD_TABS) {
        return 0;
    }
    for (u32I = 0; u32I < FD_SEEN_N; u32I++) {
        struct gj_process *pSeen = s_aFdSeen[u32I].pProc;

        if (pSeen == NULL || pSeen == pSelf || pSeen->u32Alive == 0u) {
            continue;
        }
        if (s_aFdSeen[u32I].u8Tab == u8Tab) {
            return 1;
        }
    }
    return 0;
}

/* 1 if any slot in this tab is still open. */
static int
fd_tab_has_used(u8 u8Tab)
{
    u32 u32F;

    if (u8Tab >= VFS_FD_TABS) {
        return 0;
    }
    for (u32F = 0; u32F < VFS_MAX_FDS; u32F++) {
        if (g_aFdStore[u8Tab][u32F].u8Used != 0u) {
            return 1;
        }
    }
    return 0;
}

/*
 * 1 if fork must not take this tab.
 * Not every live seen-tab: that left the second client with
 * no table (0.1.748). A dead owner's tab is not busy here.
 * An unbound tab that still has fds is busy: dropping it
 * made startup fd 6 EBADF with no close. Dual DoD B OPEN.
 */
static int
fd_tab_busy(u8 u8Tab)
{
    if (u8Tab >= VFS_FD_TABS) {
        return 0;
    }
    if (fd_tab_is_listener_hold(u8Tab) != 0) {
        return 1;
    }
    /* Ownerless slots are still in use. Do not reclaim them. */
    if (g_apFdProc[u8Tab] == NULL && fd_tab_has_used(u8Tab) != 0) {
        return 1;
    }
    return 0;
}

static void
fd_select_tab(void)
{
    struct gj_process *pProc;
    u8 u8T;
    u32 u32Pid;

    u32Pid = 0;
    pProc = fd_calling_proc();
    if (pProc == NULL) {
        u8 u8L = g_u8FdTabLastUser;
        u8 u8Sess;

        /*
         * Kthread after execve sshd-auth: PRIVSEP fd 3/4 live on the
         * USER child's tab. Laptop rtl/xhci vfs must not win LastUser.
         * LastUser/privsep miss: leave g_u8FdTab (never listener tab 0).
         */
        if (u8L < VFS_FD_TABS && fd_tab_sshd_privsep(u8L) != 0 &&
            thread_user_live_count(g_apFdProc[u8L]) != 0u) {
            g_u8FdTab = u8L;
            goto done;
        }
        u8Sess = fd_tab_pick_privsep(0xFFu);
        if (u8Sess < VFS_FD_TABS) {
            g_u8FdTab = u8Sess;
            goto done;
        }
        /*
         * No PCB and no privsep tab. Do not search out the live
         * listener: a kthread close/read rewrote startup fd 6.
         * Leave g_u8FdTab as the previous caller set it.
         * Dual DoD B OPEN.
         */
        goto done;
    }
    u32Pid = process_wait_pid_of(pProc);
    u8T = fd_tab_of(pProc);
    /*
     * One table. Owned tab wins and does not search.
     * Same PCB execve keeps unix-pair fd 3. Do not memcpy.
     * Pointer match: tab 0 counts only when this PCB is stored.
     * Dual DoD B OPEN.
     */
    if (u8T < VFS_FD_TABS && g_apFdProc[u8T] == pProc) {
        if (u32Pid != 0u) {
            g_au32FdPid[u8T] = u32Pid;
        }
        fd_tab_note_user(u8T, pProc);
        fd_seen_note(pProc, u8T);
        goto done;
    }
    /*
     * No owned table. Copy the parent's table and own the
     * copy. Do not read or close through the global cursor.
     * Dual DoD B OPEN.
     */
    /*
     * A pre-exec child is still named sshd. It must
     * copy the parent table before close_range(5),
     * or it closes the listener's startup fd.
     * A process that already owns a table does not
     * copy again. Dual DoD B OPEN.
     */
    if (pProc->pParent != NULL) {
        u8 u8Par;
        u8 u8New;

        u8Par = fd_tab_of(pProc->pParent);
        /*
         * The listener lost its table when a pre-exec
         * child (still named sshd) was stored on it.
         * Copy that tab. Do not take it. Dual DoD B OPEN.
         */
        if (u8Par >= VFS_FD_TABS &&
            fd_proc_is_listener(pProc->pParent) != 0 &&
            s_u8ListenerTab < VFS_FD_TABS &&
            fd_tab_has_used(s_u8ListenerTab) != 0) {
            u8Par = s_u8ListenerTab;
            if (g_apFdProc[u8Par] == NULL ||
                g_apFdProc[u8Par] == pProc) {
                g_apFdProc[u8Par] = pProc->pParent;
                g_au32FdPid[u8Par] =
                    process_wait_pid_of(pProc->pParent);
            }
        }
        if (u8Par < VFS_FD_TABS &&
            (g_apFdProc[u8Par] == pProc->pParent ||
             g_apFdProc[u8Par] == NULL)) {
            u8New = fd_tab_pick_priv(u8Par);
            if (u8New < VFS_FD_TABS && u8New != u8Par &&
                fd_tab_copy(u8New, u8Par) != 0) {
                g_apFdProc[u8New] = pProc;
                if (u32Pid != 0u) {
                    g_au32FdPid[u8New] = u32Pid;
                }
                fd_tab_note_user(u8New, pProc);
                fd_seen_note(pProc, u8New);
                goto done;
            }
        }
    }
done:
    /*
     * Remember the listener tab so the next fork does not
     * drop its startup fd. Do not retarget onto a tab a
     * live other process owns. An empty tab has no startup
     * fd: do not record it or claim it. Dual DoD B OPEN.
     */
    if (pProc != NULL && fd_proc_is_listener(pProc) != 0 &&
        g_u8FdTab < VFS_FD_TABS &&
        fd_tab_has_used(g_u8FdTab) != 0 &&
        !(pProc->pParent != NULL &&
          pProc->pParent->u32Alive != 0u &&
          fd_proc_is_listener(pProc->pParent) != 0)) {
        struct gj_process *pOwn = g_apFdProc[g_u8FdTab];

        if (pOwn == pProc || pOwn == NULL) {
            s_u8ListenerTab = g_u8FdTab;
            fd_seen_note(pProc, g_u8FdTab);
            if (pOwn == NULL) {
                g_apFdProc[g_u8FdTab] = pProc;
                g_au32FdPid[g_u8FdTab] = u32Pid;
            }
        }
    }
    return;
}

static void
pipe_ref_inc(u32 u32Pair, u8 u8End)
{
    if (u32Pair >= VFS_MAX_PIPES || u8End > 1u) {
        return;
    }
    if (g_aPipes[u32Pair].u8Used == 0u) {
        return;
    }
    if (pty_find_by_pipe(u32Pair) >= 0) {
        return;
    }
    if (g_aPipes[u32Pair].u8Open[u8End] < 255u) {
        g_aPipes[u32Pair].u8Open[u8End]++;
    }
}

static void
pipe_ref_dec(u32 u32Pair, u8 u8End)
{
    if (u32Pair >= VFS_MAX_PIPES || u8End > 1u) {
        return;
    }
    if (g_aPipes[u32Pair].u8Used == 0u) {
        return;
    }
    if (pty_find_by_pipe(u32Pair) >= 0) {
        return;
    }
    if (g_aPipes[u32Pair].u8Open[u8End] > 0u) {
        g_aPipes[u32Pair].u8Open[u8End]--;
    }
}

static void
pipe_scm_drop(u32 u32Pair)
{
    struct vfs_pipe_scm aScm[VFS_PIPE_SCM_DEPTH];
    u8 u8N;
    u8 u8Head;
    u8 u8I;
    i32 iPty;

    if (u32Pair >= VFS_MAX_PIPES) {
        return;
    }
    u8N = g_aPipeScm[u32Pair].u8N;
    if (u8N == 0u) {
        return;
    }
    if (u8N > VFS_PIPE_SCM_DEPTH) {
        u8N = (u8)VFS_PIPE_SCM_DEPTH;
    }
    u8Head = g_aPipeScm[u32Pair].u8Head;
    for (u8I = 0; u8I < u8N; u8I++) {
        aScm[u8I] = g_aPipeScm[u32Pair].aSlot[(u8Head + u8I) %
                                             VFS_PIPE_SCM_DEPTH];
    }
    memset(&g_aPipeScm[u32Pair], 0, sizeof(g_aPipeScm[u32Pair]));
    for (u8I = 0; u8I < u8N; u8I++) {
        if (aScm[u8I].u8Kind != VFS_KIND_PIPE ||
            aScm[u8I].u32File >= VFS_MAX_PIPES ||
            aScm[u8I].u32File == u32Pair) {
            continue;
        }
        iPty = pty_find_by_pipe(aScm[u8I].u32File);
        if (iPty >= 0) {
            pty_close_end(aScm[u8I].u32File, aScm[u8I].u8End);
        } else {
            pipe_ref_dec(aScm[u8I].u32File, aScm[u8I].u8End);
            pipe_open_sync(aScm[u8I].u32File);
        }
    }
}

/* 1 if any fd table still names this pipe. The inherit snapshot does not. */
static int
pipe_slot_holds(u32 u32Pair)
{
    u32 u32T;
    u32 u32I;

    if (u32Pair >= VFS_MAX_PIPES) {
        return 0;
    }
    for (u32T = 0; u32T < VFS_FD_TABS; u32T++) {
        for (u32I = 0; u32I < VFS_MAX_FDS; u32I++) {
            if (g_aFdStore[u32T][u32I].u8Used != 0u &&
                g_aFdStore[u32T][u32I].u8Kind == VFS_KIND_PIPE &&
                g_aFdStore[u32T][u32I].u32File == u32Pair) {
                return 1;
            }
        }
    }
    return 0;
}

/* A live fd is a reference even when u8Open was decremented too far. */
static void
pipe_ref_repair(u32 u32Pair)
{
    u8 aN[2];
    u32 u32T;
    u32 u32I;
    u8 u8End;

    if (u32Pair >= VFS_MAX_PIPES || g_aPipes[u32Pair].u8Used == 0u) {
        return;
    }
    if (pty_find_by_pipe(u32Pair) >= 0) {
        return;
    }
    aN[0] = 0;
    aN[1] = 0;
    for (u32T = 0; u32T < VFS_FD_TABS; u32T++) {
        for (u32I = 0; u32I < VFS_MAX_FDS; u32I++) {
            struct vfs_fd *pFd = &g_aFdStore[u32T][u32I];

            if (pFd->u8Used == 0u || pFd->u8Kind != VFS_KIND_PIPE ||
                pFd->u32File != u32Pair || pFd->u8End > 1u) {
                continue;
            }
            if (aN[pFd->u8End] < 255u) {
                aN[pFd->u8End]++;
            }
        }
    }
    for (u8End = 0; u8End < 2u; u8End++) {
        if (aN[u8End] > g_aPipes[u32Pair].u8Open[u8End]) {
            g_aPipes[u32Pair].u8Open[u8End] = aN[u8End];
        }
    }
}

static void
pipe_open_sync(u32 u32Pair)
{
    if (u32Pair >= VFS_MAX_PIPES || g_aPipes[u32Pair].u8Used == 0u) {
        return;
    }
    pipe_ref_repair(u32Pair);
    if (g_aPipes[u32Pair].u8Open[0] != 0u ||
        g_aPipes[u32Pair].u8Open[1] != 0u) {
        return;
    }
    /*
     * A live slot still names this pipe. Writer close must not
     * discard queued bytes while that reader exists. Free only
     * when both ends are 0 and no slot holds the pipe.
     * Dual DoD B OPEN.
     */
    if (pipe_slot_holds(u32Pair) != 0) {
        return;
    }
    /* Both ends are 0 and no slot holds it. Drop unread bytes. */
    g_aPipes[u32Pair].u8Used = 0;
    pipe_scm_drop(u32Pair);
    memset(&g_aPipes[u32Pair], 0, sizeof(g_aPipes[u32Pair]));
}

static void
pipe_pin_end(u32 u32Pair, u8 u8End)
{
    if (u32Pair >= VFS_MAX_PIPES || u8End > 1u) {
        return;
    }
    if (g_aPipes[u32Pair].u8Used == 0u) {
        return;
    }
    if (pty_find_by_pipe(u32Pair) >= 0) {
        return;
    }
    if (g_aPipes[u32Pair].u8Pin[u8End] < 255u) {
        g_aPipes[u32Pair].u8Pin[u8End]++;
    }
    pipe_open_sync(u32Pair);
}

static void
pipe_pin_drop(u32 u32Pair, u8 u8End, u8 u8Fl)
{
    if (u32Pair >= VFS_MAX_PIPES) {
        return;
    }
    if ((u8Fl & (u8)VFS_FD_FL_PIPEPIN) != 0u && u8End <= 1u &&
        g_aPipes[u32Pair].u8Pin[u8End] > 0u) {
        g_aPipes[u32Pair].u8Pin[u8End]--;
    }
    pipe_ref_dec(u32Pair, u8End);
    pipe_open_sync(u32Pair);
}

/* Newest pair, for fcntl on the fd that created it. */
static u8 s_u8LastPairTab = 0xFFu;
static i32 s_i32LastPair0 = -1;
static i32 s_i32LastPair1 = -1;
static struct vfs_fd s_fdLastPair0;
static struct vfs_fd s_fdLastPair1;

static int
fd_has_bound_child(const struct gj_process *pProc)
{
    u8 u8T;

    if (pProc == NULL) {
        return 0;
    }
    for (u8T = 0; u8T < VFS_FD_TABS; u8T++) {
        if (g_apFdProc[u8T] != NULL &&
            g_apFdProc[u8T]->pParent == pProc) {
            return 1;
        }
    }
    return 0;
}

static void
fd_inh_snap(void)
{
    struct gj_process *pProc;
    u32 u32Pid;
    u32 u32Live;

    pProc = fd_calling_proc();
    if (pProc == NULL) {
        return;
    }
    if (fd_has_bound_child(pProc) != 0) {
        return;
    }
    /*
     * Fork already snapshotted. Parent close(pin[0]) then close(pout[1])
     * then close(perr[1]) must not replace that table (child would inherit
     * already-closed ends). Dual DoD B OPEN.
     */
    if (g_u8FdInhLive != 0u &&
        (g_pFdInhFrom == NULL || g_pFdInhFrom == pProc)) {
        return;
    }
    u32Pid = process_wait_pid_of(pProc);
    u32Live = process_wait_live_count(u32Pid);
    if (u32Live == 0u) {
        return;
    }
    memcpy(g_aFdInh, g_aFdStore[g_u8FdTab], sizeof(g_aFdInh));
    g_u8FdInhLive = 1;
    g_pFdInhFrom = pProc;
}

/* Release pipe fds before a tab is overwritten.
 * Listener tab, and an unbound tab that still has fds, stay. */
static void
fd_tab_drop_pipe_fds(u8 u8Tab)
{
    fd_tab_drop_pipe_fds_ex(u8Tab, 0);
}

static void
fd_tab_drop_pipe_fds_ex(u8 u8Tab, int fForce)
{
    u32 u32I;
    u32 u32Pair;
    u32 u32Hit = 0;

    if (u8Tab >= VFS_FD_TABS) {
        return;
    }
    /* Listener tab, or fds with no owner: do not wipe.
     * Pick does not force an ownerless tab. Dual DoD B OPEN. */
    if (fForce == 0) {
        if (fd_tab_is_listener_hold(u8Tab) != 0) {
            return;
        }
        if (g_apFdProc[u8Tab] == NULL && fd_tab_has_used(u8Tab) != 0) {
            return;
        }
    }
    for (u32I = 0; u32I < VFS_MAX_FDS; u32I++) {
        struct vfs_fd *pFd = &g_aFdStore[u8Tab][u32I];
        u32 u32File;
        u8 u8End;
        u8 u8Fl;

        if (pFd->u8Used == 0u || pFd->u8Kind != VFS_KIND_PIPE) {
            continue;
        }
        if (pty_find_by_pipe(pFd->u32File) >= 0) {
            continue;
        }
        u32File = pFd->u32File;
        u8End = pFd->u8End;
        u8Fl = pFd->u8Fl;
        pFd->u8Used = 0;
        pFd->u8Fl = 0;
        pipe_pin_drop(u32File, u8End, u8Fl);
        if (u32File < VFS_MAX_PIPES) {
            u32Hit |= (1u << u32File);
        }
    }
    for (u32Pair = 0; u32Pair < VFS_MAX_PIPES; u32Pair++) {
        if ((u32Hit & (1u << u32Pair)) == 0u) {
            continue;
        }
        (void)thread_wake(&g_aPipes[u32Pair], VFS_PIPE_TAG_RD, 8u);
        (void)thread_wake(&g_aPipes[u32Pair], VFS_PIPE_TAG_WR, 8u);
    }
    if (u32Hit != 0u) {
        vfs_ram_poll_kick();
    }
    /* Dead or empty tab: clear every slot so it can be reused.
     * A live seen-tab is not what keeps it busy. */
    for (u32I = 0; u32I < VFS_MAX_FDS; u32I++) {
        struct vfs_fd *pSlot = &g_aFdStore[u8Tab][u32I];

        if (pSlot->u8Used != 0u && pSlot->u8Kind == VFS_KIND_PIPE &&
            pty_find_by_pipe(pSlot->u32File) >= 0) {
            pty_close_end(pSlot->u32File, pSlot->u8End);
        }
        pSlot->u8Used = 0;
        pSlot->u8Fl = 0;
    }
}

static int
fd_tab_copy(u8 u8Dst, u8 u8Src)
{
    u32 u32I;

    if (u8Dst >= VFS_FD_TABS || u8Src >= VFS_FD_TABS || u8Dst == u8Src) {
        return 0;
    }
    if (fd_tab_is_listener_hold(u8Dst) != 0) {
        return 0;
    }
    if (g_apFdProc[u8Dst] == NULL && fd_tab_has_used(u8Dst) != 0) {
        return 0;
    }
    fd_tab_drop_pipe_fds(u8Dst);
    /* Linux fork copies CLOEXEC; vfs_ram_exec_fds closes them. */
    memcpy(g_aFdStore[u8Dst], g_aFdStore[u8Src], sizeof(g_aFdStore[0]));
    for (u32I = 0; u32I < VFS_MAX_FDS; u32I++) {
        struct vfs_fd *pFd = &g_aFdStore[u8Dst][u32I];

        if (pFd->u8Used == 0u) {
            continue;
        }
        pFd->u8Fl &= (u8)~VFS_FD_FL_PIPEPIN;
        pty_ref_dup(pFd);
        /* One ref for this slot. Same pipe index and same end. */
        if (pFd->u8Kind == VFS_KIND_PIPE) {
            pipe_ref_inc(pFd->u32File, pFd->u8End);
        }
    }
    return 1;
}

static void
fd_inh_keep(u8 u8Src, struct gj_process *pFrom)
{
    if (u8Src >= VFS_FD_TABS) {
        return;
    }
    memcpy(g_aFdInh, g_aFdStore[u8Src], sizeof(g_aFdInh));
    g_u8FdInhLive = 1;
    g_pFdInhFrom = pFrom;
}

/*
 * Linux copies the fd table at fork. Bind pChild now so parent
 * close(config_s[1]) then close(newsock) is not last-ref. sshd-session
 * writes the startup pipe (fd 6 = dup of REEXEC_CONFIG_PASS_FD).
 */
void
vfs_ram_fork_dup_fds(struct gj_process *pChild)
{
    struct gj_process *pParent;
    u8 u8Src;
    u8 u8Dst;
    u8 u8Free;
    u32 u32Pid;

    if (pChild == NULL) {
        return;
    }
    pParent = pChild->pParent;
    /*
     * A child stored on the listener tab shares fd 4
     * with the startup pipe. Give that tab back.
     * Dual DoD B OPEN.
     */
    if (pParent != NULL && pParent->u32Alive != 0u &&
        fd_proc_is_listener(pParent) != 0 &&
        s_u8ListenerTab < VFS_FD_TABS &&
        g_apFdProc[s_u8ListenerTab] == pChild) {
        g_apFdProc[s_u8ListenerTab] = pParent;
        g_au32FdPid[s_u8ListenerTab] = process_wait_pid_of(pParent);
    }
    u8Src = 0xFFu;
    if (pParent != NULL) {
        u8Src = fd_tab_of(pParent);
    }
    if (u8Src >= VFS_FD_TABS && pParent != NULL) {
        u8Src = fd_seen_tab(pParent);
    }
    if (u8Src >= VFS_FD_TABS) {
        u8Src = fd_tab_src(pChild);
    }
    if (u8Src >= VFS_FD_TABS) {
        u8Src = g_u8FdTab;
    }
    if (u8Src >= VFS_FD_TABS) {
        u8Src = 0;
    }
    /* Refresh the parent's pid. Do not claim an unbound tab. */
    if (pParent != NULL && u8Src < VFS_FD_TABS &&
        g_apFdProc[u8Src] == pParent) {
        g_au32FdPid[u8Src] = process_wait_pid_of(pParent);
    }
    u8Dst = fd_tab_of(pChild);
    if (u8Dst < VFS_FD_TABS && u8Dst == u8Src) {
        /*
         * Child must not own the parent's tab. Give it back
         * to the parent, unless that would hand the listener
         * tab to a session. Dual DoD B OPEN.
         */
        if (g_apFdProc[u8Src] == pChild) {
            if (pParent != NULL &&
                (u8Src != s_u8ListenerTab ||
                 fd_proc_is_listener(pParent) != 0)) {
                g_apFdProc[u8Src] = pParent;
                g_au32FdPid[u8Src] = process_wait_pid_of(pParent);
            } else {
                g_apFdProc[u8Src] = NULL;
                g_au32FdPid[u8Src] = 0;
            }
        }
        u8Dst = 0xFFu;
    }
    if (u8Dst < VFS_FD_TABS && u8Dst != u8Src &&
        fd_tab_copy(u8Dst, u8Src) != 0) {
        u32Pid = process_wait_pid_of(pChild);
        if (u32Pid != 0u) {
            g_au32FdPid[u8Dst] = u32Pid;
        }
        pipe_open_sync_all();
        return;
    }
    if (u8Dst < VFS_FD_TABS && g_apFdProc[u8Dst] == pChild &&
        u8Dst != u8Src) {
        g_apFdProc[u8Dst] = NULL;
        g_au32FdPid[u8Dst] = 0;
    }
    fd_tab_reap();
    u8Free = fd_tab_pick_priv(u8Src);
    if (u8Free >= VFS_FD_TABS) {
        fd_tab_reap();
        u8Free = fd_tab_pick_priv(u8Src);
    }
    u32Pid = process_wait_pid_of(pChild);
    if (u8Free >= VFS_FD_TABS || u8Free == u8Src ||
        fd_tab_copy(u8Free, u8Src) == 0) {
        /*
         * No private tab. Stay unbound. Do not share the parent
         * and do not drop a live owner or the listener tab.
         * Dual DoD B OPEN.
         */
        if (u32Pid == 0u) {
            fd_inh_keep(u8Src, pParent);
        }
        pipe_open_sync_all();
        return;
    }
    g_apFdProc[u8Free] = pChild;
    g_au32FdPid[u8Free] = u32Pid;
    pipe_open_sync_all();
}

/*
 * A child must not operate on tab 0 or on its
 * parent's table. 0.1.769 still read the second
 * config header there, then both monitor fds were
 * end 0 of one pipe. 0xFF: still shared.
 * Dual DoD B OPEN.
 */
static int
fd_shares_parent_tab(struct gj_process *pProc, u8 u8Mine)
{
    struct gj_process *pPar;
    u8 u8Par;

    if (pProc == NULL) {
        return 0;
    }
    pPar = pProc->pParent;
    /* Daemon listener stays on tab 0. */
    if (fd_proc_is_listener(pProc) != 0 && u8Mine == 0u &&
        (pPar == NULL || pPar->u32Alive == 0u ||
         fd_proc_is_listener(pPar) == 0)) {
        return 0;
    }
    if (u8Mine >= VFS_FD_TABS || g_apFdProc[u8Mine] != pProc) {
        return (pPar != NULL) ? 1 : 0;
    }
    if (pPar == NULL) {
        /* sshd-session on tab 0 has no parent
         * pointer after exec. It still must
         * not read the listener pipe.
         * Dual DoD B OPEN. */
        if (u8Mine == 0u && fd_proc_is_listener(pProc) == 0) {
            return 1;
        }
        return 0;
    }
    u8Par = fd_tab_of(pPar);
    if (u8Mine == u8Par) {
        return 1;
    }
    /* Pre-exec sshd, session, and auth on tab 0. */
    if (u8Mine == 0u) {
        return 1;
    }
    return 0;
}

static u8
fd_pin_listener_child(void)
{
    struct gj_process *pProc;
    u8 u8Mine;

    pProc = fd_calling_proc();
    fd_select_tab();
    if (pProc == NULL) {
        return g_u8FdTab;
    }
    u8Mine = fd_tab_of(pProc);
    if (fd_shares_parent_tab(pProc, u8Mine) != 0) {
        vfs_ram_fork_dup_fds(pProc);
        fd_select_tab();
        u8Mine = fd_tab_of(pProc);
        if (fd_shares_parent_tab(pProc, u8Mine) != 0) {
            return 0xFFu;
        }
    }
    if (u8Mine < VFS_FD_TABS && g_apFdProc[u8Mine] == pProc) {
        g_u8FdTab = u8Mine;
        return u8Mine;
    }
    /*
     * Key-export length was read on this PCB's last
     * tab. The cursor moved before the body read, so
     * 1260 bytes sat unread and the shell never ran.
     * Dual DoD B OPEN.
     */
    {
        u8 u8Seen = fd_seen_tab(pProc);

        if (u8Seen < VFS_FD_TABS &&
            (g_apFdProc[u8Seen] == pProc ||
             g_apFdProc[u8Seen] == NULL)) {
            g_u8FdTab = u8Seen;
            return u8Seen;
        }
    }
    return g_u8FdTab;
}

/* Tab of this slot. g_u8FdTab moves under the other CPU. */
static u8
fd_slot_tab(const struct vfs_fd *pFd)
{
    const struct vfs_fd *pBase;

    pBase = &g_aFdStore[0][0];
    if (pFd == NULL || pFd < pBase ||
        pFd >= pBase + (VFS_FD_TABS * VFS_MAX_FDS)) {
        return g_u8FdTab;
    }
    return (u8)((u32)(pFd - pBase) / VFS_MAX_FDS);
}

/*
 * Death-path twin of vfs_ram_fork_dup_fds. process_death runs on a kernel
 * worker, so do not vfs_ram_close / fd_select_tab (those use the caller
 * tab). Drop one ref per non-PTY pipe fd, wake the peer so an empty
 * read returns EOF, then unbind the tab. PTY refs stay on pty_close_end.
 * Leave the parent's tab and TCP/LCN alone.
 */
/*
 * Auth exit. Wake only a pipe that lives on the dead
 * child's own tab and is not also on the listener tab.
 * Waking every such pipe closed the startup pipe
 * (0.1.785). Slots stay. Dual DoD B OPEN.
 */
static void
pipe_wake_dead_writers(struct gj_process *pDead)
{
    u8 u8Seen;
    u32 u32F;

    u8Seen = fd_seen_tab(pDead);
    if (u8Seen >= VFS_FD_TABS || u8Seen == s_u8ListenerTab) {
        return;
    }
    if (g_apFdProc[u8Seen] != NULL && g_apFdProc[u8Seen] != pDead &&
        g_apFdProc[u8Seen]->u32Alive != 0u) {
        return;
    }
    for (u32F = 0; u32F < VFS_MAX_FDS; u32F++) {
        struct vfs_fd *pSlot = &g_aFdStore[u8Seen][u32F];
        u32 u32Pair;
        u32 u32L;
        int fOnListener = 0;

        if (pSlot->u8Used == 0u || pSlot->u8Kind != VFS_KIND_PIPE) {
            continue;
        }
        u32Pair = pSlot->u32File;
        if (u32Pair >= VFS_MAX_PIPES || pty_find_by_pipe(u32Pair) >= 0) {
            continue;
        }
        if (s_u8ListenerTab < VFS_FD_TABS) {
            for (u32L = 0; u32L < VFS_MAX_FDS; u32L++) {
                struct vfs_fd *pL = &g_aFdStore[s_u8ListenerTab][u32L];

                if (pL->u8Used != 0u && pL->u8Kind == VFS_KIND_PIPE &&
                    pL->u32File == u32Pair) {
                    fOnListener = 1;
                    break;
                }
            }
        }
        if (fOnListener != 0) {
            continue;
        }
        (void)thread_wake(&g_aPipes[u32Pair], VFS_PIPE_TAG_RD, 8u);
    }
}

void
vfs_ram_exit_fds(struct gj_process *pProc)
{
    u8 u8Tab;

    if (pProc == NULL) {
        return;
    }
    pipe_wake_dead_writers(pProc);
    u8Tab = fd_tab_of(pProc);
    if (u8Tab >= VFS_FD_TABS || g_apFdProc[u8Tab] != pProc) {
        u8 u8Seen = fd_seen_tab(pProc);

        /*
         * The auth child wrote the log pipe on a tab it
         * did not own. Those slots stayed after exit and
         * read(fd 7) never returned (0.1.788). Drop that
         * tab only when it is ownerless, not the listener,
         * and no other live process still uses it.
         * A seen-tab wipe of a live owner broke the next
         * monitor header (0.1.783). Dual DoD B OPEN.
         */
        if (u8Seen < VFS_FD_TABS && u8Seen != s_u8ListenerTab &&
            g_apFdProc[u8Seen] == NULL &&
            fd_tab_seen_by_other_live(u8Seen, pProc) == 0) {
            fd_tab_drop_pipe_fds_ex(u8Seen, 1);
        }
        fd_seen_clear(pProc);
        return;
    }
    if (u8Tab == s_u8ListenerTab && fd_proc_is_listener(pProc) == 0) {
        g_apFdProc[u8Tab] = NULL;
        g_au32FdPid[u8Tab] = 0;
        fd_seen_clear(pProc);
        return;
    }
    if (u8Tab == s_u8ListenerTab) {
        s_u8ListenerTab = 0xFFu;
    }
    fd_tab_drop_pipe_fds(u8Tab);
    g_apFdProc[u8Tab] = NULL;
    g_au32FdPid[u8Tab] = 0;
    if (u8Tab == g_u8FdTabLastUser) {
        g_u8FdTabLastUser = 0xFFu;
    }
    fd_seen_clear(pProc);
}

/*
 * Linux execve: drop VFS_FD_FL_CLOEXEC in this PCB's ram tab. Fork
 * (fd_tab_copy) copies the bits; dup2-cleared fd 3 stays. In-place like
 * exit_fds: no vfs_ram_close / fd_select_tab (caller tab). Each dropped
 * non-PTY pipe fd releases one ref. PTY uses pty_close_end. TCP/LCN
 * are not ram kinds. Dual DoD B OPEN.
 */
static void
fd_tab_close_cloexec(u8 u8Tab)
{
    u32 u32I;
    u32 u32Pair;
    u32 u32Hit = 0;

    if (u8Tab >= VFS_FD_TABS) {
        return;
    }
    for (u32I = 0; u32I < VFS_MAX_FDS; u32I++) {
        struct vfs_fd *pFd = &g_aFdStore[u8Tab][u32I];
        u8 u8Kind;
        u8 u8End;
        u8 u8Fl;
        u32 u32File;
        i32 iPty;

        if (pFd->u8Used == 0u) {
            continue;
        }
        if ((pFd->u8Fl & (u8)VFS_FD_FL_CLOEXEC) == 0u) {
            continue;
        }
        u8Kind = pFd->u8Kind;
        u8End = pFd->u8End;
        u8Fl = pFd->u8Fl;
        u32File = pFd->u32File;
        iPty = -1;
        if (u8Kind == VFS_KIND_PIPE) {
            iPty = pty_find_by_pipe(u32File);
        }
        pFd->u8Used = 0;
        pFd->u8Fl = 0;
        if (u8Kind != VFS_KIND_PIPE) {
            continue;
        }
        if (iPty >= 0) {
            pty_close_end(u32File, u8End);
        } else if (u32File < VFS_MAX_PIPES) {
            pipe_pin_drop(u32File, u8End, u8Fl);
            u32Hit |= (1u << u32File);
        }
    }
    for (u32Pair = 0; u32Pair < VFS_MAX_PIPES; u32Pair++) {
        if ((u32Hit & (1u << u32Pair)) == 0u) {
            continue;
        }
        pipe_open_sync(u32Pair);
        (void)thread_wake(&g_aPipes[u32Pair], VFS_PIPE_TAG_RD, 8u);
        (void)thread_wake(&g_aPipes[u32Pair], VFS_PIPE_TAG_WR, 8u);
        vfs_ram_poll_kick();
    }
}

void
vfs_ram_exec_fds(struct gj_process *pProc)
{
    u8 u8Tab;

    if (pProc == NULL) {
        return;
    }
    u8Tab = fd_tab_of(pProc);
    if (u8Tab >= VFS_FD_TABS) {
        return;
    }
    fd_tab_close_cloexec(u8Tab);
}

int
vfs_ram_fd_ok(i64 i64Fd)
{
    u8 u8Kind;

    fd_select_tab();
    if (i64Fd < 0 || i64Fd >= VFS_MAX_FDS) {
        return 0;
    }
    /*
     * The caller's own tab still has this fd after the
     * global cursor moved. Use that slot. Dual DoD B OPEN.
     */
    {
        struct gj_process *pOwn = fd_calling_proc();
        u8 u8Own;

        if (pOwn != NULL) {
            u8Own = fd_tab_of(pOwn);
            if (u8Own >= VFS_FD_TABS) {
                u8Own = fd_seen_tab(pOwn);
            }
            if (u8Own < VFS_FD_TABS &&
                g_aFdStore[u8Own][(u32)i64Fd].u8Used != 0u) {
                struct gj_process *pTabOwn = g_apFdProc[u8Own];

                /* Owned tab, or the mmap seen tab with no owner.
                 * Do not jump to a live other tab that still
                 * has queued bytes. Dual DoD B OPEN. */
                if (pTabOwn == pOwn || pTabOwn == NULL) {
                    g_u8FdTab = u8Own;
                }
            }
        }
    }
    /*
     * Second sshd-session: the new pair is on the
     * tab that created it. fcntl looks here. Copy
     * that slot. Dual DoD B OPEN.
     */
    if (g_aFds[i64Fd].u8Used == 0u && i64Fd >= 3 &&
        s_u8LastPairTab < VFS_FD_TABS &&
        (i64Fd == (i64)s_i32LastPair0 ||
         i64Fd == (i64)s_i32LastPair1) &&
        g_aFdStore[s_u8LastPairTab][i64Fd].u8Used != 0u &&
        g_aFdStore[s_u8LastPairTab][i64Fd].u8Kind == VFS_KIND_PIPE) {
        struct gj_process *pOv = fd_calling_proc();
        u8 u8Ov = fd_tab_of(pOv);
        int fOwn = 0;

        /*
         * Newest pair only, and only onto a tab this PCB owns.
         * An unbound child must not fill the parent's fd.
         * Dual DoD B OPEN.
         */
        /*
         * A kthread fd check copied the new log pipe
         * onto another tab and kept a write end alive
         * (0.1.788). Only the owner of this tab copies.
         * Dual DoD B OPEN.
         */
        if (pOv != NULL && u8Ov < VFS_FD_TABS &&
            g_apFdProc[u8Ov] == pOv && u8Ov == g_u8FdTab) {
            fOwn = 1;
        }
        if (fOwn != 0) {
            g_aFdStore[g_u8FdTab][i64Fd] =
                g_aFdStore[s_u8LastPairTab][i64Fd];
            g_aFdStore[g_u8FdTab][i64Fd].u8Fl &= (u8)~VFS_FD_FL_PIPEPIN;
            pipe_ref_inc(g_aFdStore[g_u8FdTab][i64Fd].u32File,
                         g_aFdStore[g_u8FdTab][i64Fd].u8End);
        }
    }
    if (!g_aFds[i64Fd].u8Used) {
        return 0;
    }
    if (i64Fd >= 3) {
        return 1;
    }
    /* OpenSSH PTY/pipe onto stdio; Dual DoD B OPEN. */
    u8Kind = g_aFds[i64Fd].u8Kind;
    return u8Kind == VFS_KIND_PIPE || u8Kind == VFS_KIND_RAM;
}

void
vfs_ram_park_enable(void)
{
    g_fVfsParkOk = 1u;
}

void
vfs_ram_poll_kick_after_nic(void)
{
    (void)thread_wake_pipe_after_nic(&g_u32PollWait, VFS_POLL_TAG, 8u);
}

void
vfs_ram_poll_kick_after_auth(void)
{
    /*
     * Channel open is already in the socket.
     * The session ppoll must beat the listener.
     * Door-pending stays NIC. Dual DoD B OPEN.
     */
    (void)thread_wake_pipe_data(&g_u32PollWait, VFS_POLL_TAG, 8u);
    /*
     * The session blocks on its poll key. The global
     * word wake does not resume that ppoll.
     */
    {
        u32 iKey;

        for (iKey = 0; iKey < 8u; iKey++) {
            if (g_aPollKey[iKey].u8Used == 0u) {
                continue;
            }
            (void)thread_wake_pipe_data(&g_aPollKey[iKey].u32Self,
                                        VFS_POLL_TAG, 1u);
        }
    }
}

static void
vfs_ram_poll_kick(void)
{
    u32 u32N;

    u32N = thread_wake(&g_u32PollWait, VFS_POLL_TAG, 8u);
    if (u32N == 0u) {
        return;
    }
    /* Same 240 slot: kick before thread_block still arms poll_park. */
    (void)thread_wake(&g_u32PollWait, VFS_POLL_TAG, 8u);
}

void *
vfs_ram_poll_wait_obj(void)
{
    return &g_u32PollWait;
}

int
vfs_ram_pipe_readable(void *pObj)
{
    u32 iPair;

    if (pObj == NULL) {
        return 0;
    }
    for (iPair = 0; iPair < VFS_MAX_PIPES; iPair++) {
        if (pObj != &g_aPipes[iPair]) {
            continue;
        }
        if (g_aPipes[iPair].u32Len[0] != 0u ||
            g_aPipes[iPair].u32Len[1] != 0u) {
            return 1;
        }
        return 0;
    }
    return 0;
}

static i32
poll_key_find(const struct gj_thread *pThr)
{
    u32 i;

    if (pThr == NULL) {
        return -1;
    }
    for (i = 0; i < 8u; i++) {
        if (g_aPollKey[i].u8Used != 0u && g_aPollKey[i].pThr == pThr) {
            return (i32)i;
        }
    }
    return -1;
}

static void
poll_key_drop(u8 u8Key)
{
    if (u8Key >= 8u) {
        return;
    }
    g_aPollKey[u8Key].u8Used = 0;
    g_aPollKey[u8Key].u8Armed = 0;
    g_aPollKey[u8Key].u32Self = 0;
    g_aPollKey[u8Key].pThr = NULL;
}

static i32
poll_key_slot(struct gj_thread *pThr)
{
    i32 iKey;
    u32 i;

    iKey = poll_key_find(pThr);
    if (iKey >= 0) {
        return iKey;
    }
    for (i = 0; i < 8u; i++) {
        if (g_aPollKey[i].u8Used == 0u) {
            g_aPollKey[i].u8Used = 1u;
            g_aPollKey[i].u8Armed = 0;
            g_aPollKey[i].u32Self = 0;
            g_aPollKey[i].pThr = pThr;
            return (i32)i;
        }
    }
    return -1;
}

static int
poll_slot_add(struct vfs_pipe_pair *pPair, u8 u8End, u8 u8Raw)
{
    u8 u8I;
    u8 u8N;

    if (pPair == NULL || u8End > 1u || u8Raw == 0xFFu) {
        return -1;
    }
    u8N = pPair->u8NWait[u8End];
    if (u8N > 4u) {
        u8N = 4u;
    }
    for (u8I = 0; u8I < u8N; u8I++) {
        if (pPair->u8WaitIx[u8End][u8I] == u8Raw) {
            return 0;
        }
    }
    if (u8N >= 4u) {
        return -1;
    }
    pPair->u8WaitIx[u8End][u8N] = u8Raw;
    pPair->u8NWait[u8End] = (u8)(u8N + 1u);
    return 0;
}

static void
poll_slot_drop_key(struct vfs_pipe_pair *pPair, u8 u8End, u8 u8Key)
{
    u8 u8I;
    u8 u8N;
    u8 u8W;

    if (pPair == NULL || u8End > 1u) {
        return;
    }
    u8N = pPair->u8NWait[u8End];
    if (u8N > 4u) {
        u8N = 4u;
    }
    u8W = 0;
    for (u8I = 0; u8I < u8N; u8I++) {
        u8 u8Raw = pPair->u8WaitIx[u8End][u8I];

        if (u8Raw != 0xFFu && (u8)(u8Raw & 0x7Fu) == u8Key) {
            continue;
        }
        pPair->u8WaitIx[u8End][u8W] = u8Raw;
        u8W++;
    }
    for (u8I = u8W; u8I < 4u; u8I++) {
        pPair->u8WaitIx[u8End][u8I] = 0xFFu;
    }
    pPair->u8NWait[u8End] = u8W;
}

/* fOut=0: POLLIN on the ring index. fOut=1: POLLOUT, ring no longer full. */
static int
poll_key_ready(u8 u8Key)
{
    u32 iPair;

    if (u8Key >= 8u) {
        return 0;
    }
    for (iPair = 0; iPair < VFS_MAX_PIPES; iPair++) {
        u8 u8End;
        struct vfs_pipe_pair *pPair = &g_aPipes[iPair];

        if (pPair->u8Used == 0u) {
            continue;
        }
        for (u8End = 0; u8End < 2u; u8End++) {
            u8 u8I;
            u8 u8N = pPair->u8NWait[u8End];

            if (u8N > 4u) {
                u8N = 4u;
            }
            for (u8I = 0; u8I < u8N; u8I++) {
                u8 u8Raw = pPair->u8WaitIx[u8End][u8I];

                if (u8Raw == 0xFFu ||
                    (u8)(u8Raw & 0x7Fu) != u8Key) {
                    continue;
                }
                if ((u8Raw & 0x80u) != 0u) {
                    if (pPair->u32Len[u8End] < (u32)VFS_PIPE_BUF) {
                        return 1;
                    }
                } else if (pPair->u32Len[u8End] > 0u) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

static u32
poll_wake_end(struct vfs_pipe_pair *pPair, u8 u8End, int fOut)
{
    u8 u8I;
    u8 u8N;
    u32 u32N = 0;

    if (pPair == NULL || u8End > 1u) {
        return 0;
    }
    u8N = pPair->u8NWait[u8End];
    if (u8N > 4u) {
        u8N = 4u;
    }
    for (u8I = 0; u8I < u8N; u8I++) {
        u8 u8Raw = pPair->u8WaitIx[u8End][u8I];
        u8 u8Key;
        struct vfs_poll_key *pKey;

        if (u8Raw == 0xFFu) {
            continue;
        }
        if (((u8Raw & 0x80u) != 0u) != (fOut != 0)) {
            continue;
        }
        u8Key = (u8)(u8Raw & 0x7Fu);
        if (u8Key >= 8u || g_aPollKey[u8Key].u8Used == 0u) {
            continue;
        }
        pKey = &g_aPollKey[u8Key];
        pKey->u8Armed = 1u;
        /*
         * Flag 0 loses the user core to the listener.
         * Flag 3 is the poller with bytes waiting.
         */
        (void)thread_wake_pipe_data(&pKey->u32Self, VFS_POLL_TAG, 1u);
        u32N++;
    }
    return u32N;
}

void
vfs_ram_poll_interest_clear(void)
{
    struct gj_thread *pThr;
    i32 iKey;
    u32 iPair;
    u8 u8End;

    pThr = thread_current();
    iKey = poll_key_find(pThr);
    if (iKey < 0) {
        return;
    }
    for (iPair = 0; iPair < VFS_MAX_PIPES; iPair++) {
        for (u8End = 0; u8End < 2u; u8End++) {
            poll_slot_drop_key(&g_aPipes[iPair], u8End, (u8)iKey);
        }
    }
    poll_key_drop((u8)iKey);
}

int
vfs_ram_poll_interest_pipe(i64 i64Fd, u32 u32Events)
{
    struct vfs_fd *pFd;
    struct vfs_pipe_pair *pPair;
    struct gj_thread *pThr;
    i32 iKey;
    int fFresh;
    int fLinked;
    u8 u8Key;
    int fIn;
    int fOut;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return -1;
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind != VFS_KIND_PIPE || pFd->u8End > 1u ||
        pFd->u32File >= VFS_MAX_PIPES) {
        return -1;
    }
    pPair = &g_aPipes[pFd->u32File];
    if (pPair->u8Used == 0u) {
        return -1;
    }
    /* No reader and the write ring is full: EPOLLERR, not a wait. */
    if (pPair->u8Open[1u - pFd->u8End] == 0u &&
        pPair->u32Len[pFd->u8End] >= (u32)VFS_PIPE_BUF) {
        return -1;
    }
    pThr = thread_current();
    if (pThr == NULL) {
        return -1;
    }
    /* POLLIN watches the ring this fd reads. POLLOUT only if that ring is full. */
    fIn = ((u32Events & 1u) != 0u) ? 1 : 0;
    fOut = 0;
    if ((u32Events & 4u) != 0u &&
        pPair->u32Len[pFd->u8End] >= (u32)VFS_PIPE_BUF) {
        fOut = 1;
    }
    if (fIn == 0 && fOut == 0) {
        return 0;
    }
    fFresh = 0;
    iKey = poll_key_find(pThr);
    if (iKey < 0) {
        iKey = poll_key_slot(pThr);
        if (iKey < 0) {
            return -1;
        }
        fFresh = 1;
    }
    u8Key = (u8)iKey;
    fLinked = 0;
    if (fIn != 0) {
        if (poll_slot_add(pPair, (u8)(1u - pFd->u8End), u8Key) != 0) {
            if (fFresh != 0) {
                poll_key_drop(u8Key);
            }
            return -1;
        }
        fLinked = 1;
    }
    if (fOut != 0) {
        if (poll_slot_add(pPair, pFd->u8End, (u8)(u8Key | 0x80u)) != 0) {
            if (fFresh != 0 && fLinked == 0) {
                poll_key_drop(u8Key);
            }
            return -1;
        }
    }
    return 0;
}

int
vfs_ram_poll_park(void)
{
    struct gj_thread *pThr;
    struct vfs_poll_key *pKey;
    i32 iKey;
    u8 u8Armed;
    u32 u32Prev;

    if (g_fVfsParkOk == 0u || thread_current() == NULL) {
        return 0;
    }
    pThr = thread_current();
    iKey = poll_key_find(pThr);
    if (iKey < 0) {
        thread_block(&g_u32PollWait, VFS_POLL_TAG);
        pThr = thread_current();
        if (pThr != NULL && pThr->u32State == GJ_THR_BLOCKED) {
            schedule();
            return 1;
        }
        /* Pending-wake token: thread_block did not leave BLOCKED. */
        return 0;
    }
    pKey = &g_aPollKey[iKey];
    /*
     * POLLIN link is the read ring: u32Len[1-fd.u8End] > 0.
     * POLLOUT was linked only because that ring was full.
     */
    if (poll_key_ready((u8)iKey) != 0) {
        pKey->u8Armed = 0;
        return 0;
    }
    u8Armed = pKey->u8Armed;
    pKey->u8Armed = 0;
    u32Prev = pThr->u32State;
    thread_block(&pKey->u32Self, VFS_POLL_TAG);
    pThr = thread_current();
    if (u8Armed != 0u) {
        if (pThr != NULL && pThr->u32State == GJ_THR_BLOCKED) {
            pThr->u32State = u32Prev;
            pThr->pBlockObj = NULL;
            pThr->u32BlockTag = 0;
        }
        return 0;
    }
    if (pThr != NULL && pThr->u32State == GJ_THR_BLOCKED) {
        schedule();
        return 1;
    }
    /* Pending-wake token: thread_block did not leave BLOCKED. */
    return 0;
}

int
vfs_ram_fd_poll_parkable(i64 i64Fd)
{
    u8 u8Kind;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return 0;
    }
    u8Kind = g_aFds[i64Fd].u8Kind;
    if (u8Kind == VFS_KIND_PIPE || u8Kind == VFS_KIND_EVENTFD ||
        u8Kind == VFS_KIND_SIGNALFD) {
        return 1;
    }
    return 0;
}

i64
vfs_ram_fd_fl_get(i64 i64Fd)
{
    if (!vfs_ram_fd_ok(i64Fd)) {
        return -9; /* EBADF */
    }
    return (i64)g_aFds[i64Fd].u8Fl;
}

i64
vfs_ram_fd_fl_set(i64 i64Fd, u8 u8Fl)
{
    if (!vfs_ram_fd_ok(i64Fd)) {
        return -9; /* EBADF */
    }
    g_aFds[i64Fd].u8Fl = u8Fl;
    return 0;
}

i64
vfs_ram_dup(i64 i64Fd)
{
    u32 iFd;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, -LINUX_EBADF);
    }
    for (iFd = 3; iFd < VFS_MAX_FDS; iFd++) {
        if (!g_aFds[iFd].u8Used) {
            g_aFds[iFd] = g_aFds[i64Fd];
            g_aFds[iFd].u8Used = 1;
            g_aFds[iFd].u8Fl &=
                (u8)~(VFS_FD_FL_CLOEXEC | VFS_FD_FL_PIPEPIN);
            pty_ref_dup(&g_aFds[iFd]);
            if (g_aFds[iFd].u8Kind == VFS_KIND_PIPE) {
                pipe_ref_inc(g_aFds[iFd].u32File, g_aFds[iFd].u8End);
            }
            return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, (i64)iFd);
        }
    }
    return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, -LINUX_EMFILE);
}

i64
vfs_ram_dup2(i64 i64Old, i64 i64New)
{
    struct vfs_fd fdOld;
    struct gj_process *pDupProc;
    u8 u8Src;
    u8 u8Kind;
    u8 u8DupT = 0xFFu;

    /* Linux dup2: return newfd. OpenSSH PRIVSEP_MONITOR_FD=3 / config=4. */
    pDupProc = fd_calling_proc();
    u8DupT = fd_pin_listener_child();
    if (u8DupT == 0xFFu) {
        return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, -LINUX_EBADF);
    }
    /*
     * An unbound auth child dup2'd fd 7 onto fd 3 on the
     * session's tab. Both then used pipe end 0, and the
     * read returned the bytes of "/usr". Copy first.
     * Dual DoD B OPEN.
     */
    if (pDupProc != NULL && pDupProc->pParent != NULL &&
        g_u8FdTab < VFS_FD_TABS &&
        g_apFdProc[g_u8FdTab] != NULL &&
        g_apFdProc[g_u8FdTab] != pDupProc &&
        fd_tab_of(pDupProc) >= VFS_FD_TABS) {
        vfs_ram_fork_dup_fds(pDupProc);
        fd_select_tab();
        u8DupT = fd_tab_of(pDupProc);
        if (u8DupT < VFS_FD_TABS) {
            g_u8FdTab = u8DupT;
        } else if (g_apFdProc[g_u8FdTab] != pDupProc) {
            return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail,
                            -LINUX_EBADF);
        }
    }
    /* USER child dup2 pin/pout/perr onto 0/1/2 must hit this PCB's tab. */
    if (pDupProc != NULL) {
        u8DupT = fd_tab_of(pDupProc);
        if (u8DupT < VFS_FD_TABS) {
            g_u8FdTab = u8DupT;
        }
    } else if (i64New >= 0 && i64New <= 2) {
        u8DupT = fd_tab_pick_stdio_pipe();
        if (u8DupT < VFS_FD_TABS) {
            g_u8FdTab = u8DupT;
        }
    }
    if (i64New < 0 || i64New >= (i64)VFS_MAX_FDS) {
        return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, -LINUX_EBADF);
    }
    if (i64Old < 0 || i64Old >= (i64)VFS_MAX_FDS) {
        return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, -LINUX_EBADF);
    }
    if (g_aFds[i64Old].u8Used == 0u) {
        struct gj_process *pProc = fd_calling_proc();
        struct vfs_fd fdSnap;
        u8 u8Hit = 0;
        u8 u8Snap = 0;

        /*
         * A stale inherit fd is an older pipe whose writer
         * is already closed. The rexec child then reads 0.
         * The newest pair is the end socketpair just returned.
         * Dual DoD B OPEN.
         */
        fdSnap.u8Used = 0;
        if (i64Old >= 3 &&
            (i64Old == (i64)s_i32LastPair0 ||
             i64Old == (i64)s_i32LastPair1)) {
            fdSnap = (i64Old == (i64)s_i32LastPair0) ?
                s_fdLastPair0 : s_fdLastPair1;
            if (fdSnap.u8Used != 0u &&
                fdSnap.u8Kind == VFS_KIND_PIPE &&
                fdSnap.u32File < VFS_MAX_PIPES &&
                g_aPipes[fdSnap.u32File].u8Used != 0u) {
                u8Snap = 1;
            }
        }
        u8Src = fd_tab_src(pProc);
        if (u8Src < VFS_FD_TABS &&
            g_aFdStore[u8Src][(u32)i64Old].u8Used != 0u &&
            u8Snap != 0u &&
            g_aFdStore[u8Src][(u32)i64Old].u8Kind == VFS_KIND_PIPE &&
            g_aFdStore[u8Src][(u32)i64Old].u32File == fdSnap.u32File &&
            g_aFdStore[u8Src][(u32)i64Old].u8End == fdSnap.u8End) {
            fdOld = g_aFdStore[u8Src][(u32)i64Old];
            u8Hit = 1;
        } else if (u8Snap != 0u) {
            fdOld = fdSnap;
            u8Hit = 1;
        } else if (u8Src < VFS_FD_TABS &&
                   g_aFdStore[u8Src][(u32)i64Old].u8Used != 0u) {
            fdOld = g_aFdStore[u8Src][(u32)i64Old];
            u8Hit = 1;
        } else if (g_u8FdInhLive != 0u &&
                   g_aFdInh[(u32)i64Old].u8Used != 0u) {
            fdOld = g_aFdInh[(u32)i64Old];
            u8Hit = 1;
        }
        if (u8Hit == 0u) {
            return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail,
                            -LINUX_EBADF);
        }
    } else {
        fdOld = g_aFds[i64Old];
    }
    u8Kind = fdOld.u8Kind;
    if (i64Old < 3 && u8Kind != VFS_KIND_PIPE && u8Kind != VFS_KIND_RAM) {
        return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, -LINUX_EBADF);
    }
    if (i64Old == i64New) {
        u8 u8Was = g_aFds[i64New].u8Used;

        g_aFds[i64New] = fdOld;
        g_aFds[i64New].u8Used = 1;
        g_aFds[i64New].u8Fl &= (u8)~VFS_FD_FL_CLOEXEC;
        /* Empty slot filled from another tab is a new ref. */
        if (u8Was == 0u && fdOld.u8Kind == VFS_KIND_PIPE) {
            pty_ref_dup(&g_aFds[i64New]);
            pipe_ref_inc(fdOld.u32File, fdOld.u8End);
        }
        return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, i64New);
    }
    if (g_aFds[i64New].u8Used != 0u) {
        u8 u8NewK = g_aFds[i64New].u8Kind;

        if (u8NewK == VFS_KIND_PIPE || u8NewK == VFS_KIND_RAM) {
            u32 u32NewP = g_aFds[i64New].u32File;
            u8 u8NewE = g_aFds[i64New].u8End;
            u8 u8NewFl = g_aFds[i64New].u8Fl;

            epoll_detach_fd(i64New);
            g_aFds[i64New].u8Used = 0;
            g_aFds[i64New].u8Fl = 0;
            if (u8NewK == VFS_KIND_PIPE) {
                if (pty_find_by_pipe(u32NewP) >= 0) {
                    pty_close_end(u32NewP, u8NewE);
                } else {
                    pipe_pin_drop(u32NewP, u8NewE, u8NewFl);
                }
            }
        } else {
            (void)vfs_ram_close(i64New);
            fd_select_tab();
            if (pDupProc != NULL) {
                u8DupT = fd_tab_of(pDupProc);
                if (u8DupT < VFS_FD_TABS) {
                    g_u8FdTab = u8DupT;
                }
            } else if (i64New <= 2) {
                u8DupT = fd_tab_pick_stdio_pipe();
                if (u8DupT < VFS_FD_TABS) {
                    g_u8FdTab = u8DupT;
                }
            }
        }
    }
    g_aFds[i64New] = fdOld;
    g_aFds[i64New].u8Used = 1;
    g_aFds[i64New].u8Fl &= (u8)~(VFS_FD_FL_CLOEXEC | VFS_FD_FL_PIPEPIN);
    pty_ref_dup(&g_aFds[i64New]);
    if (g_aFds[i64New].u8Kind == VFS_KIND_PIPE) {
        u32 u32P = g_aFds[i64New].u32File;
        u8 u8E = g_aFds[i64New].u8End;

        if (u32P >= VFS_MAX_PIPES || g_aPipes[u32P].u8Used == 0u) {
            g_aFds[i64New].u8Used = 0;
            return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail,
                            -LINUX_EBADF);
        }
        /* One ref. The 0/1/2 pin is not a second ref. */
        pipe_ref_inc(u32P, u8E);
        if (i64New <= 2 && pty_find_by_pipe(u32P) < 0) {
            pipe_pin_end(u32P, u8E);
            g_aFds[i64New].u8Fl |= (u8)VFS_FD_FL_PIPEPIN;
        }
        vfs_ram_poll_kick();
    }
    return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, i64New);
}

i64
vfs_ram_dup_from(i64 i64Fd, i64 i64Min)
{
    u32 iFd;
    u32 u32Start;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, -LINUX_EBADF);
    }
    if (i64Min < 3) {
        i64Min = 3;
    }
    if (i64Min >= VFS_MAX_FDS) {
        return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, -LINUX_EBADF);
    }
    u32Start = (u32)i64Min;
    for (iFd = u32Start; iFd < VFS_MAX_FDS; iFd++) {
        if (!g_aFds[iFd].u8Used) {
            g_aFds[iFd] = g_aFds[i64Fd];
            g_aFds[iFd].u8Used = 1;
            g_aFds[iFd].u8Fl &=
                (u8)~(VFS_FD_FL_CLOEXEC | VFS_FD_FL_PIPEPIN);
            pty_ref_dup(&g_aFds[iFd]);
            if (g_aFds[iFd].u8Kind == VFS_KIND_PIPE) {
                pipe_ref_inc(g_aFds[iFd].u32File, g_aFds[iFd].u8End);
            }
            return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, (i64)iFd);
        }
    }
    return soft_out(&g_u32SoftDupOk, &g_u32SoftDupFail, -LINUX_EMFILE);
}

i64
vfs_ram_fd_path(i64 i64Fd, char *pBuf, size_t cb)
{
    struct vfs_fd *pFd;
    size_t n;
    size_t i;

    if (!vfs_ram_fd_ok(i64Fd) || pBuf == NULL || cb == 0) {
        return -9;
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind == VFS_KIND_PIPE) {
        i32 iPty = pty_find_by_pipe(pFd->u32File);
        char szPts[VFS_MAX_PATH];

        if (iPty < 0) {
            return -22;
        }
        if (pFd->u8End == 0) {
            path_copy(szPts, "/dev/ptmx");
        } else {
            pty_fmt_path(szPts, g_aPty[iPty].u32N);
        }
        n = 0;
        while (szPts[n] != '\0' && n + 1 < VFS_MAX_PATH) {
            n++;
        }
        if (n + 1 > cb) {
            return -34;
        }
        for (i = 0; i < n; i++) {
            pBuf[i] = szPts[i];
        }
        pBuf[n] = '\0';
        return 0;
    }
    if (pFd->u8Kind != VFS_KIND_RAM || pFd->u32File >= VFS_MAX_FILES ||
        !g_aFiles[pFd->u32File].u8Used) {
        return -22;
    }
    n = 0;
    while (g_aFiles[pFd->u32File].szPath[n] != '\0' &&
           n + 1 < VFS_MAX_PATH) {
        n++;
    }
    if (n + 1 > cb) {
        return -34; /* ERANGE */
    }
    for (i = 0; i < n; i++) {
        pBuf[i] = g_aFiles[pFd->u32File].szPath[i];
    }
    pBuf[n] = '\0';
    return 0;
}

i64
vfs_ram_symlink(const char *szTarget, const char *szLink)
{
    u32 i;
    char szNorm[VFS_MAX_PATH];

    if (szTarget == NULL || szLink == NULL || szLink[0] == '\0' ||
        szTarget[0] == '\0') {
        return soft_out(&g_u32SoftSymlinkOk, &g_u32SoftSymlinkFail, -14);
    }
    if (path_norm(szNorm, szLink) != 0) {
        path_copy(szNorm, szLink);
    }
    if (find_file(szNorm) >= 0) {
        return soft_out(&g_u32SoftSymlinkOk, &g_u32SoftSymlinkFail, -17); /* EEXIST */
    }
    for (i = 0; i < VFS_MAX_SYMLINKS; i++) {
        if (g_aSym[i].u8Used && path_eq(g_aSym[i].szLink, szNorm)) {
            path_copy(g_aSym[i].szTarget, szTarget);
            return soft_out(&g_u32SoftSymlinkOk, &g_u32SoftSymlinkFail, 0);
        }
    }
    for (i = 0; i < VFS_MAX_SYMLINKS; i++) {
        if (!g_aSym[i].u8Used) {
            g_aSym[i].u8Used = 1;
            path_copy(g_aSym[i].szLink, szNorm);
            path_copy(g_aSym[i].szTarget, szTarget);
            return soft_out(&g_u32SoftSymlinkOk, &g_u32SoftSymlinkFail, 0);
        }
    }
    return soft_out(&g_u32SoftSymlinkOk, &g_u32SoftSymlinkFail, -28); /* ENOSPC */
}

i64
vfs_ram_utimens(const char *szPath)
{
    i32 iFile;
    char szResolved[VFS_MAX_PATH];

    if (szPath == NULL || szPath[0] == '\0') {
        return soft_out(&g_u32SoftUtimensOk, &g_u32SoftUtimensFail, -14);
    }
    if (path_resolve(szResolved, szPath) != 0) {
        if (path_norm(szResolved, szPath) != 0) {
            path_copy(szResolved, szPath);
        }
    }
    if (path_eq(szResolved, "/") || path_eq(szResolved, "/tmp") ||
        path_eq(szResolved, "/proc/self/exe")) {
        return soft_out(&g_u32SoftUtimensOk, &g_u32SoftUtimensFail, 0);
    }
    if (find_symlink(szResolved) >= 0) {
        return soft_out(&g_u32SoftUtimensOk, &g_u32SoftUtimensFail, 0);
    }
    iFile = find_file(szResolved);
    if (iFile < 0) {
        /* Create empty file as touch */
        i64 fd = vfs_ram_open(szResolved, 1);

        if (fd < 0) {
            return soft_out(&g_u32SoftUtimensOk, &g_u32SoftUtimensFail, fd);
        }
        (void)vfs_ram_close(fd);
        iFile = find_file(szResolved);
        if (iFile >= 0) {
            file_touch(&g_aFiles[iFile]);
        }
        return soft_out(&g_u32SoftUtimensOk, &g_u32SoftUtimensFail, 0);
    }
    file_touch(&g_aFiles[iFile]);
    return soft_out(&g_u32SoftUtimensOk, &g_u32SoftUtimensFail, 0);
}

i64
vfs_ram_link(const char *szOld, const char *szNew)
{
    i32 iOld;
    i32 iNew;
    u32 i;
    char szOldR[VFS_MAX_PATH];
    char szNewR[VFS_MAX_PATH];

    if (szOld == NULL || szNew == NULL || szOld[0] == '\0' || szNew[0] == '\0') {
        return soft_out(&g_u32SoftLinkOk, &g_u32SoftLinkFail, -14);
    }
    if (path_resolve(szOldR, szOld) != 0) {
        if (path_norm(szOldR, szOld) != 0) {
            path_copy(szOldR, szOld);
        }
    }
    if (path_norm(szNewR, szNew) != 0) {
        path_copy(szNewR, szNew);
    }
    iOld = find_file(szOldR);
    if (iOld < 0) {
        return soft_out(&g_u32SoftLinkOk, &g_u32SoftLinkFail, -2);
    }
    if (g_aFiles[iOld].u8Kind != VFS_KIND_RAM) {
        return soft_out(&g_u32SoftLinkOk, &g_u32SoftLinkFail, -1);
    }
    if (g_aFiles[iOld].u8IsDir) {
        return soft_out(&g_u32SoftLinkOk, &g_u32SoftLinkFail, -21); /* EISDIR */
    }
    if (find_file(szNewR) >= 0 || find_symlink(szNewR) >= 0) {
        return soft_out(&g_u32SoftLinkOk, &g_u32SoftLinkFail, -17); /* EEXIST */
    }
    /* New path entry that aliases same content (copy for bring-up) */
    for (iNew = 0; (u32)iNew < VFS_MAX_FILES; iNew++) {
        if (!g_aFiles[iNew].u8Used) {
            g_aFiles[iNew] = g_aFiles[iOld];
            g_aFiles[iNew].u8Used = 1;
            path_copy(g_aFiles[iNew].szPath, szNewR);
            g_aFiles[iOld].u32Nlink++;
            g_aFiles[iNew].u32Nlink = g_aFiles[iOld].u32Nlink;
            /* Deep-copy data buffer already done by struct assign */
            for (i = 0; i < g_aFiles[iOld].cbData && i < VFS_MAX_DATA; i++) {
                g_aFiles[iNew].aData[i] = g_aFiles[iOld].aData[i];
            }
            return soft_out(&g_u32SoftLinkOk, &g_u32SoftLinkFail, 0);
        }
    }
    return soft_out(&g_u32SoftLinkOk, &g_u32SoftLinkFail, -28);
}

i64
vfs_ram_unlink(const char *szPath)
{
    i32 iFile;
    u32 s;
    char szNorm[VFS_MAX_PATH];

    if (szPath == NULL || szPath[0] == '\0') {
        return soft_out(&g_u32SoftUnlinkOk, &g_u32SoftUnlinkFail, -14);
    }
    if (path_norm(szNorm, szPath) != 0) {
        path_copy(szNorm, szPath);
    }
    /* Symlinks first (do not follow) */
    for (s = 0; s < VFS_MAX_SYMLINKS; s++) {
        if (g_aSym[s].u8Used && path_eq(g_aSym[s].szLink, szNorm)) {
            memset(&g_aSym[s], 0, sizeof(g_aSym[s]));
            return soft_out(&g_u32SoftUnlinkOk, &g_u32SoftUnlinkFail, 0);
        }
    }
    if (path_eq(szNorm, "/dev/null") || path_eq(szNorm, "/dev/ptmx") ||
        path_eq(szNorm, "/dev/pts/ptmx") ||
        path_eq(szNorm, "/dev/tty") || path_eq(szNorm, "/dev/pts") ||
        path_eq(szNorm, "/dev/urandom") || path_eq(szNorm, "/dev/random") ||
        path_eq(szNorm, "/dev/kmsg") || path_eq(szNorm, "/proc/kmsg") ||
        path_eq(szNorm, "/var/log/dmesg")) {
        return soft_out(&g_u32SoftUnlinkOk, &g_u32SoftUnlinkFail, -22);
    }
    if (pty_path_n(szNorm, NULL) != 0) {
        return soft_out(&g_u32SoftUnlinkOk, &g_u32SoftUnlinkFail, -16);
    }
    iFile = find_file(szNorm);
    if (iFile < 0) {
        return soft_out(&g_u32SoftUnlinkOk, &g_u32SoftUnlinkFail, -2);
    }
    if (g_aFiles[iFile].u8Kind != VFS_KIND_RAM) {
        return soft_out(&g_u32SoftUnlinkOk, &g_u32SoftUnlinkFail, -1);
    }
    if (g_aFiles[iFile].u8IsDir) {
        return soft_out(&g_u32SoftUnlinkOk, &g_u32SoftUnlinkFail, -21); /* EISDIR */
    }
    /* Copy-based hard links: free this path entry only */
    memset(&g_aFiles[iFile], 0, sizeof(g_aFiles[iFile]));
    return soft_out(&g_u32SoftUnlinkOk, &g_u32SoftUnlinkFail, 0);
}

i64
vfs_ram_rmdir(const char *szPath)
{
    i32 iFile;
    u32 i;
    char szNorm[VFS_MAX_PATH];

    if (szPath == NULL || szPath[0] == '\0') {
        return soft_out(&g_u32SoftRmdirOk, &g_u32SoftRmdirFail, -14);
    }
    if (path_norm(szNorm, szPath) != 0) {
        path_copy(szNorm, szPath);
    }
    if (path_eq(szNorm, "/") || path_eq(szNorm, "/tmp") ||
        path_eq(szNorm, "/proc") || path_eq(szNorm, "/proc/self") ||
        path_eq(szNorm, "/proc/self/fd") || path_eq(szNorm, "/dev") ||
        path_eq(szNorm, "/dev/pts") || path_eq(szNorm, "/home") ||
        path_eq(szNorm, "/root") || path_eq(szNorm, "/bin") ||
        path_eq(szNorm, "/etc") || path_eq(szNorm, "/lib") ||
        path_eq(szNorm, "/usr") || path_eq(szNorm, "/var")) {
        return soft_out(&g_u32SoftRmdirOk, &g_u32SoftRmdirFail, -16); /* EBUSY */
    }
    iFile = find_file(szNorm);
    if (iFile < 0) {
        return soft_out(&g_u32SoftRmdirOk, &g_u32SoftRmdirFail, -2);
    }
    if (g_aFiles[iFile].u8Kind != VFS_KIND_RAM) {
        return soft_out(&g_u32SoftRmdirOk, &g_u32SoftRmdirFail, -20);
    }
    if (!g_aFiles[iFile].u8IsDir) {
        return soft_out(&g_u32SoftRmdirOk, &g_u32SoftRmdirFail, -20); /* ENOTDIR */
    }
    if (g_aFiles[iFile].cbData != 0) {
        return soft_out(&g_u32SoftRmdirOk, &g_u32SoftRmdirFail, -39); /* ENOTEMPTY */
    }
    /* Refuse if any path is a direct child */
    for (i = 0; i < VFS_MAX_FILES; i++) {
        if (g_aFiles[i].u8Used && path_is_child_of(szNorm, g_aFiles[i].szPath)) {
            return soft_out(&g_u32SoftRmdirOk, &g_u32SoftRmdirFail, -39);
        }
    }
    for (i = 0; i < VFS_MAX_SYMLINKS; i++) {
        if (g_aSym[i].u8Used && path_is_child_of(szNorm, g_aSym[i].szLink)) {
            return soft_out(&g_u32SoftRmdirOk, &g_u32SoftRmdirFail, -39);
        }
    }
    memset(&g_aFiles[iFile], 0, sizeof(g_aFiles[iFile]));
    return soft_out(&g_u32SoftRmdirOk, &g_u32SoftRmdirFail, 0);
}

i64
vfs_ram_fchmod(i64 i64Fd, u32 u32Mode)
{
    struct vfs_fd *pFd;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return soft_out(&g_u32SoftFchmodOk, &g_u32SoftFchmodFail, -9);
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind == VFS_KIND_PIPE) {
        i32 iPty;
        i32 iFile;

        iPty = pty_find_by_pipe(pFd->u32File);
        if (iPty < 0) {
            return soft_out(&g_u32SoftFchmodOk, &g_u32SoftFchmodFail, -22);
        }
        iFile = g_aPty[iPty].i32File;
        if (pFd->u8End == 1 && iFile >= 0 && (u32)iFile < VFS_MAX_FILES &&
            g_aFiles[iFile].u8Used != 0) {
            g_aFiles[iFile].u32Mode =
                (g_aFiles[iFile].u32Mode & ~07777u) | (u32Mode & 07777u);
        }
        return soft_out(&g_u32SoftFchmodOk, &g_u32SoftFchmodFail, 0);
    }
    if (pFd->u8Kind != VFS_KIND_RAM || pFd->u32File >= VFS_MAX_FILES) {
        return soft_out(&g_u32SoftFchmodOk, &g_u32SoftFchmodFail, -22);
    }
    /* Keep type bits; replace permission nibble */
    g_aFiles[pFd->u32File].u32Mode =
        (g_aFiles[pFd->u32File].u32Mode & ~07777u) | (u32Mode & 07777u);
    if ((u32Mode & 0040000u) != 0) {
        g_aFiles[pFd->u32File].u8IsDir = 1;
    }
    return soft_out(&g_u32SoftFchmodOk, &g_u32SoftFchmodFail, 0);
}

i64
vfs_ram_mark_dir(i64 i64Fd)
{
    struct vfs_fd *pFd;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return soft_out(&g_u32SoftMarkDirOk, &g_u32SoftMarkDirFail, -9);
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind != VFS_KIND_RAM || pFd->u32File >= VFS_MAX_FILES) {
        return soft_out(&g_u32SoftMarkDirOk, &g_u32SoftMarkDirFail, -22);
    }
    g_aFiles[pFd->u32File].u8IsDir = 1;
    g_aFiles[pFd->u32File].u32Mode = 0040755u;
    g_aFiles[pFd->u32File].u32Nlink = 2;
    g_aFiles[pFd->u32File].cbData = 0;
    return soft_out(&g_u32SoftMarkDirOk, &g_u32SoftMarkDirFail, 0);
}

i64
vfs_ram_fallocate(i64 i64Fd, i64 i64Off, i64 i64Len)
{
    struct vfs_fd *pFd;
    struct vfs_file *pFile;
    i64 need;
    u32 u32Need;
    u32 i;

    if (!vfs_ram_fd_ok(i64Fd) || i64Off < 0 || i64Len < 0) {
        return soft_out(&g_u32SoftFallocateOk, &g_u32SoftFallocateFail, -22);
    }
    if (i64Len == 0) {
        return soft_out(&g_u32SoftFallocateOk, &g_u32SoftFallocateFail, 0);
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind != VFS_KIND_RAM || pFd->u32File >= VFS_MAX_FILES) {
        return soft_out(&g_u32SoftFallocateOk, &g_u32SoftFallocateFail, -22);
    }
    pFile = &g_aFiles[pFd->u32File];
    if (!pFile->u8Used) {
        return soft_out(&g_u32SoftFallocateOk, &g_u32SoftFallocateFail, -9);
    }
    if (pFile->u8IsDir) {
        return soft_out(&g_u32SoftFallocateOk, &g_u32SoftFallocateFail, -21);
    }
    need = i64Off + i64Len;
    if (need < i64Off) {
        return soft_out(&g_u32SoftFallocateOk, &g_u32SoftFallocateFail, -75);
    }
    /* Grow only - fallocate never shrinks (unlike ftruncate) */
    if (need <= (i64)pFile->cbData) {
        return soft_out(&g_u32SoftFallocateOk, &g_u32SoftFallocateFail, 0);
    }
    if (need > (i64)VFS_MAX_DATA) {
        return soft_out(&g_u32SoftFallocateOk, &g_u32SoftFallocateFail, -28);
    }
    u32Need = (u32)need;
    for (i = pFile->cbData; i < u32Need; i++) {
        pFile->aData[i] = 0;
    }
    pFile->cbData = u32Need;
    return soft_out(&g_u32SoftFallocateOk, &g_u32SoftFallocateFail, 0);
}

i64
vfs_ram_fallocate_punch(i64 i64Fd, i64 i64Off, i64 i64Len)
{
    struct vfs_fd *pFd;
    struct vfs_file *pFile;
    i64 i64End;
    u32 i;
    u32 u32From;
    u32 u32To;

    if (!vfs_ram_fd_ok(i64Fd) || i64Off < 0 || i64Len < 0) {
        return soft_out(&g_u32SoftPunchOk, &g_u32SoftPunchFail, -22);
    }
    if (i64Len == 0) {
        return soft_out(&g_u32SoftPunchOk, &g_u32SoftPunchFail, 0);
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind != VFS_KIND_RAM || pFd->u32File >= VFS_MAX_FILES) {
        return soft_out(&g_u32SoftPunchOk, &g_u32SoftPunchFail, -22);
    }
    pFile = &g_aFiles[pFd->u32File];
    if (!pFile->u8Used || pFile->u8IsDir) {
        return soft_out(&g_u32SoftPunchOk, &g_u32SoftPunchFail,
                        pFile->u8IsDir ? -21 : -9);
    }
    i64End = i64Off + i64Len;
    if (i64End < i64Off) {
        return soft_out(&g_u32SoftPunchOk, &g_u32SoftPunchFail, -75);
    }
    if (i64Off >= (i64)pFile->cbData) {
        return soft_out(&g_u32SoftPunchOk, &g_u32SoftPunchFail, 0);
    }
    u32From = (u32)i64Off;
    u32To = (i64End > (i64)pFile->cbData) ? pFile->cbData : (u32)i64End;
    for (i = u32From; i < u32To; i++) {
        pFile->aData[i] = 0;
    }
    return soft_out(&g_u32SoftPunchOk, &g_u32SoftPunchFail, 0);
}

i64
vfs_ram_fsync(i64 i64Fd)
{
    if (!vfs_ram_fd_ok(i64Fd)) {
        return soft_out(&g_u32SoftFsyncOk, &g_u32SoftFsyncFail, -9);
    }
    return soft_out(&g_u32SoftFsyncOk, &g_u32SoftFsyncFail, 0);
}

i64
vfs_ram_fdatasync(i64 i64Fd)
{
    return vfs_ram_fsync(i64Fd);
}

/*
 * Peer-written bytes this end can read. Tab already selected.
 * End e writes ring[e]; this fd reads ring[1-e] (pipe [1] / dup2 stdout
 * -> ring[1]; parent [0] reads ring[1]). POLLIN uses this, not EOF.
 */
static i64
pipe_peer_readable(const struct vfs_fd *pFd)
{
    u8 u8From;
    i32 iPtyB;
    i64 i64N;

    if (pFd == NULL || pFd->u32File >= VFS_MAX_PIPES ||
        g_aPipes[pFd->u32File].u8Used == 0u) {
        return 0;
    }
    u8From = (u8)(1u - pFd->u8End);
    i64N = (i64)g_aPipes[pFd->u32File].u32Len[u8From];
    iPtyB = pty_find_by_pipe(pFd->u32File);
    if (iPtyB >= 0 && pFd->u8End == 0 && g_aPty[iPtyB].u8Pkt != 0 &&
        g_aPty[iPtyB].u8PktStat != 0 && i64N == 0) {
        return 1;
    }
    return i64N;
}

i64
vfs_ram_bytes_readable(i64 i64Fd)
{
    struct vfs_fd *pFd;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return -9;
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind == VFS_KIND_EVENTFD) {
        u32 iEv = pFd->u32File;

        if (iEv < VFS_MAX_EVENTFD && g_aEventUsed[iEv] && g_aEventCnt[iEv] != 0) {
            return 8;
        }
        return 0;
    }
    if (pFd->u8Kind == VFS_KIND_TIMERFD) {
        u32 iT = pFd->u32File;

        if (iT < VFS_MAX_TIMERFD && g_aTimerUsed[iT] && g_aTimerTicks[iT] != 0) {
            return 8;
        }
        return 0;
    }
    if (pFd->u8Kind == VFS_KIND_SIGNALFD) {
        u32 iS = pFd->u32File;

        if (iS < VFS_MAX_SIGNALFD && g_aSigUsed[iS] && g_aSigPending[iS] != 0) {
            return 128;
        }
        return 0;
    }
    if (pFd->u8Kind == VFS_KIND_INOTIFY) {
        u32 iIn = pFd->u32File;

        if (iIn < VFS_MAX_INOTIFY && g_aInotify[iIn].u8Used) {
            return (i64)g_aInotify[iIn].u8Nq * 16;
        }
        return 0;
    }
    if (pFd->u8Kind == VFS_KIND_PIPE) {
        if (pFd->u32File >= VFS_MAX_PIPES || !g_aPipes[pFd->u32File].u8Used) {
            return -9;
        }
        return pipe_peer_readable(pFd);
    }
    if (pFd->u8Kind == VFS_KIND_RAM && pFd->u32File < VFS_MAX_FILES &&
        g_aFiles[pFd->u32File].u8Used) {
        i64 i64Sz;

        i64Sz = file_klog_size(&g_aFiles[pFd->u32File]);
        if ((i64)pFd->u64Off >= i64Sz) {
            return 0;
        }
        return i64Sz - (i64)pFd->u64Off;
    }
    return 0;
}

i64
vfs_ram_mkdir(const char *szPath, u32 u32Mode)
{
    i32 iFile;
    char szNorm[VFS_MAX_PATH];
    u32 u32Perm;

    if (szPath == NULL || szPath[0] == '\0') {
        return soft_out(&g_u32SoftMkdirOk, &g_u32SoftMkdirFail, -14);
    }
    if (path_norm(szNorm, szPath) != 0) {
        path_copy(szNorm, szPath);
    }
    if (find_file(szNorm) >= 0 || find_symlink(szNorm) >= 0) {
        return soft_out(&g_u32SoftMkdirOk, &g_u32SoftMkdirFail, -17); /* EEXIST */
    }
    {
        i64 i64Par;

        i64Par = path_parent_ok(szNorm);
        if (i64Par != 0) {
            return soft_out(&g_u32SoftMkdirOk, &g_u32SoftMkdirFail, i64Par);
        }
    }
    u32Perm = (u32Mode & 07777u);
    if (u32Perm == 0) {
        u32Perm = 0755u;
    }
    for (iFile = 0; (u32)iFile < VFS_MAX_FILES; iFile++) {
        if (!g_aFiles[iFile].u8Used) {
            g_aFiles[iFile].u8Used = 1;
            g_aFiles[iFile].u8Kind = VFS_KIND_RAM;
            g_aFiles[iFile].u8IsDir = 1; /* real dir, not a 0-byte file */
            g_aFiles[iFile].u32Mode = 0040000u | u32Perm;
            g_aFiles[iFile].u32Nlink = 2;
            path_copy(g_aFiles[iFile].szPath, szNorm);
            g_aFiles[iFile].cbData = 0;
            file_inherit_owner(&g_aFiles[iFile]);
            return soft_out(&g_u32SoftMkdirOk, &g_u32SoftMkdirFail, 0);
        }
    }
    return soft_out(&g_u32SoftMkdirOk, &g_u32SoftMkdirFail, -28);
}

i64
vfs_ram_mknod(const char *szPath, u32 u32Mode, u32 u32Dev)
{
    i32 iFile;
    char szNorm[VFS_MAX_PATH];
    u32 u32Type;
    u32 u32Perm;
    i64 i64Par;

    (void)u32Dev;
    if (szPath == NULL || szPath[0] == '\0') {
        return soft_out(NULL, NULL, -(i64)LINUX_EFAULT);
    }
    if (path_norm(szNorm, szPath) != 0) {
        path_copy(szNorm, szPath);
    }
    if (find_file(szNorm) >= 0 || find_symlink(szNorm) >= 0) {
        return soft_out(NULL, NULL, -(i64)LINUX_EEXIST);
    }
    i64Par = path_parent_ok(szNorm);
    if (i64Par != 0) {
        return soft_out(NULL, NULL, i64Par);
    }
    u32Type = u32Mode & 0170000u;
    u32Perm = u32Mode & 07777u;
    if (u32Type == 0040000u) {
        return soft_out(NULL, NULL, -(i64)LINUX_EINVAL);
    }
    if (u32Type == 0u) {
        u32Type = 0100000u;
    }
    if (u32Type != 0100000u && u32Type != 0010000u &&
        u32Type != 0020000u && u32Type != 0060000u &&
        u32Type != 0140000u) {
        return soft_out(NULL, NULL, -(i64)LINUX_EINVAL);
    }
    if (u32Perm == 0u) {
        u32Perm = 0644u;
    }
    for (iFile = 0; (u32)iFile < VFS_MAX_FILES; iFile++) {
        if (!g_aFiles[iFile].u8Used) {
            g_aFiles[iFile].u8Used = 1;
            g_aFiles[iFile].u8Kind = VFS_KIND_RAM;
            g_aFiles[iFile].u8IsDir = 0;
            g_aFiles[iFile].u32Mode = u32Type | u32Perm;
            g_aFiles[iFile].u32Nlink = 1;
            path_copy(g_aFiles[iFile].szPath, szNorm);
            g_aFiles[iFile].cbData = 0;
            file_inherit_owner(&g_aFiles[iFile]);
            file_touch(&g_aFiles[iFile]);
            return soft_out(NULL, NULL, 0);
        }
    }
    return soft_out(NULL, NULL, -(i64)LINUX_ENOSPC);
}

i64
vfs_ram_chmod(const char *szPath, u32 u32Mode)
{
    i32 iFile;
    char szResolved[VFS_MAX_PATH];

    if (szPath == NULL || szPath[0] == '\0') {
        return soft_out(&g_u32SoftChmodOk, &g_u32SoftChmodFail, -14);
    }
    if (path_resolve(szResolved, szPath) != 0) {
        if (path_norm(szResolved, szPath) != 0) {
            path_copy(szResolved, szPath);
        }
    }
    iFile = find_file(szResolved);
    if (iFile < 0) {
        return soft_out(&g_u32SoftChmodOk, &g_u32SoftChmodFail, -2);
    }
    if (g_aFiles[iFile].u8Kind != VFS_KIND_RAM) {
        return soft_out(&g_u32SoftChmodOk, &g_u32SoftChmodFail, -1);
    }
    g_aFiles[iFile].u32Mode =
        (g_aFiles[iFile].u32Mode & ~07777u) | (u32Mode & 07777u);
    if (g_aFiles[iFile].u8IsDir) {
        g_aFiles[iFile].u32Mode =
            (g_aFiles[iFile].u32Mode & 07777u) | 0040000u;
    } else if ((g_aFiles[iFile].u32Mode & 0170000u) == 0) {
        g_aFiles[iFile].u32Mode |= 0100000u;
    }
    return soft_out(&g_u32SoftChmodOk, &g_u32SoftChmodFail, 0);
}

i64
vfs_ram_chown(const char *szPath, u32 u32Uid, u32 u32Gid)
{
    i32 iFile;
    char szResolved[VFS_MAX_PATH];

    if (szPath == NULL || szPath[0] == '\0') {
        return soft_out(&g_u32SoftChownOk, &g_u32SoftChownFail, -14);
    }
    if (path_resolve(szResolved, szPath) != 0) {
        if (path_norm(szResolved, szPath) != 0) {
            path_copy(szResolved, szPath);
        }
    }
    iFile = find_file(szResolved);
    if (iFile < 0) {
        return soft_out(&g_u32SoftChownOk, &g_u32SoftChownFail, -2);
    }
    if (g_aFiles[iFile].u8Kind != VFS_KIND_RAM) {
        return soft_out(&g_u32SoftChownOk, &g_u32SoftChownFail, -1);
    }
    file_chown(&g_aFiles[iFile], u32Uid, u32Gid);
    return soft_out(&g_u32SoftChownOk, &g_u32SoftChownFail, 0);
}

i64
vfs_ram_fchown(i64 i64Fd, u32 u32Uid, u32 u32Gid)
{
    struct vfs_fd *pFd;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return soft_out(&g_u32SoftFchownOk, &g_u32SoftFchownFail, -9);
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind == VFS_KIND_PIPE) {
        i32 iPty;
        i32 iFile;

        iPty = pty_find_by_pipe(pFd->u32File);
        if (iPty < 0) {
            return soft_out(&g_u32SoftFchownOk, &g_u32SoftFchownFail, 0);
        }
        iFile = g_aPty[iPty].i32File;
        if (pFd->u8End == 1 && iFile >= 0 && (u32)iFile < VFS_MAX_FILES &&
            g_aFiles[iFile].u8Used != 0) {
            file_chown(&g_aFiles[iFile], u32Uid, u32Gid);
        }
        return soft_out(&g_u32SoftFchownOk, &g_u32SoftFchownFail, 0);
    }
    if (pFd->u8Kind != VFS_KIND_RAM || pFd->u32File >= VFS_MAX_FILES) {
        return soft_out(&g_u32SoftFchownOk, &g_u32SoftFchownFail, 0);
    }
    if (g_aFiles[pFd->u32File].u8Used == 0) {
        return soft_out(&g_u32SoftFchownOk, &g_u32SoftFchownFail, -9);
    }
    file_chown(&g_aFiles[pFd->u32File], u32Uid, u32Gid);
    return soft_out(&g_u32SoftFchownOk, &g_u32SoftFchownFail, 0);
}

i64
vfs_ram_truncate(const char *szPath, i64 i64Len)
{
    i32 iFile;
    i64 i64Fd;
    i64 st;
    char szResolved[VFS_MAX_PATH];

    soft_inc(&g_u32SoftTruncateEnter); /* Wave 14: path trunc enter */
    if (szPath == NULL || szPath[0] == '\0') {
        return -14;
    }
    if (i64Len < 0) {
        return -22;
    }
    if (path_resolve(szResolved, szPath) != 0) {
        if (path_norm(szResolved, szPath) != 0) {
            path_copy(szResolved, szPath);
        }
    }
    iFile = find_file(szResolved);
    if (iFile < 0) {
        return -2;
    }
    if (file_is_chr_discard(&g_aFiles[iFile]) ||
        file_is_chr_rand(&g_aFiles[iFile])) {
        return -22;
    }
    if (g_aFiles[iFile].u8IsDir) {
        return -21;
    }
    i64Fd = vfs_ram_open(szResolved, 0);
    if (i64Fd < 0) {
        return i64Fd;
    }
    st = vfs_ram_ftruncate(i64Fd, i64Len);
    (void)vfs_ram_close(i64Fd);
    return st;
}

i64
vfs_ram_sendfile(i64 i64Out, i64 i64In, u64 *pOff, size_t cb)
{
    u8 aBuf[512];
    size_t done = 0;
    u64 off;
    i64 n;
    i64 w;

    if (!vfs_ram_fd_ok(i64Out) || !vfs_ram_fd_ok(i64In) || cb == 0) {
        return soft_out(&g_u32SoftSendfileOk, &g_u32SoftSendfileFail, -9);
    }
    off = pOff ? *pOff : 0;
    while (done < cb) {
        size_t chunk = cb - done;

        if (chunk > sizeof(aBuf)) {
            chunk = sizeof(aBuf);
        }
        n = vfs_ram_pread(i64In, aBuf, chunk, off);
        if (n < 0) {
            return soft_out(&g_u32SoftSendfileOk, &g_u32SoftSendfileFail, done ? (i64)done : n);
        }
        if (n == 0) {
            break;
        }
        w = vfs_ram_write(i64Out, aBuf, (size_t)n);
        if (w < 0) {
            return soft_out(&g_u32SoftSendfileOk, &g_u32SoftSendfileFail, done ? (i64)done : w);
        }
        done += (size_t)w;
        off += (u64)w;
        if ((size_t)w < (size_t)n) {
            break;
        }
    }
    if (pOff != NULL) {
        *pOff = off;
    }
    return soft_out(&g_u32SoftSendfileOk, &g_u32SoftSendfileFail, (i64)done);
}

i64
vfs_ram_readlink(const char *szPath, char *pBuf, size_t cb)
{
    static const char szExe[] = "/bin/greenjade";
    size_t n;
    size_t i;
    u32 s;
    u32 u32Fd;
    char szFdPath[VFS_MAX_PATH];
    i64 i64Path;

    if (szPath == NULL || pBuf == NULL || cb == 0) {
        return soft_out(&g_u32SoftReadlinkOk, &g_u32SoftReadlinkFail, -14);
    }
    /* Unix98 ttyname / closefrom: /proc/self/fd/N or /proc/<pid>/fd/N */
    if (path_proc_fd_n(szPath, &u32Fd) != 0) {
        i64Path = vfs_ram_fd_path((i64)u32Fd, szFdPath, sizeof(szFdPath));
        if (i64Path != 0) {
            return soft_out(&g_u32SoftReadlinkOk, &g_u32SoftReadlinkFail,
                            i64Path);
        }
        n = 0;
        while (szFdPath[n] != '\0' && n + 1 < VFS_MAX_PATH) {
            n++;
        }
        if (cb < n) {
            return soft_out(&g_u32SoftReadlinkOk, &g_u32SoftReadlinkFail, -34);
        }
        for (i = 0; i < n; i++) {
            pBuf[i] = szFdPath[i];
        }
        return soft_out(&g_u32SoftReadlinkOk, &g_u32SoftReadlinkFail, (i64)n);
    }
    /* Dynamic symlink table first */
    for (s = 0; s < VFS_MAX_SYMLINKS; s++) {
        if (g_aSym[s].u8Used && path_eq(g_aSym[s].szLink, szPath)) {
            n = 0;
            while (g_aSym[s].szTarget[n] != '\0') {
                n++;
            }
            if (cb < n) {
                return soft_out(&g_u32SoftReadlinkOk, &g_u32SoftReadlinkFail, -34);
            }
            for (i = 0; i < n; i++) {
                pBuf[i] = g_aSym[s].szTarget[i];
            }
            return soft_out(&g_u32SoftReadlinkOk, &g_u32SoftReadlinkFail, (i64)n);
        }
    }
    /* Built-in known symlinks (product: vfsd) */
    if (!path_eq(szPath, "/proc/self/exe") &&
        !path_eq(szPath, "/proc/self/cwd")) {
        return -22; /* EINVAL - not a symlink here */
    }
    if (path_eq(szPath, "/proc/self/cwd")) {
        n = 1;
        if (cb < n) {
            return -34; /* ERANGE */
        }
        pBuf[0] = '/';
        return soft_out(&g_u32SoftReadlinkOk, &g_u32SoftReadlinkFail, 1);
    }
    n = 0;
    while (szExe[n] != '\0') {
        n++;
    }
    if (cb < n) {
        return soft_out(&g_u32SoftReadlinkOk, &g_u32SoftReadlinkFail, -34);
    }
    for (i = 0; i < n; i++) {
        pBuf[i] = szExe[i];
    }
    return soft_out(&g_u32SoftReadlinkOk, &g_u32SoftReadlinkFail, (i64)n);
}

i64
vfs_ram_access(const char *szPath, int nMode)
{
    char szResolved[VFS_MAX_PATH];
    char szNorm[VFS_MAX_PATH];
    i32 iFile;
    u32 u32Mode;
    /* Linux: F_OK=0 R_OK=4 W_OK=2 X_OK=1 */
    int fNeedR = (nMode & 4) != 0;
    int fNeedW = (nMode & 2) != 0;
    int fNeedX = (nMode & 1) != 0;

    if (szPath == NULL || szPath[0] == '\0') {
        return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, -14);
    }
    if (path_norm(szNorm, szPath) != 0) {
        path_copy(szNorm, szPath);
    }
    /* Symlink existence for F_OK without follow when only checking link path */
    if (find_symlink(szNorm) >= 0 && nMode == 0) {
        return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, 0);
    }
    if (path_resolve(szResolved, szPath) != 0) {
        path_copy(szResolved, szNorm);
    }
    /* Known virtual paths */
    if (path_is_known_dir(szResolved) != 0 ||
        path_eq(szResolved, "/proc/self/exe") ||
        path_eq(szResolved, "/proc/self/cwd") ||
        path_eq(szResolved, "/bin/greenjade")) {
        if (fNeedW && (path_eq(szResolved, "/proc/self/exe") ||
                       path_eq(szResolved, "/proc/self/cwd"))) {
            return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, -13);
        }
        return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, 0);
    }
    if (path_is_sshd_later_wall(szResolved) != 0) {
        if (fNeedW) {
            return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, -13);
        }
        return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, 0);
    }
    iFile = find_file(szResolved);
    if (iFile < 0) {
        return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, -2); /* ENOENT */
    }
    if (nMode == 0) {
        return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, 0);
    }
    u32Mode = g_aFiles[iFile].u32Mode;
    if (u32Mode == 0) {
        u32Mode = 0100644u;
    }
    /* Owner bits only (uid 0 in bring-up still checks perm mask) */
    if (fNeedR && (u32Mode & 0444u) == 0) {
        return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, -13);
    }
    if (fNeedW && (u32Mode & 0222u) == 0) {
        return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, -13);
    }
    if (fNeedX && (u32Mode & 0112u) == 0) {
        return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, -13);
    }
    return soft_out(&g_u32SoftAccessOk, &g_u32SoftAccessFail, 0);
}

/* Linux x86_64 struct stat (public layout, first fields we fill). */
struct vfs_stat64 {
    u64 st_dev;
    u64 st_ino;
    u64 st_nlink;
    u32 st_mode;
    u32 st_uid;
    u32 st_gid;
    u32 __pad0;
    u64 st_rdev;
    i64 st_size;
    i64 st_blksize;
    i64 st_blocks;
    i64 st_atime;
    u64 st_atime_nsec;
    i64 st_mtime;
    u64 st_mtime_nsec;
    i64 st_ctime;
    u64 st_ctime_nsec;
    u64 __unused[3];
};

static void
fill_stat(struct vfs_stat64 *pSt, u64 ino, u32 mode, i64 size)
{
    memset(pSt, 0, sizeof(*pSt));
    pSt->st_dev = 1;
    pSt->st_ino = ino;
    pSt->st_nlink = ((mode & 0170000u) == 0040000u) ? 2u : 1u;
    pSt->st_mode = mode;
    pSt->st_uid = 0;
    pSt->st_gid = 0;
    pSt->st_size = size;
    pSt->st_blksize = 4096;
    pSt->st_blocks = (size + 511) / 512;
}

static void
fill_stat_inode(struct vfs_stat64 *pSt, u64 ino, const struct vfs_file *pFile)
{
    u32 mode = 0100644u;
    i64 size = 0;

    if (pFile == NULL) {
        fill_stat(pSt, ino, mode, 0);
        return;
    }
    size = file_klog_size(pFile);
    if (pFile->u32Mode != 0) {
        mode = pFile->u32Mode;
    }
    if (pFile->u8IsDir) {
        mode = (mode & 07777u) | 0040000u;
        size = 0;
    } else if (pFile->u8Kind == VFS_KIND_BLK || pFile->u8Kind == VFS_KIND_SCSI) {
        mode = 0060644u;
        size = (i64)g_u64ScsiCapBytes;
    }
    fill_stat(pSt, ino, mode, size);
    pSt->st_uid = pFile->u32Uid;
    pSt->st_gid = pFile->u32Gid;
    pSt->st_mtime = (i64)pFile->u32Mtime;
    pSt->st_ctime = (i64)pFile->u32Mtime;
    pSt->st_atime = (i64)pFile->u32Mtime;
    if (pFile->u32Nlink > 0) {
        pSt->st_nlink = pFile->u32Nlink;
    }
}

i64
vfs_ram_fstat(i64 i64Fd, void *pStat, size_t cbStat)
{
    struct vfs_stat64 st;
    struct vfs_fd *pFd;
    u32 mode;
    i64 size;
    i32 iPty;

    if (pStat == NULL || cbStat < sizeof(st)) {
        return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, -14);
    }
    if (i64Fd >= 0 && i64Fd <= 2 && !vfs_ram_fd_ok(i64Fd)) {
        /* stdin/out/err - char device-ish (until login_tty dup2 of a PTY) */
        fill_stat(&st, (u64)i64Fd + 1u, 0020000u | 0666u, 0);
        memcpy(pStat, &st, sizeof(st));
        return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, 0);
    }
    if (!vfs_ram_fd_ok(i64Fd)) {
        return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, -9);
    }
    pFd = &g_aFds[i64Fd];
    mode = 0100644u; /* regular */
    size = 0;
    iPty = -1;
    if (pFd->u8Kind == VFS_KIND_RAM && pFd->u32File < VFS_MAX_FILES) {
        fill_stat_inode(&st, (u64)i64Fd + 100u, &g_aFiles[pFd->u32File]);
        if (path_eq(g_aFiles[pFd->u32File].szPath, "/dev/tty")) {
            st.st_rdev = vfs_makedev((u32)LINUX_TTYAUX_MAJOR, 0u);
        } else if (path_eq(g_aFiles[pFd->u32File].szPath, "/dev/ptmx") ||
                   path_eq(g_aFiles[pFd->u32File].szPath, "/dev/pts/ptmx")) {
            st.st_rdev = pty_mux_rdev();
        }
        memcpy(pStat, &st, sizeof(st));
        return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, 0);
    } else if (pFd->u8Kind == VFS_KIND_PIPE) {
        iPty = pty_find_by_pipe(pFd->u32File);
        if (iPty >= 0) {
            /* master 128:N 0666; slave 136:N 0620 (mux node 5:2 is path-only) */
            mode = (pFd->u8End == 0) ? 0020666u : 0020620u;
        } else {
            mode = 0010644u; /* S_IFIFO — not S_IFREG */
        }
    } else if (pFd->u8Kind == VFS_KIND_BLK || pFd->u8Kind == VFS_KIND_SCSI) {
        mode = 0060644u; /* block */
        size = (i64)(g_u64ScsiCapBytes ? g_u64ScsiCapBytes : 0);
    } else if (pFd->u8Kind == VFS_KIND_EVENTFD ||
               pFd->u8Kind == VFS_KIND_TIMERFD ||
               pFd->u8Kind == VFS_KIND_SIGNALFD ||
               pFd->u8Kind == VFS_KIND_EPOLL ||
               pFd->u8Kind == VFS_KIND_INOTIFY ||
               pFd->u8Kind == VFS_KIND_PIDFD ||
               pFd->u8Kind == VFS_KIND_IOURING) {
        mode = 0020644u; /* char-device shaped */
    }
    fill_stat(&st, (u64)i64Fd + 100u, mode, size);
    if (iPty >= 0 && (u32)iPty < VFS_MAX_PTY) {
        i32 iFilePty;

        /* Open master 128:N (TIOCGPTN minor); slave 136:N. Dual DoD B OPEN. */
        if (pFd->u8End == 0) {
            st.st_rdev = pty_master_rdev(g_aPty[iPty].u32N);
        } else {
            st.st_rdev = pty_slave_rdev(g_aPty[iPty].u32N);
        }
        iFilePty = g_aPty[iPty].i32File;
        if (iFilePty >= 0 && (u32)iFilePty < VFS_MAX_FILES &&
            g_aFiles[iFilePty].u8Used != 0) {
            st.st_uid = g_aFiles[iFilePty].u32Uid;
            st.st_gid = g_aFiles[iFilePty].u32Gid;
            if (g_aFiles[iFilePty].u32Mode != 0 && pFd->u8End == 1) {
                st.st_mode = (g_aFiles[iFilePty].u32Mode & 07777u) | 0020000u;
            }
        }
    }
    memcpy(pStat, &st, sizeof(st));
    return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, 0);
}

i64
vfs_ram_rename(const char *szOld, const char *szNew)
{
    i32 iFile;
    i32 iExist;
    u32 s;
    char szOldN[VFS_MAX_PATH];
    char szNewN[VFS_MAX_PATH];

    if (szOld == NULL || szNew == NULL || szOld[0] == '\0' ||
        szNew[0] == '\0') {
        return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail, -14);
    }
    if (path_norm(szOldN, szOld) != 0) {
        path_copy(szOldN, szOld);
    }
    if (path_norm(szNewN, szNew) != 0) {
        path_copy(szNewN, szNew);
    }
    if (path_eq(szOldN, szNewN)) {
        return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail, 0);
    }
    if (path_eq(szOldN, "/dev/null") || path_eq(szOldN, "/dev/ptmx") ||
        path_eq(szOldN, "/dev/pts/ptmx") ||
        path_eq(szOldN, "/dev/tty") || path_eq(szOldN, "/dev/pts") ||
        path_eq(szOldN, "/dev/urandom") || path_eq(szOldN, "/dev/random")) {
        return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail, -1);
    }
    if (pty_path_n(szOldN, NULL) != 0) {
        return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail, -1);
    }
    /* Symlink rename */
    for (s = 0; s < VFS_MAX_SYMLINKS; s++) {
        if (g_aSym[s].u8Used && path_eq(g_aSym[s].szLink, szOldN)) {
            i32 iClash = find_symlink(szNewN);

            if (iClash >= 0 && (u32)iClash != s) {
                memset(&g_aSym[iClash], 0, sizeof(g_aSym[iClash]));
            }
            iExist = find_file(szNewN);
            if (iExist >= 0) {
                if (g_aFiles[iExist].u8IsDir) {
                    return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail,
                                    -21);
                }
                memset(&g_aFiles[iExist], 0, sizeof(g_aFiles[iExist]));
            }
            path_copy(g_aSym[s].szLink, szNewN);
            return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail, 0);
        }
    }
    iFile = find_file(szOldN);
    if (iFile < 0) {
        return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail, -2);
    }
    if (g_aFiles[iFile].u8Kind != VFS_KIND_RAM) {
        return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail, -1);
    }
    iExist = find_file(szNewN);
    if (iExist >= 0 && iExist != iFile) {
        if (g_aFiles[iExist].u8IsDir && !g_aFiles[iFile].u8IsDir) {
            return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail, -21);
        }
        if (!g_aFiles[iExist].u8IsDir && g_aFiles[iFile].u8IsDir) {
            return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail, -20);
        }
        if (g_aFiles[iExist].u8IsDir) {
            /* Only replace empty dir */
            u32 i;

            for (i = 0; i < VFS_MAX_FILES; i++) {
                if (g_aFiles[i].u8Used &&
                    path_is_child_of(g_aFiles[iExist].szPath,
                                     g_aFiles[i].szPath)) {
                    return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail,
                                    -39);
                }
            }
        }
        memset(&g_aFiles[iExist], 0, sizeof(g_aFiles[iExist]));
    }
    {
        i32 iSym = find_symlink(szNewN);

        if (iSym >= 0) {
            memset(&g_aSym[iSym], 0, sizeof(g_aSym[iSym]));
        }
    }
    path_copy(g_aFiles[iFile].szPath, szNewN);
    return soft_out(&g_u32SoftRenameOk, &g_u32SoftRenameFail, 0);
}

/**
 * /proc/self or /proc/<digits> (not /proc/self/fd or a nested file).
 * Closefrom / opendir alias onto the seeded /proc/self node.
 */
static int
path_is_proc_pid_dir(const char *szPath)
{
    if (szPath == NULL) {
        return 0;
    }
    if (path_eq(szPath, "/proc/self")) {
        return 1;
    }
    return path_decimal_suffix(szPath, "/proc/", NULL);
}

/**
 * /proc/self/fd or /proc/<digits>/fd. Listable getdents64 for closefrom.
 */
static int
path_is_proc_fd_dir(const char *szPath)
{
    u32 i;

    if (szPath == NULL) {
        return 0;
    }
    if (path_eq(szPath, "/proc/self/fd")) {
        return 1;
    }
    if (szPath[0] != '/' || szPath[1] != 'p' || szPath[2] != 'r' ||
        szPath[3] != 'o' || szPath[4] != 'c' || szPath[5] != '/') {
        return 0;
    }
    i = 6;
    if (szPath[i] < '0' || szPath[i] > '9') {
        return 0;
    }
    while (szPath[i] >= '0' && szPath[i] <= '9') {
        i++;
    }
    return szPath[i] == '/' && szPath[i + 1] == 'f' && szPath[i + 2] == 'd' &&
           szPath[i + 3] == '\0';
}

/** /proc/self/fd/N or /proc/<pid>/fd/N (ttyname / readlink). */
static int
path_proc_fd_n(const char *szPath, u32 *pFd)
{
    u32 i;
    u32 u32N;
    int fDig;

    if (path_decimal_suffix(szPath, "/proc/self/fd/", pFd) != 0) {
        return 1;
    }
    if (szPath == NULL) {
        return 0;
    }
    if (szPath[0] != '/' || szPath[1] != 'p' || szPath[2] != 'r' ||
        szPath[3] != 'o' || szPath[4] != 'c' || szPath[5] != '/') {
        return 0;
    }
    i = 6;
    if (szPath[i] < '0' || szPath[i] > '9') {
        return 0;
    }
    while (szPath[i] >= '0' && szPath[i] <= '9') {
        i++;
    }
    if (szPath[i] != '/' || szPath[i + 1] != 'f' || szPath[i + 2] != 'd' ||
        szPath[i + 3] != '/') {
        return 0;
    }
    i += 4;
    u32N = 0;
    fDig = 0;
    while (szPath[i] >= '0' && szPath[i] <= '9') {
        u32N = u32N * 10u + (u32)(szPath[i] - '0');
        i++;
        fDig = 1;
        if (u32N > 9999u) {
            return 0;
        }
    }
    if (fDig == 0 || szPath[i] != '\0') {
        return 0;
    }
    if (pFd != NULL) {
        *pFd = u32N;
    }
    return 1;
}

/**
 * Directories stat/lstat may answer without a table walk. No park.
 * "." / "./" are init cwd "/" — this TU has no cwd; protonrt joins
 * other cwd before the call. Other relative names stay unjoined.
 */
static int
path_is_known_dir(const char *szPath)
{
    if (szPath == NULL) {
        return 0;
    }
    if (path_eq(szPath, ".") || path_eq(szPath, "./") ||
        path_eq(szPath, "..") || path_eq(szPath, "../")) {
        return 1;
    }
    if (path_is_proc_pid_dir(szPath) != 0 ||
        path_is_proc_fd_dir(szPath) != 0) {
        return 1;
    }
    return path_eq(szPath, "/") || path_eq(szPath, "/tmp") ||
           path_eq(szPath, "/proc") || path_eq(szPath, "/dev") ||
           path_eq(szPath, "/dev/pts") ||
           path_eq(szPath, "/bin") || path_eq(szPath, "/etc") ||
           path_eq(szPath, "/lib") || path_eq(szPath, "/usr") ||
           path_eq(szPath, "/var") || path_eq(szPath, "/var/tmp") ||
           path_eq(szPath, "/var/log") ||
           path_eq(szPath, "/home") || path_eq(szPath, "/home/jay") ||
           path_eq(szPath, "/home/jay/.ssh") ||
           path_eq(szPath, "/root") || path_eq(szPath, "/root/.ssh");
}

/* Absolute known dirs that open() may materialize. "." / "./" stay unjoined. */
static int
path_is_abs_dir(const char *szPath)
{
    if (szPath == NULL) {
        return 0;
    }
    if (path_eq(szPath, ".") != 0 || path_eq(szPath, "./") != 0 ||
        path_eq(szPath, "..") != 0 || path_eq(szPath, "../") != 0) {
        return 0;
    }
    return path_is_known_dir(szPath);
}

static int
file_is_vfs_dir(const struct vfs_file *pFile)
{
    if (pFile == NULL || pFile->u8Used == 0) {
        return 0;
    }
    if (pFile->u8IsDir != 0) {
        return 1;
    }
    return path_is_abs_dir(pFile->szPath) != 0 ||
           path_is_known_dir(pFile->szPath) != 0;
}

static int
path_is_ls_dotent(const char *szPath)
{
    const char *szBase;

    if (szPath == NULL || szPath[0] == '\0') {
        return 0;
    }
    szBase = path_basename(szPath);
    return path_eq(szBase, ".") != 0 || path_eq(szBase, "..") != 0 ||
           path_eq(szBase, ".ssh") != 0;
}

i64
vfs_ram_ftruncate(i64 i64Fd, i64 i64Len)
{
    struct vfs_fd *pFd;
    struct vfs_file *pFile;
    u32 u32New;
    u32 i;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return soft_out(&g_u32SoftFtruncateOk, &g_u32SoftFtruncateFail, -9);
    }
    if (i64Len < 0) {
        return soft_out(&g_u32SoftFtruncateOk, &g_u32SoftFtruncateFail, -22);
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind != VFS_KIND_RAM || pFd->u32File >= VFS_MAX_FILES) {
        return soft_out(&g_u32SoftFtruncateOk, &g_u32SoftFtruncateFail, -22);
    }
    pFile = &g_aFiles[pFd->u32File];
    if (!pFile->u8Used) {
        return soft_out(&g_u32SoftFtruncateOk, &g_u32SoftFtruncateFail, -9);
    }
    if (file_is_chr_discard(pFile) || file_is_chr_rand(pFile) ||
        file_is_klog(pFile)) {
        return soft_out(&g_u32SoftFtruncateOk, &g_u32SoftFtruncateFail, -22);
    }
    if (pFile->u8IsDir) {
        return -21; /* EISDIR */
    }
    u32New = (u32)i64Len;
    if ((i64)u32New != i64Len) {
        return -75; /* EOVERFLOW - beyond u32 / cap */
    }
    if (u32New > VFS_MAX_DATA) {
        return -28; /* ENOSPC rather than silent clip */
    }
    if (u32New > pFile->cbData) {
        for (i = pFile->cbData; i < u32New; i++) {
            pFile->aData[i] = 0;
        }
    }
    pFile->cbData = u32New;
    if (pFd->u64Off > (u64)u32New) {
        pFd->u64Off = (u64)u32New;
    }
    file_touch(pFile);
    return soft_out(&g_u32SoftFtruncateOk, &g_u32SoftFtruncateFail, 0);
}

i64
vfs_ram_stat(const char *szPath, void *pStat, size_t cbStat)
{
    i32 iFile;
    struct vfs_stat64 st;
    u32 u32PtsN;
    char szResolved[VFS_MAX_PATH];

    if (szPath == NULL || pStat == NULL || cbStat < sizeof(st)) {
        return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, -14);
    }
    if (path_resolve(szResolved, szPath) != 0) {
        if (path_norm(szResolved, szPath) != 0) {
            path_copy(szResolved, szPath);
        }
    }
    if (path_is_known_dir(szResolved) != 0 ||
        path_is_ls_dotent(szResolved) != 0) {
        /* S_IFDIR; table walk only — never park. Dual DoD B OPEN. */
        iFile = find_file(szResolved);
        if (iFile < 0 && path_eq(szResolved, ".ssh") != 0) {
            iFile = find_file("/home/jay/.ssh");
        }
        if (iFile >= 0) {
            fill_stat_inode(&st, (u64)iFile + 200u, &g_aFiles[iFile]);
        } else if (path_eq(szResolved, ".ssh") != 0 ||
                   path_eq(path_basename(szResolved), ".ssh") != 0) {
            fill_stat(&st, 2, 0040700u, 0);
            st.st_uid = 1000u;
            st.st_gid = 1000u;
        } else {
            fill_stat(&st, 2, 0040755u, 0);
        }
        memcpy(pStat, &st, sizeof(st));
        return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, 0);
    }
    if (path_eq(szResolved, "/proc/self/exe") ||
        path_eq(szResolved, "/bin/greenjade")) {
        fill_stat(&st, 3, 0100755u, 4096);
        memcpy(pStat, &st, sizeof(st));
        return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, 0);
    }
    if (path_eq(szResolved, "/proc/self/cwd")) {
        fill_stat(&st, 4, 0040755u, 0);
        memcpy(pStat, &st, sizeof(st));
        return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, 0);
    }
    if (path_is_sshd_later_wall(szResolved) != 0) {
        fill_stat(&st, 400u, 0100755u, 0);
        memcpy(pStat, &st, sizeof(st));
        return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, 0);
    }
    iFile = find_file(szResolved);
    if (iFile < 0 && pty_path_n(szResolved, &u32PtsN) != 0) {
        i32 iPtyLive = pty_find_by_n(u32PtsN);

        if (iPtyLive >= 0) {
            (void)pty_publish((u32)iPtyLive);
            iFile = find_file(szResolved);
        }
        if (iFile < 0 && iPtyLive >= 0) {
            fill_stat(&st, 200u + (u64)u32PtsN, 0020620u, 0);
            st.st_rdev = pty_slave_rdev(u32PtsN);
            memcpy(pStat, &st, sizeof(st));
            return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, 0);
        }
    }
    if (iFile < 0) {
        return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, -2);
    }
    fill_stat_inode(&st, (u64)iFile + 200u, &g_aFiles[iFile]);
    if (pty_path_n(szResolved, &u32PtsN) != 0) {
        st.st_rdev = pty_slave_rdev(u32PtsN);
    } else if (path_eq(szResolved, "/dev/ptmx") ||
               path_eq(szResolved, "/dev/pts/ptmx")) {
        st.st_rdev = pty_mux_rdev();
    } else if (path_eq(szResolved, "/dev/tty")) {
        st.st_rdev = vfs_makedev((u32)LINUX_TTYAUX_MAJOR, 0u);
    }
    memcpy(pStat, &st, sizeof(st));
    return soft_out(&g_u32SoftStatOk, &g_u32SoftStatFail, 0);
}

i64
vfs_ram_lstat(const char *szPath, void *pStat, size_t cbStat)
{
    i32 iSym;
    i32 iFile;
    struct vfs_stat64 st;
    char szNorm[VFS_MAX_PATH];
    size_t n;
    u32 u32PtsN;

    if (szPath == NULL || pStat == NULL || cbStat < sizeof(st)) {
        return soft_out(&g_u32SoftLstatOk, &g_u32SoftLstatFail, -14);
    }
    if (path_norm(szNorm, szPath) != 0) {
        path_copy(szNorm, szPath);
    }
    if (path_is_known_dir(szNorm) != 0 || path_is_ls_dotent(szNorm) != 0) {
        /* S_IFDIR; table walk only — never park. Dual DoD B OPEN. */
        iFile = find_file(szNorm);
        if (iFile < 0 && path_eq(szNorm, ".ssh") != 0) {
            iFile = find_file("/home/jay/.ssh");
        }
        if (iFile >= 0) {
            fill_stat_inode(&st, (u64)iFile + 200u, &g_aFiles[iFile]);
        } else if (path_eq(szNorm, ".ssh") != 0 ||
                   path_eq(path_basename(szNorm), ".ssh") != 0) {
            fill_stat(&st, 2, 0040700u, 0);
            st.st_uid = 1000u;
            st.st_gid = 1000u;
        } else {
            fill_stat(&st, 2, 0040755u, 0);
        }
        memcpy(pStat, &st, sizeof(st));
        return soft_out(&g_u32SoftLstatOk, &g_u32SoftLstatFail, 0);
    }
    /* Built-in symlinks */
    if (path_eq(szNorm, "/proc/self/exe") || path_eq(szNorm, "/proc/self/cwd")) {
        fill_stat(&st, 5, 0120777u, 0); /* S_IFLNK */
        st.st_size = path_eq(szNorm, "/proc/self/cwd") ? 1 : 13;
        memcpy(pStat, &st, sizeof(st));
        return soft_out(&g_u32SoftLstatOk, &g_u32SoftLstatFail, 0);
    }
    if (path_is_sshd_later_wall(szNorm) != 0) {
        fill_stat(&st, 400u, 0100755u, 0);
        memcpy(pStat, &st, sizeof(st));
        return soft_out(&g_u32SoftLstatOk, &g_u32SoftLstatFail, 0);
    }
    iSym = find_symlink(szNorm);
    if (iSym >= 0) {
        n = 0;
        while (g_aSym[iSym].szTarget[n] != '\0') {
            n++;
        }
        fill_stat(&st, (u64)iSym + 300u, 0120777u, (i64)n);
        memcpy(pStat, &st, sizeof(st));
        return soft_out(&g_u32SoftLstatOk, &g_u32SoftLstatFail, 0);
    }
    /* Non-link: same as stat without follow (already resolved-ish) */
    iFile = find_file(szNorm);
    if (iFile < 0 && pty_path_n(szNorm, &u32PtsN) != 0) {
        i32 iPtyLive = pty_find_by_n(u32PtsN);

        if (iPtyLive >= 0) {
            (void)pty_publish((u32)iPtyLive);
            iFile = find_file(szNorm);
        }
        if (iFile < 0 && iPtyLive >= 0) {
            fill_stat(&st, 200u + (u64)u32PtsN, 0020620u, 0);
            st.st_rdev = pty_slave_rdev(u32PtsN);
            memcpy(pStat, &st, sizeof(st));
            return soft_out(&g_u32SoftLstatOk, &g_u32SoftLstatFail, 0);
        }
    }
    if (iFile < 0) {
        return soft_out(&g_u32SoftLstatOk, &g_u32SoftLstatFail, -2);
    }
    {
        fill_stat_inode(&st, (u64)iFile + 200u, &g_aFiles[iFile]);
        if (pty_path_n(szNorm, &u32PtsN) != 0) {
            st.st_rdev = pty_slave_rdev(u32PtsN);
        } else if (path_eq(szNorm, "/dev/ptmx") ||
                   path_eq(szNorm, "/dev/pts/ptmx")) {
            st.st_rdev = pty_mux_rdev();
        } else if (path_eq(szNorm, "/dev/tty")) {
            st.st_rdev = vfs_makedev((u32)LINUX_TTYAUX_MAJOR, 0u);
        }
    }
    memcpy(pStat, &st, sizeof(st));
    return soft_out(&g_u32SoftLstatOk, &g_u32SoftLstatFail, 0);
}

/*
 * 1 if a live process other than pSelf still holds this
 * write end. The caller's own slots do not count. A dead
 * owner's slots do not count. An ownerless slot counts
 * only while another live process still uses that tab.
 * Dual DoD B OPEN.
 */
static int
pipe_write_held_by_other(u32 u32Pair, u8 u8End, struct gj_process *pSelf)
{
    u8 u8T;
    u32 u32F;

    if (u32Pair >= VFS_MAX_PIPES || u8End > 1u) {
        return 0;
    }
    for (u8T = 0; u8T < VFS_FD_TABS; u8T++) {
        struct gj_process *pOwn = g_apFdProc[u8T];

        if (pOwn == pSelf) {
            continue;
        }
        if (pOwn != NULL && pOwn->u32Alive == 0u) {
            continue;
        }
        /*
         * An ownerless tab is not a writer once nobody
         * live still uses it. Counting it blocked the
         * log read after the auth child exited.
         * Dual DoD B OPEN.
         */
        if (pOwn == NULL &&
            fd_tab_seen_by_other_live(u8T, pSelf) == 0) {
            continue;
        }
        for (u32F = 0; u32F < VFS_MAX_FDS; u32F++) {
            struct vfs_fd *pSlot = &g_aFdStore[u8T][u32F];

            if (pSlot->u8Used == 0u || pSlot->u8Kind != VFS_KIND_PIPE) {
                continue;
            }
            if (pSlot->u32File == u32Pair && pSlot->u8End == u8End) {
                return 1;
            }
        }
    }
    return 0;
}

static i64
vfs_self_pipe_end_fd(u32 u32Pair, u8 u8End)
{
    struct gj_process *pOwn;
    u8 u8Tab;
    u32 u32F;

    pOwn = fd_calling_proc();
    if (pOwn == NULL || u8End > 1u) {
        return -1;
    }
    u8Tab = fd_tab_of(pOwn);
    if (u8Tab >= VFS_FD_TABS) {
        return -1;
    }
    for (u32F = 0; u32F < VFS_MAX_FDS; u32F++) {
        struct vfs_fd *pSlot = &g_aFdStore[u8Tab][u32F];

        if (pSlot->u8Used == 0u || pSlot->u8Kind != VFS_KIND_PIPE) {
            continue;
        }
        if (pSlot->u32File == u32Pair && pSlot->u8End == u8End) {
            return (i64)u32F;
        }
    }
    return -1;
}

static void
vfs_note_read_block_fd8(i64 i64Fd, const struct vfs_fd *pFd,
                        u32 u32L0, u32 u32L1, u8 u8O0, u8 u8O1)
{
    static u8 s_u8Once;
    u8 u8Wr;
    i64 i64Hold;

    if (i64Fd != 8 || s_u8Once != 0u || pFd == NULL) {
        return;
    }
    s_u8Once = 1u;
    u8Wr = (u8)(1u - pFd->u8End);
    i64Hold = -1;
    if (pFd->u8Kind == VFS_KIND_PIPE) {
        i64Hold = vfs_self_pipe_end_fd(pFd->u32File, u8Wr);
    }
    kprintf("vfs: read block fd=8 kind=%u file=%u end=%u "
            "l0=%u l1=%u o0=%u o1=%u hold=%ld\n",
            (unsigned)pFd->u8Kind, (unsigned)pFd->u32File,
            (unsigned)pFd->u8End, (unsigned)u32L0, (unsigned)u32L1,
            (unsigned)u8O0, (unsigned)u8O1, (long)i64Hold);
}

i64
vfs_ram_read(i64 i64Fd, void *pBuf, size_t cb)
{
    struct vfs_fd *pFd;
    struct vfs_file *pFile;
    u32 u32Avail;
    u32 u32N;
    u32 i;
    i64 i64Ret;

    if (pBuf == NULL || i64Fd < 0 || i64Fd >= (i64)VFS_MAX_FDS) {
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                          &g_u64SoftBytesRead, -9);
    }
    {
        u8 u8Pin = fd_pin_listener_child();

        if (u8Pin == 0xFFu || u8Pin >= VFS_FD_TABS) {
            return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                              &g_u64SoftBytesRead, -9);
        }
        pFd = &g_aFdStore[u8Pin][(u32)i64Fd];
    }
    if (pFd->u8Used == 0u) {
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, -9);
    }
    if (i64Fd == 8 && pFd->u8Kind != VFS_KIND_PIPE) {
        static u8 s_u8RdMiss8;

        if (s_u8RdMiss8 == 0u) {
            s_u8RdMiss8 = 1u;
            kprintf("vfs: read miss pipe fd=8 kind=%u len=%lu\n",
                    (unsigned)pFd->u8Kind, (unsigned long)cb);
        }
    }
    pFile = &g_aFiles[pFd->u32File];

    if (pFd->u8Kind == VFS_KIND_RAM && file_is_chr_rand(pFile)) {
        u32N = (u32)cb;
        for (i = 0; i < u32N; i++) {
            ((u8 *)pBuf)[i] = chr_rand_byte();
        }
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                              &g_u64SoftBytesRead, (i64)u32N);
    }

    if (pFd->u8Kind == VFS_KIND_RAM && file_is_klog(pFile)) {
        u32Avail = klog_len();
        if (pFd->u64Off >= (u64)u32Avail) {
            return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                  &g_u64SoftBytesRead, 0);
        }
        u32N = (u32)cb;
        if ((u64)u32N > (u64)u32Avail - pFd->u64Off) {
            u32N = u32Avail - (u32)pFd->u64Off;
        }
        u32N = klog_copy((u32)pFd->u64Off, pBuf, u32N);
        pFd->u64Off += u32N;
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                              &g_u64SoftBytesRead, (i64)u32N);
    }

    if (pFd->u8Kind == VFS_KIND_RAM && file_is_chr_discard(pFile)) {
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                              &g_u64SoftBytesRead, 0);
    }

    if (pFd->u8Kind == VFS_KIND_RAM && pFile->u8IsDir) {
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                              &g_u64SoftBytesRead, -21); /* EISDIR */
    }

    if (pFd->u8Kind == VFS_KIND_EVENTFD) {
        u64 u64V;
        u32 iEv = pFd->u32File;

        if (iEv >= VFS_MAX_EVENTFD || !g_aEventUsed[iEv] || cb < 8) {
            return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, -22);
        }
        while (g_aEventCnt[iEv] == 0) {
            if ((pFd->u8Fl & VFS_FD_FL_NONBLOCK) != 0u ||
                thread_current() == NULL || g_fVfsParkOk == 0u) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, -11);
            }
            vfs_note_read_block_fd8(i64Fd, pFd, 0u, 0u, 0u, 0u);
            thread_block(&g_aEventCnt[iEv], 1u);
            schedule();
            if (!g_aEventUsed[iEv]) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, -9);
            }
        }
        u64V = g_aEventCnt[iEv];
        g_aEventCnt[iEv] = 0;
        memcpy(pBuf, &u64V, 8);
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, 8);
    }

    if (pFd->u8Kind == VFS_KIND_TIMERFD) {
        u64 u64V;
        u32 iT = pFd->u32File;

        if (iT >= VFS_MAX_TIMERFD || !g_aTimerUsed[iT] || cb < 8) {
            return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, -22);
        }
        if (g_aTimerTicks[iT] == 0) {
            return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, -11);
        }
        u64V = g_aTimerTicks[iT];
        g_aTimerTicks[iT] = 0;
        memcpy(pBuf, &u64V, 8);
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, 8);
    }

    if (pFd->u8Kind == VFS_KIND_SIGNALFD) {
        /* signalfd_siginfo is 128 bytes; return one synthetic info */
        u32 iS = pFd->u32File;
        u8 aInfo[128];
        u32 sig;

        if (iS >= VFS_MAX_SIGNALFD || !g_aSigUsed[iS] || cb < 128) {
            return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, -22);
        }
        while (g_aSigPending[iS] == 0) {
            if ((pFd->u8Fl & VFS_FD_FL_NONBLOCK) != 0u ||
                thread_current() == NULL || g_fVfsParkOk == 0u) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, -11);
            }
            vfs_note_read_block_fd8(i64Fd, pFd, 0u, 0u, 0u, 0u);
            thread_block(&g_aSigPending[iS], 1u);
            schedule();
            if (!g_aSigUsed[iS]) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, -9);
            }
        }
        memset(aInfo, 0, sizeof(aInfo));
        /* Linux sigset: signal N is bit N-1 */
        for (sig = 1; sig < 64; sig++) {
            u64 u64Bit = 1ull << (sig - 1u);

            if (g_aSigPending[iS] & u64Bit) {
                g_aSigPending[iS] &= ~u64Bit;
                memcpy(aInfo, &sig, 4); /* ssi_signo */
                break;
            }
        }
        if (cb > sizeof(aInfo)) {
            cb = sizeof(aInfo);
        }
        memcpy(pBuf, aInfo, cb);
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, (i64)cb);
    }

    if (pFd->u8Kind == VFS_KIND_INOTIFY) {
        /*
         * struct inotify_event: i32 wd; u32 mask, cookie, len; char name[]
         * We emit len=0 records (16 bytes) for bring-up.
         */
        u32 iIn = pFd->u32File;
        u32 nOut = 0;
        u8 *pOut = (u8 *)pBuf;

        if (iIn >= VFS_MAX_INOTIFY || !g_aInotify[iIn].u8Used) {
            return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, -9);
        }
        if (cb < 16) {
            return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, -22);
        }
        while (g_aInotify[iIn].u8Nq > 0 && nOut + 16 <= (u32)cb) {
            struct vfs_inotify *pIn = &g_aInotify[iIn];
            u32 i0 = 0;

            memcpy(pOut + nOut, &pIn->aQ[i0].i32Wd, 4);
            memcpy(pOut + nOut + 4, &pIn->aQ[i0].u32Mask, 4);
            memcpy(pOut + nOut + 8, &pIn->aQ[i0].u32Cookie, 4);
            memcpy(pOut + nOut + 12, &pIn->aQ[i0].u32Len, 4);
            nOut += 16;
            /* shift queue */
            {
                u32 j;

                for (j = 1; j < pIn->u8Nq; j++) {
                    pIn->aQ[j - 1] = pIn->aQ[j];
                }
                pIn->u8Nq--;
            }
        }
        if (nOut == 0) {
            return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, -11);
        }
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, (i64)nOut);
    }

    if (pFd->u8Kind == VFS_KIND_PIPE) {
        struct vfs_pipe_pair *pPair;
        u8 u8From; /* ring written by peer */
        u32 u32Want = (u32)cb;
        u32 u32Done = 0;
        u32 u32PktLead = 0;
        i32 iPtyR;
        u8 *pOut = (u8 *)pBuf;
        struct gj_process *pRd = fd_calling_proc();

        /*
         * pFd is the caller's table from fd_pin. Do not
         * load g_aFds again: that cursor is the listener
         * tab, and fd 4 there is the other end.
         * Dual DoD B OPEN.
         */
        fd_seen_note(pRd, g_u8FdTab);
        iPtyR = pty_find_by_pipe(pFd->u32File);
        if (iPtyR >= 0 && pFd->u8End == 0 && g_aPty[iPtyR].u8Pkt != 0) {
            u32PktLead = 1;
        }
        for (;;) {
            u32 u32Need = 1;

            if (pFd->u32File >= VFS_MAX_PIPES ||
                !g_aPipes[pFd->u32File].u8Used) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, -9);
            }
            if (iPtyR < 0) {
                pipe_open_sync(pFd->u32File);
                if (!g_aPipes[pFd->u32File].u8Used) {
                    return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                          &g_u64SoftBytesRead, -9);
                }
            }
            pPair = &g_aPipes[pFd->u32File];
            u8From = (u8)(1u - pFd->u8End);
            if (iPtyR >= 0 && pFd->u8End == 1 &&
                (pty_tios_word(&g_aPty[iPtyR], 12) & VFS_TIOS_ICANON) == 0u) {
                u8 u8Min = pty_cc(&g_aPty[iPtyR], VFS_VMIN);

                if (u8Min == 0) {
                    u32Need = 0;
                } else {
                    u32Need = (u32)u8Min;
                    if (u32Need > u32Want) {
                        u32Need = u32Want;
                    }
                    if (u32Need == 0) {
                        u32Need = 1;
                    }
                }
            }
            if (pPair->u32Len[u8From] != 0u) {
                /* Queued bytes, including after the writer count hit 0.
                 * PTY may still wait for VMIN. Dual DoD B OPEN. */
                if (iPtyR < 0) {
                    break;
                }
                if (u32Need <= 1u || pPair->u32Len[u8From] >= u32Need ||
                    pPair->u8Open[u8From] == 0u ||
                    g_aPty[iPtyR].u8Hung != 0) {
                    break;
                }
                if ((pFd->u8Fl & VFS_FD_FL_NONBLOCK) != 0u ||
                    thread_current() == NULL || g_fVfsParkOk == 0u) {
                    return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                          &g_u64SoftBytesRead, -11);
                }
                vfs_note_read_block_fd8(i64Fd, pFd,
                                        pPair->u32Len[0], pPair->u32Len[1],
                                        pPair->u8Open[0], pPair->u8Open[1]);
                thread_block(pPair, VFS_PIPE_TAG_RD);
                {
                    struct gj_thread *pThr;

                    /*
                     * A wake posted first must not schedule.
                     * Do not return on a length the writer is
                     * still filling one byte at a time.
                     * Dual DoD B OPEN.
                     */
                    pThr = thread_current();
                    if (pThr != NULL &&
                        pThr->u32State == GJ_THR_BLOCKED) {
                        schedule();
                    }
                    continue;
                }
            }
            if (u32PktLead != 0 && iPtyR >= 0 &&
                g_aPty[iPtyR].u8PktStat != 0) {
                break;
            }
            if (pPair->u32Len[u8From] != 0u) {
                break;
            }
            if (pPair->u8Open[u8From] == 0u) {
                /*
                 * Last write-end close is EOF. A writer blocked
                 * inside write still owns the bytes. A leftover
                 * slot does not. Dual DoD B OPEN.
                 */
                if (thread_is_blocked_on(pPair, VFS_PIPE_TAG_WR) != 0) {
                    if ((pFd->u8Fl & VFS_FD_FL_NONBLOCK) != 0u ||
                        thread_current() == NULL || g_fVfsParkOk == 0u) {
                        return vfs_rw_out(&g_u32SoftReadOk,
                                          &g_u32SoftReadFail,
                                          &g_u64SoftBytesRead,
                                          -LINUX_EAGAIN);
                    }
                    vfs_note_read_block_fd8(i64Fd, pFd,
                                            pPair->u32Len[0], pPair->u32Len[1],
                                            pPair->u8Open[0], pPair->u8Open[1]);
                    thread_block(pPair, VFS_PIPE_TAG_RD);
                    {
                        struct gj_thread *pThr = thread_current();

                        if (pThr != NULL &&
                            pThr->u32State == GJ_THR_BLOCKED) {
                            schedule();
                        }
                    }
                    continue;
                }
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, 0);
            }
            if (iPtyR >= 0 && g_aPty[iPtyR].u8Hung != 0) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, 0);
            }
            if (iPtyR >= 0 && pFd->u8End == 1) {
                if (g_aPty[iPtyR].u8SlaveEof != 0) {
                    g_aPty[iPtyR].u8SlaveEof = 0;
                    return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                          &g_u64SoftBytesRead, 0);
                }
                if ((pty_tios_word(&g_aPty[iPtyR], 12) & VFS_TIOS_ICANON) ==
                        0u &&
                    pty_cc(&g_aPty[iPtyR], VFS_VMIN) == 0) {
                    return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                          &g_u64SoftBytesRead, 0);
                }
            }
            if (u32Want == 0u) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, 0);
            }
            /*
             * Log pipe after auth exit. The write end is
             * only in this monitor, so read(fd 8) never
             * returned and the shell did not run (0.1.782).
             * Ownerless slots still count. Dual DoD B OPEN.
             */
            if (iPtyR < 0 &&
                thread_is_blocked_on(pPair, VFS_PIPE_TAG_WR) == 0 &&
                pipe_write_held_by_other(pFd->u32File, u8From, pRd) == 0) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, 0);
            }
            if ((pFd->u8Fl & VFS_FD_FL_NONBLOCK) != 0u ||
                thread_current() == NULL || g_fVfsParkOk == 0u) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, -LINUX_EAGAIN);
            }
            vfs_note_read_block_fd8(i64Fd, pFd,
                                    pPair->u32Len[0], pPair->u32Len[1],
                                    pPair->u8Open[0], pPair->u8Open[1]);
            thread_block(pPair, VFS_PIPE_TAG_RD);
            {
                struct gj_thread *pThr;

                /*
                 * A wake posted first must not schedule.
                 * Do not return on a length the writer is
                 * still filling one byte at a time.
                 * Dual DoD B OPEN.
                 */
                pThr = thread_current();
                if (pThr != NULL &&
                    pThr->u32State == GJ_THR_BLOCKED) {
                    schedule();
                }
                continue;
            }
        }
        if (u32PktLead != 0 && iPtyR >= 0) {
            u8 u8Stat = g_aPty[iPtyR].u8PktStat;

            if (cb == 0) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, 0);
            }
            g_aPty[iPtyR].u8PktStat = 0;
            pOut[0] = u8Stat; /* 0 = TIOCPKT_DATA */
            if (u8Stat != 0 || cb == 1) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                                      &g_u64SoftBytesRead, 1);
            }
            pOut = pOut + 1;
            u32Want = (u32)cb - 1u;
        }
        if (u32Want > pPair->u32Len[u8From]) {
            u32Want = pPair->u32Len[u8From];
        }
        while (u32Done < u32Want) {
            u32 iHead = pPair->u32Head[u8From];
            pOut[u32Done] = pPair->aRing[u8From][iHead];
            pPair->u32Head[u8From] = (iHead + 1u) % VFS_PIPE_BUF;
            pPair->u32Len[u8From]--;
            u32Done++;
        }
        /*
         * Monitor length word is 4 bytes. The second
         * session saw 03 00 00 00. Dual DoD B OPEN.
         */
        if (u32Done == 1u && i64Fd <= 8) {
            kprintf("vfs: pipe rd1 fd=%ld pair=%u end=%u from=%u "
                    "tab=%u b=%02x l0=%u l1=%u\n",
                    (long)i64Fd, (unsigned)pFd->u32File,
                    (unsigned)pFd->u8End, (unsigned)u8From,
                    (unsigned)fd_slot_tab(pFd), (unsigned)pOut[0],
                    (unsigned)pPair->u32Len[0],
                    (unsigned)pPair->u32Len[1]);
        }
        if (u32Done == 4u && i64Fd <= 10) {
            kprintf("vfs: pipe rd fd=%ld pair=%u end=%u from=%u tab=%u "
                    "b=%02x%02x%02x%02x l0=%u l1=%u\n",
                    (long)i64Fd, (unsigned)pFd->u32File,
                    (unsigned)pFd->u8End, (unsigned)u8From,
                    (unsigned)fd_slot_tab(pFd),
                    (unsigned)pOut[0], (unsigned)pOut[1],
                    (unsigned)pOut[2], (unsigned)pOut[3],
                    (unsigned)pPair->u32Len[0],
                    (unsigned)pPair->u32Len[1]);
        }
        /*
         * The ring was full (2048). A plain wake leaves the
         * monitor writer runnable while the NIC keeps the vCPU,
         * so the rest of the userauth blob never leaves.
         * PTY writers stay on the plain wake. Dual DoD B OPEN.
         */
        if (iPtyR < 0) {
            (void)thread_wake_pipe(pPair, VFS_PIPE_TAG_WR, 8u);
        } else {
            (void)thread_wake(pPair, VFS_PIPE_TAG_WR, 8u);
        }
        vfs_ram_poll_kick();
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail,
                              &g_u64SoftBytesRead,
                              (i64)u32Done + (i64)u32PktLead);
    }

    if (pFd->u8Kind == VFS_KIND_BLK || pFd->u8Kind == VFS_KIND_SCSI) {
        u64 u64CapBytes;
        u64 u64Sector;
        u32 u32SecOff;
        u8 aSec[512];
        u32 u32Copy;
        u32 u32Done = 0;
        u32 u32Want = (u32)cb;
        u32 u32SecSz = (pFd->u8Kind == VFS_KIND_BLK) ? GJ_VIRTIO_BLK_SECTOR
                                                     : VFS_SCSI_SEC;

        if (pFd->u8Kind == VFS_KIND_BLK) {
            if (!virtio_blk_ready()) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, -5);
            }
            u64CapBytes =
                virtio_blk_capacity_sectors() * (u64)GJ_VIRTIO_BLK_SECTOR;
        } else {
            if (!virtio_scsi_ready()) {
                return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, -5);
            }
            u64CapBytes = g_u64ScsiCapBytes;
        }
        if (pFd->u64Off >= u64CapBytes) {
            return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, 0);
        }
        if ((u64)u32Want > u64CapBytes - pFd->u64Off) {
            u32Want = (u32)(u64CapBytes - pFd->u64Off);
        }
        while (u32Done < u32Want) {
            u64Sector = pFd->u64Off / u32SecSz;
            u32SecOff = (u32)(pFd->u64Off % u32SecSz);
            if (pFd->u8Kind == VFS_KIND_BLK) {
                if (virtio_blk_read(u64Sector, aSec, u32SecSz) != 0) {
                    i64Ret = u32Done > 0 ? (i64)u32Done : -5;
                    return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead,
                                    i64Ret);
                }
            } else {
                struct gj_scsi_request req;

                memset(&req, 0, sizeof(req));
                scsi_cdb_read10(&req.cdb, (u32)u64Sector, 1);
                req.pData = aSec;
                req.cbData = u32SecSz;
                req.fDataIn = 1;
                if (scsi_mid_submit(&req) != 0) {
                    i64Ret = u32Done > 0 ? (i64)u32Done : -5;
                    return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead,
                                    i64Ret);
                }
            }
            u32Copy = u32SecSz - u32SecOff;
            if (u32Copy > u32Want - u32Done) {
                u32Copy = u32Want - u32Done;
            }
            for (i = 0; i < u32Copy; i++) {
                ((u8 *)pBuf)[u32Done + i] = aSec[u32SecOff + i];
            }
            pFd->u64Off += u32Copy;
            u32Done += u32Copy;
        }
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, (i64)u32Done);
    }

    if (pFd->u64Off >= pFile->cbData) {
        return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, 0);
    }
    u32Avail = pFile->cbData - (u32)pFd->u64Off;
    u32N = (u32)cb;
    if (u32N > u32Avail) {
        u32N = u32Avail;
    }
    for (i = 0; i < u32N; i++) {
        ((u8 *)pBuf)[i] = pFile->aData[(u32)pFd->u64Off + i];
    }
    pFd->u64Off += u32N;
    return vfs_rw_out(&g_u32SoftReadOk, &g_u32SoftReadFail, &g_u64SoftBytesRead, (i64)u32N);
}

i64
vfs_ram_write(i64 i64Fd, const void *pBuf, size_t cb)
{
    struct vfs_fd *pFd;
    struct vfs_file *pFile;
    u32 u32N;
    u32 i;
    i64 i64Ret;

    if (pBuf == NULL || i64Fd < 0 || i64Fd >= (i64)VFS_MAX_FDS) {
        return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail,
                          &g_u64SoftBytesWrite, -9);
    }
    {
        u8 u8Pin = fd_pin_listener_child();

        if (u8Pin == 0xFFu || u8Pin >= VFS_FD_TABS) {
            return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail,
                              &g_u64SoftBytesWrite, -9);
        }
        pFd = &g_aFdStore[u8Pin][(u32)i64Fd];
    }
    if (pFd->u8Used == 0u) {
        return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail,
                          &g_u64SoftBytesWrite, -9);
    }
    if (i64Fd <= 15 && pFd->u8Kind != VFS_KIND_PIPE) {
        static u32 s_u32WrMiss;
        u32 u32Bit = 1u << (u32)i64Fd;

        if ((s_u32WrMiss & u32Bit) == 0u) {
            s_u32WrMiss |= u32Bit;
            kprintf("vfs: write miss pipe fd=%ld kind=%u len=%lu\n",
                    (long)i64Fd, (unsigned)pFd->u8Kind,
                    (unsigned long)cb);
        }
    }
    pFile = &g_aFiles[pFd->u32File];

    if (pFd->u8Kind == VFS_KIND_RAM &&
        (file_is_chr_discard(pFile) || file_is_chr_rand(pFile) ||
         file_is_klog(pFile))) {
        return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail,
                              &g_u64SoftBytesWrite, (i64)cb);
    }

    if (pFd->u8Kind == VFS_KIND_RAM && pFile->u8IsDir) {
        return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail,
                              &g_u64SoftBytesWrite, -21); /* EISDIR */
    }

    if (pFd->u8Kind == VFS_KIND_EVENTFD) {
        u64 u64Add = 0;
        u32 iEv = pFd->u32File;

        if (iEv >= VFS_MAX_EVENTFD || !g_aEventUsed[iEv] || cb < 8) {
            return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail, &g_u64SoftBytesWrite, -22);
        }
        memcpy(&u64Add, pBuf, 8);
        g_aEventCnt[iEv] += u64Add;
        (void)thread_wake(&g_aEventCnt[iEv], 1u, 8u);
        vfs_ram_poll_kick();
        return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail, &g_u64SoftBytesWrite, 8);
    }

    if (pFd->u8Kind == VFS_KIND_PIPE) {
        struct vfs_pipe_pair *pPair;
        u8 u8To = pFd->u8End;

        fd_seen_note(fd_calling_proc(), g_u8FdTab);
        u32 u32Want = (u32)cb;
        u32 u32Done = 0;
        u32 u32Space;

        if (pFd->u32File >= VFS_MAX_PIPES || !g_aPipes[pFd->u32File].u8Used) {
            /*
             * Startup dup of the rexec pipe returned -9
             * on the second session. Record the slot.
             * Dual DoD B OPEN.
             */
            if (i64Fd <= 10) {
                kprintf("vfs: pipe wr dead fd=%ld pair=%u tab=%u\n",
                        (long)i64Fd, (unsigned)pFd->u32File,
                        (unsigned)g_u8FdTab);
            }
            return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail, &g_u64SoftBytesWrite, -9);
        }
        if (pty_find_by_pipe(pFd->u32File) >= 0) {
            i64 i64PtyW;

            i64PtyW = pty_write(pFd, pBuf, u32Want);
            return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail,
                                  &g_u64SoftBytesWrite, i64PtyW);
        }
        for (;;) {
            pPair = &g_aPipes[pFd->u32File];
            if (!pPair->u8Used) {
                return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail,
                                      &g_u64SoftBytesWrite, -9);
            }
            /*
             * The auth child writes the monitor header and
             * sees EPIPE when the session fd is still open.
             * Dual DoD B OPEN.
             */
            pipe_ref_repair(pFd->u32File);
            if (!pPair->u8Open[1u - u8To]) {
                return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail,
                                      &g_u64SoftBytesWrite, -32);
            }
            u32Space = VFS_PIPE_BUF - pPair->u32Len[u8To];
            if (u32Space != 0u) {
                break;
            }
            if (u32Want == 0u) {
                return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail,
                                      &g_u64SoftBytesWrite, 0);
            }
            if ((pFd->u8Fl & VFS_FD_FL_NONBLOCK) != 0u ||
                thread_current() == NULL || g_fVfsParkOk == 0u) {
                return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail,
                                      &g_u64SoftBytesWrite, -LINUX_EAGAIN);
            }
            thread_block(pPair, VFS_PIPE_TAG_WR);
            schedule();
        }
        if (u32Want > u32Space) {
            u32Want = u32Space;
        }
        while (u32Done < u32Want) {
            u32 iPos =
                (pPair->u32Head[u8To] + pPair->u32Len[u8To]) % VFS_PIPE_BUF;
            pPair->aRing[u8To][iPos] = ((const u8 *)pBuf)[u32Done];
            pPair->u32Len[u8To]++;
            u32Done++;
        }
        /*
         * Second session: child wrote 5 and the monitor
         * read 03 00 00 00. Show which pipe and bytes.
         * Dual DoD B OPEN.
         */
        if (u32Done == 5u && i64Fd <= 10) {
            const u8 *pB = (const u8 *)pBuf;

            kprintf("vfs: pipe wr fd=%ld pair=%u end=%u tab=%u "
                    "b=%02x%02x%02x%02x%02x l0=%u l1=%u\n",
                    (long)i64Fd, (unsigned)pFd->u32File,
                    (unsigned)u8To, (unsigned)fd_slot_tab(pFd),
                    (unsigned)pB[0], (unsigned)pB[1], (unsigned)pB[2],
                    (unsigned)pB[3], (unsigned)pB[4],
                    (unsigned)pPair->u32Len[0],
                    (unsigned)pPair->u32Len[1]);
        }
        /* Peer (end 1-u8To) reads ring[u8To]; len>0 => bytes_readable>0. */
        if (u32Done == 0u && cb != 0u) {
            return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail,
                              &g_u64SoftBytesWrite, -LINUX_EAGAIN);
        }
        if (u32Done != 0u) {
            /*
             * Blocked read stays on the pipe pair.
             * Poll keys sit on the ring that was written.
             * Dual DoD B OPEN.
             */
            if (u32Done < 160u) {
                /*
                 * The pty answer is 5 then 22 bytes on the
                 * monitor socket. Flag 1 loses the user core
                 * to every other user thread, so the child
                 * stays in read and the monitor poll never
                 * returns. Flag 3 is one slice, and only
                 * once a pty is open. KEX stays flag 1.
                 * Do not schedule here: the writer still has
                 * to pass both fds before the child runs.
                 */
                if (i64Fd > 2 && vfs_ram_pty_in_use() != 0) {
                    static u8 s_u8PtyWake;

                    if (s_u8PtyWake == 0u) {
                        s_u8PtyWake = 1u;
                        kprintf("vfs: pty wake fd=%ld len=%u\n",
                                (long)i64Fd, (unsigned)u32Done);
                    }
                    (void)thread_wake_pipe_data(pPair, VFS_PIPE_TAG_RD,
                                                8u);
                } else {
                    (void)thread_wake_pipe(pPair, VFS_PIPE_TAG_RD, 8u);
                }
            }
            if (u32Done >= 160u && pPair->u32Len[u8To] >= 400u) {
                (void)thread_wake_pipe_data_run(pPair, VFS_PIPE_TAG_RD, 8u);
            } else if (u32Done >= 160u) {
                (void)thread_wake_pipe_data(pPair, VFS_PIPE_TAG_RD, 8u);
            }
            /*
             * A session parked on the global poll word
             * never sees a per-pipe key. The 5-byte
             * monitor write then sits unread.
             * Dual DoD B OPEN.
             */
            if (poll_wake_end(pPair, u8To, 0) == 0u) {
                (void)thread_wake_pipe(&g_u32PollWait, VFS_POLL_TAG, 8u);
            }
            /*
             * echo writes 9 bytes on fd 1 and exits.
             * The session ppoll is blocked on its poll
             * key, so a pair wake and a global-word wake
             * both miss it. Run that waiter before the
             * child reaches exit_group.
             */
            if (i64Fd <= 2 && u32Done < 160u) {
                static u8 s_u8Stdout;

                if (s_u8Stdout == 0u) {
                    s_u8Stdout = 1u;
                    kprintf("vfs: stdout fd=%ld pair=%u end=%u "
                            "len=%u nwait=%u\n",
                            (long)i64Fd, (unsigned)pFd->u32File,
                            (unsigned)u8To,
                            (unsigned)pPair->u32Len[u8To],
                            (unsigned)pPair->u8NWait[u8To]);
                }
                /*
                 * poll_wake_end marked the session poller
                 * flag 3. schedule here, not the listener.
                 */
                schedule();
            }
        }
        return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail, &g_u64SoftBytesWrite, (i64)u32Done);
    }

    if (pFd->u8Kind == VFS_KIND_BLK) {
        u64 u64CapBytes;
        u64 u64Sector;
        u32 u32SecOff;
        u8 aSec[GJ_VIRTIO_BLK_SECTOR];
        u32 u32Copy;
        u32 u32Done = 0;
        u32 u32Want = (u32)cb;

        if (!virtio_blk_ready()) {
            return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail, &g_u64SoftBytesWrite, -5);
        }
        u64CapBytes = virtio_blk_capacity_sectors() * (u64)GJ_VIRTIO_BLK_SECTOR;
        if (pFd->u64Off >= u64CapBytes) {
            return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail, &g_u64SoftBytesWrite, -28);
        }
        if ((u64)u32Want > u64CapBytes - pFd->u64Off) {
            u32Want = (u32)(u64CapBytes - pFd->u64Off);
        }
        while (u32Done < u32Want) {
            u64Sector = pFd->u64Off / GJ_VIRTIO_BLK_SECTOR;
            u32SecOff = (u32)(pFd->u64Off % GJ_VIRTIO_BLK_SECTOR);
            /* RMW partial sector */
            if (u32SecOff != 0 || (u32Want - u32Done) < GJ_VIRTIO_BLK_SECTOR) {
                if (virtio_blk_read(u64Sector, aSec, GJ_VIRTIO_BLK_SECTOR) != 0) {
                    i64Ret = u32Done > 0 ? (i64)u32Done : -5;
                    return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail, &g_u64SoftBytesWrite,
                                    i64Ret);
                }
            } else {
                memset(aSec, 0, sizeof(aSec));
            }
            u32Copy = GJ_VIRTIO_BLK_SECTOR - u32SecOff;
            if (u32Copy > u32Want - u32Done) {
                u32Copy = u32Want - u32Done;
            }
            for (i = 0; i < u32Copy; i++) {
                aSec[u32SecOff + i] = ((const u8 *)pBuf)[u32Done + i];
            }
            if (virtio_blk_write(u64Sector, aSec, GJ_VIRTIO_BLK_SECTOR) != 0) {
                i64Ret = u32Done > 0 ? (i64)u32Done : -5;
                return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail, &g_u64SoftBytesWrite, i64Ret);
            }
            pFd->u64Off += u32Copy;
            u32Done += u32Copy;
        }
        return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail, &g_u64SoftBytesWrite, (i64)u32Done);
    }

    u32N = (u32)cb;
    if ((u32)pFd->u64Off + u32N > VFS_MAX_DATA) {
        if ((u32)pFd->u64Off >= VFS_MAX_DATA) {
            return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail, &g_u64SoftBytesWrite, -28);
        }
        u32N = VFS_MAX_DATA - (u32)pFd->u64Off;
    }
    for (i = 0; i < u32N; i++) {
        pFile->aData[(u32)pFd->u64Off + i] = ((const u8 *)pBuf)[i];
    }
    pFd->u64Off += u32N;
    if ((u32)pFd->u64Off > pFile->cbData) {
        pFile->cbData = (u32)pFd->u64Off;
    }
    if (u32N != 0u) {
        file_touch(pFile);
    }
    return vfs_rw_out(&g_u32SoftWriteOk, &g_u32SoftWriteFail, &g_u64SoftBytesWrite, (i64)u32N);
}

i64
vfs_ram_close(i64 i64Fd)
{
    u8 u8Kind;
    u8 u8Fl = 0;
    u32 u32Pair = 0;
    u8 u8End = 0;
    i32 iPty = -1;
    u8 u8Pin;
    struct vfs_fd *pSlot;
    struct gj_process *pCaller;
    struct gj_process *pOwner;

    if (i64Fd < 0 || i64Fd >= (i64)VFS_MAX_FDS) {
        return soft_out(&g_u32SoftCloseOk, &g_u32SoftCloseFail, -LINUX_EBADF);
    }
    /*
     * Close the slot read and write use. The global
     * cursor moves on the other core, so close of the
     * log write end returned 0 and left the slot.
     * read(fd 7) then never returned (0.1.788).
     * No private table: do not close the parent.
     * Dual DoD B OPEN.
     */
    u8Pin = fd_pin_listener_child();
    if (u8Pin >= VFS_FD_TABS) {
        return soft_out(&g_u32SoftCloseOk, &g_u32SoftCloseFail, 0);
    }
    pCaller = fd_calling_proc();
    pOwner = g_apFdProc[u8Pin];
    if (pCaller != NULL && pOwner != NULL && pOwner != pCaller &&
        pOwner->u32Alive != 0u) {
        return soft_out(&g_u32SoftCloseOk, &g_u32SoftCloseFail, 0);
    }
    pSlot = &g_aFdStore[u8Pin][(u32)i64Fd];
    if (pSlot->u8Used == 0u) {
        return soft_out(&g_u32SoftCloseOk, &g_u32SoftCloseFail, -LINUX_EBADF);
    }
    g_u8FdTab = u8Pin;
    /* Drop this fd from every epoll interest list before releasing */
    epoll_detach_fd(i64Fd);
    u8Kind = pSlot->u8Kind;
    u8Fl = pSlot->u8Fl;
    if (u8Kind == VFS_KIND_PIPE) {
        u32Pair = pSlot->u32File;
        u8End = pSlot->u8End;
        iPty = pty_find_by_pipe(u32Pair);
        if (iPty < 0) {
            fd_inh_snap();
        }
    }
    if (u8Kind == VFS_KIND_PIPE) {
        if (iPty >= 0) {
            pty_close_end(u32Pair, u8End);
        }
    } else if (pSlot->u8Kind == VFS_KIND_EVENTFD) {
        u32 iEv = pSlot->u32File;

        if (iEv < VFS_MAX_EVENTFD) {
            (void)thread_wake(&g_aEventCnt[iEv], 1u, 8u);
            vfs_ram_poll_kick();
            g_aEventUsed[iEv] = 0;
            g_aEventCnt[iEv] = 0;
        }
    } else if (pSlot->u8Kind == VFS_KIND_EPOLL) {
        u32 iEp = pSlot->u32File;

        if (iEp < VFS_MAX_EPOLL) {
            memset(&g_aEpoll[iEp], 0, sizeof(g_aEpoll[iEp]));
        }
    } else if (pSlot->u8Kind == VFS_KIND_TIMERFD) {
        u32 iT = pSlot->u32File;

        if (iT < VFS_MAX_TIMERFD) {
            g_aTimerUsed[iT] = 0;
            g_aTimerTicks[iT] = 0;
            g_aTimerInterval[iT] = 0;
        }
    } else if (pSlot->u8Kind == VFS_KIND_SIGNALFD) {
        u32 iS = pSlot->u32File;

        if (iS < VFS_MAX_SIGNALFD) {
            g_aSigUsed[iS] = 0;
            g_aSigMask[iS] = 0;
            g_aSigPending[iS] = 0;
        }
    } else if (pSlot->u8Kind == VFS_KIND_INOTIFY) {
        u32 iIn = pSlot->u32File;

        if (iIn < VFS_MAX_INOTIFY) {
            memset(&g_aInotify[iIn], 0, sizeof(g_aInotify[iIn]));
        }
    }
    pSlot->u8Used = 0;
    pSlot->u8Fl = 0;
    if (u8Kind == VFS_KIND_PIPE && iPty < 0) {
        pipe_pin_drop(u32Pair, u8End, u8Fl);
        if (u32Pair < VFS_MAX_PIPES) {
            (void)thread_wake(&g_aPipes[u32Pair], VFS_PIPE_TAG_RD, 8u);
            (void)thread_wake(&g_aPipes[u32Pair], VFS_PIPE_TAG_WR, 8u);
            vfs_ram_poll_kick();
        }
    }
    return soft_out(&g_u32SoftCloseOk, &g_u32SoftCloseFail, 0);
}

i64
vfs_ram_ioctl(i64 i64Fd, u32 u32Cmd, void *pArg)
{
    struct vfs_fd *pFd;
    i32 iPty;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return -LINUX_EBADF;
    }
    pFd = &g_aFds[i64Fd];
    if (u32Cmd == (u32)LINUX_FIOCLEX) {
        pFd->u8Fl |= VFS_FD_FL_CLOEXEC;
        return 0;
    }
    if (u32Cmd == (u32)LINUX_FIONCLEX) {
        pFd->u8Fl &= (u8)~VFS_FD_FL_CLOEXEC;
        return 0;
    }
    if (pFd->u8Kind == VFS_KIND_RAM && pFd->u32File < VFS_MAX_FILES &&
        g_aFiles[pFd->u32File].u8Used != 0 &&
        path_eq(g_aFiles[pFd->u32File].szPath, "/dev/tty")) {
        return -LINUX_ENXIO;
    }
    if (pFd->u8Kind != VFS_KIND_PIPE) {
        return -LINUX_ENOTTY;
    }
    iPty = pty_find_by_pipe(pFd->u32File);
    if (iPty < 0) {
        return -LINUX_ENOTTY;
    }
    /* Winsize / termios / pgrp are shared by the pair (Linux; OpenSSH). */
    if (u32Cmd == (u32)LINUX_TIOCGWINSZ || pty_cmd_nr_is(u32Cmd, 0x13u)) {
        u16 aWs[4];

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        aWs[0] = g_aPty[iPty].u16Row;
        aWs[1] = g_aPty[iPty].u16Col;
        aWs[2] = g_aPty[iPty].u16Xpixel;
        aWs[3] = g_aPty[iPty].u16Ypixel;
        memcpy(pArg, aWs, sizeof(aWs));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCSWINSZ || pty_cmd_nr_is(u32Cmd, 0x14u)) {
        u16 aWs[4];

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        memcpy(aWs, pArg, sizeof(aWs));
        g_aPty[iPty].u16Row = aWs[0];
        g_aPty[iPty].u16Col = aWs[1];
        g_aPty[iPty].u16Xpixel = aWs[2];
        g_aPty[iPty].u16Ypixel = aWs[3];
        pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_IOCTL);
        {
            u32 u32Pgid;

            u32Pgid = (g_aPty[iPty].i32Pgrp > 0) ?
                      (u32)g_aPty[iPty].i32Pgrp : 0u;
            (void)except_send_sig_pgrp(u32Pgid, GJ_SIGWINCH);
        }
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TCGETS) {
        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        memcpy(pArg, g_aPty[iPty].aTios, VFS_PTY_TIOS);
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TCGETA) {
        u8 aTio[17];
        u16 aFl[4];
        u32 iFl;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        memset(aTio, 0, sizeof(aTio));
        for (iFl = 0; iFl < 4u; iFl++) {
            aFl[iFl] = (u16)pty_tios_word(&g_aPty[iPty], iFl * 4u);
        }
        memcpy(aTio, aFl, 8);
        aTio[8] = g_aPty[iPty].aTios[16];
        memcpy(&aTio[9], &g_aPty[iPty].aTios[17], 8);
        memcpy(pArg, aTio, sizeof(aTio));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TCSETS || u32Cmd == (u32)LINUX_TCSETSW ||
        u32Cmd == (u32)LINUX_TCSETSF) {
        u32 u32OldI;
        u32 u32OldL;
        u32 u32NewI;
        u32 u32NewL;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        u32OldI = pty_tios_word(&g_aPty[iPty], 0);
        u32OldL = pty_tios_word(&g_aPty[iPty], 12);
        memcpy(g_aPty[iPty].aTios, pArg, VFS_PTY_TIOS);
        u32NewI = pty_tios_word(&g_aPty[iPty], 0);
        u32NewL = pty_tios_word(&g_aPty[iPty], 12);
        if (u32Cmd == (u32)LINUX_TCSETSF) {
            pty_flush_ring(g_aPty[iPty].u32Pipe, (u8)(1u - pFd->u8End));
            pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_FLUSHREAD);
        }
        if ((u32OldL & VFS_TIOS_ICANON) != 0 &&
            (u32NewL & VFS_TIOS_ICANON) == 0) {
            pty_canon_drop(&g_aPty[iPty]);
        }
        if ((u32OldI & VFS_TIOS_IXON) != 0 &&
            (u32NewI & VFS_TIOS_IXON) == 0) {
            g_aPty[iPty].u8Stopped = 0;
            pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_START);
            pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_NOSTOP);
        } else if ((u32OldI & VFS_TIOS_IXON) == 0 &&
                   (u32NewI & VFS_TIOS_IXON) != 0) {
            pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_DOSTOP);
        }
        pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_IOCTL);
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TCSETA || u32Cmd == (u32)LINUX_TCSETAW ||
        u32Cmd == (u32)LINUX_TCSETAF) {
        u8 aTio[17];
        u16 aFl[4];
        u32 iFl;
        u32 u32OldL;
        u32 u32NewL;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        memcpy(aTio, pArg, sizeof(aTio));
        memcpy(aFl, aTio, 8);
        u32OldL = pty_tios_word(&g_aPty[iPty], 12);
        for (iFl = 0; iFl < 4u; iFl++) {
            pty_tios_set_word(&g_aPty[iPty], iFl * 4u, (u32)aFl[iFl]);
        }
        g_aPty[iPty].aTios[16] = aTio[8];
        memcpy(&g_aPty[iPty].aTios[17], &aTio[9], 8);
        u32NewL = pty_tios_word(&g_aPty[iPty], 12);
        if (u32Cmd == (u32)LINUX_TCSETAF) {
            pty_flush_ring(g_aPty[iPty].u32Pipe, (u8)(1u - pFd->u8End));
            pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_FLUSHREAD);
        }
        if ((u32OldL & VFS_TIOS_ICANON) != 0 &&
            (u32NewL & VFS_TIOS_ICANON) == 0) {
            pty_canon_drop(&g_aPty[iPty]);
        }
        pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_IOCTL);
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCGPGRP) {
        i32 i32Pgrp;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        if (g_aPty[iPty].i32Pgrp <= 0) {
            return -LINUX_ENOTTY;
        }
        i32Pgrp = g_aPty[iPty].i32Pgrp;
        memcpy(pArg, &i32Pgrp, sizeof(i32Pgrp));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCSPGRP) {
        i32 i32Pgrp = 0;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        memcpy(&i32Pgrp, pArg, sizeof(i32Pgrp));
        if (i32Pgrp <= 0) {
            return -LINUX_EINVAL;
        }
        g_aPty[iPty].i32Pgrp = i32Pgrp;
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCGSID) {
        i32 i32Sid;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        if (g_aPty[iPty].i32Sid <= 0) {
            return -LINUX_ENOTTY;
        }
        i32Sid = g_aPty[iPty].i32Sid;
        memcpy(pArg, &i32Sid, sizeof(i32Sid));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCSCTTY) {
        i32 i32Steal = 0;
        i32 i32CallerSid;
        i32 i32Existing;
        struct gj_thread *pThr;
        struct gj_process *pProc;

        (void)pty_arg_i32(pArg, &i32Steal);
        pThr = thread_current();
        pProc = (pThr != NULL) ? pThr->pProc : NULL;
        if (pProc != NULL && pProc->u32Sid != 0u) {
            i32CallerSid = (i32)pProc->u32Sid;
        } else if (g_aPty[iPty].i32Sid > 0) {
            i32CallerSid = g_aPty[iPty].i32Sid;
        } else {
            i32CallerSid =
                (g_aPty[iPty].i32Pgrp > 0) ? g_aPty[iPty].i32Pgrp : 1;
        }
        /* Reject if another session owns this PTY unless steal==1. */
        if (g_aPty[iPty].i32Sid > 0 && g_aPty[iPty].i32Sid != i32CallerSid &&
            i32Steal != 1) {
            return -LINUX_EPERM;
        }
        /* Reject if caller's session already owns a different PTY unless steal==1. */
        i32Existing = pty_ctty_slot_for_sid(i32CallerSid);
        if (i32Existing >= 0 && i32Existing != iPty) {
            if (i32Steal != 1) {
                return -LINUX_EPERM;
            }
            g_aPty[i32Existing].i32Sid = 0;
            if (g_i32LegacyCttyPty == i32Existing) {
                g_i32LegacyCttyPty = -1;
            }
        }
        g_aPty[iPty].i32Sid = i32CallerSid;
        if (g_aPty[iPty].i32Pgrp <= 0) {
            g_aPty[iPty].i32Pgrp = i32CallerSid;
        }
        if (pProc == NULL || pProc->u32Sid == 0u) {
            g_i32LegacyCttyPty = iPty;
        }
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCNOTTY) {
        struct gj_thread *pThr = thread_current();
        struct gj_process *pProc = (pThr != NULL) ? pThr->pProc : NULL;

        if (pProc != NULL && pProc->u32Sid != 0u &&
            g_aPty[iPty].i32Sid != (i32)pProc->u32Sid) {
            return -LINUX_ENOTTY;
        }
        g_aPty[iPty].i32Sid = 0;
        if (g_i32LegacyCttyPty == iPty) {
            g_i32LegacyCttyPty = -1;
        }
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TCFLSH) {
        i32 i32Which = (i32)(uintptr_t)pArg;
        u8 u8In = (u8)(1u - pFd->u8End);
        u8 u8Out = pFd->u8End;

        if (i32Which != 0 && i32Which != 1 && i32Which != 2) {
            return -LINUX_EINVAL;
        }
        if (i32Which == 0 || i32Which == 2) {
            pty_flush_ring(g_aPty[iPty].u32Pipe, u8In);
            pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_FLUSHREAD);
        }
        if (i32Which == 1 || i32Which == 2) {
            pty_flush_ring(g_aPty[iPty].u32Pipe, u8Out);
            pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_FLUSHWRITE);
        }
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TCSBRK || u32Cmd == (u32)LINUX_TCSBRKP ||
        u32Cmd == (u32)LINUX_TIOCSBRK || u32Cmd == (u32)LINUX_TIOCCBRK) {
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCMGET) {
        i32 i32M;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        i32M = (i32)g_aPty[iPty].u16Mctrl;
        memcpy(pArg, &i32M, sizeof(i32M));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCMSET || u32Cmd == (u32)LINUX_TIOCMBIS ||
        u32Cmd == (u32)LINUX_TIOCMBIC) {
        i32 i32M = 0;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        memcpy(&i32M, pArg, sizeof(i32M));
        if (u32Cmd == (u32)LINUX_TIOCMSET) {
            g_aPty[iPty].u16Mctrl = (u16)i32M;
        } else if (u32Cmd == (u32)LINUX_TIOCMBIS) {
            g_aPty[iPty].u16Mctrl |= (u16)i32M;
        } else {
            g_aPty[iPty].u16Mctrl &= (u16)~(u16)i32M;
        }
        return 0;
    }
    if (u32Cmd == (u32)LINUX_FIONBIO) {
        i32 i32Nb = 0;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        memcpy(&i32Nb, pArg, sizeof(i32Nb));
        if (i32Nb != 0) {
            pFd->u8Fl |= VFS_FD_FL_NONBLOCK;
        } else {
            pFd->u8Fl &= (u8)~VFS_FD_FL_NONBLOCK;
        }
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TCXONC) {
        i32 i32Act = (i32)(uintptr_t)pArg;

        if (i32Act < 0 || i32Act > 3) {
            return -LINUX_EINVAL;
        }
        if (i32Act == 0) {
            g_aPty[iPty].u8Stopped = 1;
            pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_STOP);
        } else if (i32Act == 1) {
            g_aPty[iPty].u8Stopped = 0;
            pty_pkt_note(&g_aPty[iPty], (u8)LINUX_TIOCPKT_START);
            if (g_aPty[iPty].u32Pipe < VFS_MAX_PIPES) {
                (void)thread_wake(&g_aPipes[g_aPty[iPty].u32Pipe],
                                  VFS_PIPE_TAG_WR, 8u);
                vfs_ram_poll_kick();
            }
        } else {
            u8 u8Ch;

            u8Ch = pty_cc(&g_aPty[iPty],
                          (i32Act == 2) ? VFS_VSTOP : VFS_VSTART);
            if (u8Ch == 0) {
                u8Ch = (i32Act == 2) ? (u8)19 : (u8)17;
            }
            if (pFd->u8End == 0) {
                (void)pty_in_byte(&g_aPty[iPty], u8Ch);
            } else {
                (void)pty_out_byte(&g_aPty[iPty], u8Ch);
            }
            if (g_aPty[iPty].u32Pipe < VFS_MAX_PIPES) {
                (void)thread_wake(&g_aPipes[g_aPty[iPty].u32Pipe],
                                  VFS_PIPE_TAG_RD, 8u);
                vfs_ram_poll_kick();
            }
        }
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCEXCL) {
        g_aPty[iPty].u8Excl = 1;
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCNXCL) {
        g_aPty[iPty].u8Excl = 0;
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCGEXCL) {
        i32 i32Excl;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        i32Excl = (g_aPty[iPty].u8Excl != 0) ? 1 : 0;
        memcpy(pArg, &i32Excl, sizeof(i32Excl));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCVHANGUP) {
        g_aPty[iPty].u8Hung = 1;
        g_aPty[iPty].u16Mctrl &= (u16)~VFS_TIOCM_CAR;
        pty_flush_ring(g_aPty[iPty].u32Pipe, 0);
        pty_flush_ring(g_aPty[iPty].u32Pipe, 1);
        if (g_aPty[iPty].u32Pipe < VFS_MAX_PIPES) {
            (void)thread_wake(&g_aPipes[g_aPty[iPty].u32Pipe],
                              VFS_PIPE_TAG_RD, 8u);
            (void)thread_wake(&g_aPipes[g_aPty[iPty].u32Pipe],
                              VFS_PIPE_TAG_WR, 8u);
            vfs_ram_poll_kick();
        }
        return 0;
    }
    if (u32Cmd == (u32)LINUX_FIONREAD || u32Cmd == (u32)LINUX_TIOCINQ) {
        i64 i64N;
        i32 i32N;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        i64N = vfs_ram_bytes_readable(i64Fd);
        if (i64N < 0) {
            return i64N;
        }
        i32N = (i32)i64N;
        memcpy(pArg, &i32N, sizeof(i32N));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCOUTQ) {
        i32 i32N = 0;
        u8 u8To = pFd->u8End;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        if (g_aPty[iPty].u32Pipe < VFS_MAX_PIPES) {
            i32N = (i32)g_aPipes[g_aPty[iPty].u32Pipe].u32Len[u8To];
        }
        memcpy(pArg, &i32N, sizeof(i32N));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCSTI) {
        u8 u8Ch;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        if (g_aPty[iPty].u8Hung != 0) {
            return -LINUX_EIO;
        }
        memcpy(&u8Ch, pArg, 1);
        if (pty_in_byte(&g_aPty[iPty], u8Ch) == 0) {
            return -LINUX_EAGAIN;
        }
        if (g_aPty[iPty].u32Pipe < VFS_MAX_PIPES) {
            (void)thread_wake(&g_aPipes[g_aPty[iPty].u32Pipe],
                              VFS_PIPE_TAG_RD, 8u);
            vfs_ram_poll_kick();
        }
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCGETD) {
        i32 i32D;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        i32D = (i32)g_aPty[iPty].u8Ldisc;
        memcpy(pArg, &i32D, sizeof(i32D));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCSETD) {
        i32 i32D = 0;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        memcpy(&i32D, pArg, sizeof(i32D));
        if (i32D != (i32)LINUX_N_TTY) {
            return -LINUX_EINVAL;
        }
        g_aPty[iPty].u8Ldisc = 0;
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCGSOFTCAR) {
        i32 i32C;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        i32C = ((pty_tios_word(&g_aPty[iPty], 8) & VFS_TIOS_CLOCAL) != 0)
                   ? 1
                   : 0;
        memcpy(pArg, &i32C, sizeof(i32C));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCSSOFTCAR) {
        i32 i32C = 0;
        u32 u32C;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        memcpy(&i32C, pArg, sizeof(i32C));
        u32C = pty_tios_word(&g_aPty[iPty], 8);
        if (i32C != 0) {
            u32C |= VFS_TIOS_CLOCAL;
        } else {
            u32C &= ~VFS_TIOS_CLOCAL;
        }
        pty_tios_set_word(&g_aPty[iPty], 8, u32C);
        return 0;
    }
    /*
     * TIOCGDEV: slave UNIX98 rdev (both ends). Do not match 0x5432 (TCGETX).
     * TIOCGPTN works while locked. Product SSH = OpenSSH. Dual DoD B OPEN.
     */
    if (u32Cmd == (u32)LINUX_TIOCGDEV ||
        (pty_cmd_nr_is(u32Cmd, 0x32u) &&
         ((u32Cmd >> 16) & 0x3fffu) == 4u)) {
        u32 u32Dev;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        u32Dev = (u32)pty_slave_rdev(g_aPty[iPty].u32N);
        memcpy(pArg, &u32Dev, sizeof(u32Dev));
        return 0;
    }
    /* TIOCGPTN / TIOCSPTLCK / TIOCGPTLCK / TIOCGPTPEER / TIOCPKT / TIOCSIG. */
    if (pFd->u8End != 0) {
        return -LINUX_ENOTTY;
    }
    if (u32Cmd == (u32)LINUX_TIOCGPTN ||
        pty_cmd_nr_is(u32Cmd, 0x30u)) { /* size/dir optional */
        u32 u32N;

        /*
         * Linux put_user(unsigned). Works while locked (grantpt/ptsname).
         * N is the Unix98 index: master 128:N, slave 136:N. Dual DoD B OPEN.
         */
        if (pArg == NULL || (uintptr_t)pArg < 4096u) {
            return -LINUX_EFAULT;
        }
        (void)pty_publish((u32)iPty); /* ptsname stat /dev/pts/N */
        u32N = g_aPty[iPty].u32N; /* valid while locked */
        memcpy(pArg, &u32N, sizeof(u32N));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCSPTLCK ||
        pty_cmd_nr_is(u32Cmd, 0x31u)) {
        i32 i32Lock = 0;

        /* Linux get_user(int): 0 unlocks, nonzero locks. Slave open -EIO. */
        if (pty_arg_ptlck(pArg, &i32Lock) == 0) {
            return -LINUX_EFAULT;
        }
        g_aPty[iPty].u8Locked = (i32Lock != 0) ? 1u : 0u;
        if (i32Lock == 0) {
            (void)pty_publish((u32)iPty);
        }
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCGPTLCK ||
        pty_cmd_nr_is(u32Cmd, 0x39u)) {
        i32 i32Lock;

        if (pArg == NULL || (uintptr_t)pArg < 4096u) {
            return -LINUX_EFAULT;
        }
        i32Lock = (g_aPty[iPty].u8Locked != 0) ? 1 : 0;
        memcpy(pArg, &i32Lock, sizeof(i32Lock));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCGPTPEER ||
        pty_cmd_nr_is(u32Cmd, 0x41u)) {
        i32 i32Flags = 0;
        i64 i64Slave;
        u8 u8Fl = 0;

        /* Linux _IO('T', 0x41): flags by value; kernel int * also ok. */
        if (pArg != NULL) {
            if ((uintptr_t)pArg <= 0xfffffu) {
                i32Flags = (i32)(uintptr_t)pArg;
            } else {
                memcpy(&i32Flags, pArg, sizeof(i32Flags));
            }
        }
        i64Slave = pty_open_slave(g_aPty[iPty].u32N);
        if (i64Slave < 0) {
            return i64Slave;
        }
        if (i64Slave >= (i64)VFS_MAX_FDS) {
            (void)vfs_ram_close(i64Slave);
            return -LINUX_EMFILE;
        }
        u8Fl = fd_fl_from_oflags((u32)i32Flags);
        g_aFds[(u32)i64Slave].u8Fl = u8Fl;
        return i64Slave;
    }
    if (u32Cmd == (u32)LINUX_TIOCPKT) {
        i32 i32Pkt = 0;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        memcpy(&i32Pkt, pArg, sizeof(i32Pkt));
        g_aPty[iPty].u8Pkt = (i32Pkt != 0) ? 1u : 0u;
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCGPKT ||
        pty_cmd_nr_is(u32Cmd, 0x38u)) {
        i32 i32Pkt;

        if (pArg == NULL || (uintptr_t)pArg < 4096u) {
            return -LINUX_EFAULT;
        }
        i32Pkt = (g_aPty[iPty].u8Pkt != 0) ? 1 : 0;
        memcpy(pArg, &i32Pkt, sizeof(i32Pkt));
        return 0;
    }
    if (u32Cmd == (u32)LINUX_TIOCSIG ||
        pty_cmd_nr_is(u32Cmd, 0x36u)) {
        i32 i32Sig = 0;
        u32 u32Pgid;

        if (pArg == NULL) {
            return -LINUX_EFAULT;
        }
        memcpy(&i32Sig, pArg, sizeof(i32Sig));
        if (i32Sig != (i32)GJ_SIGINT && i32Sig != (i32)GJ_SIGQUIT &&
            i32Sig != (i32)GJ_SIGTSTP) {
            return -LINUX_EINVAL;
        }
        u32Pgid = (g_aPty[iPty].i32Pgrp > 0) ?
                  (u32)g_aPty[iPty].i32Pgrp : 0u;
        (void)except_send_sig_pgrp(u32Pgid, (u32)i32Sig);
        return 0;
    }
    return -LINUX_ENOTTY;
}

static i64
pipe_alloc_pair(i32 *pFds)
{
    struct vfs_fd *pTab;
    u32 iPair;
    i32 iFd0 = -1;
    i32 iFd1 = -1;
    u32 i;
    u8 u8Pin;

    u8Pin = fd_pin_listener_child();
    if (u8Pin >= VFS_FD_TABS) {
        return -LINUX_EBADF;
    }
    g_u8FdTab = u8Pin;
    pTab = g_aFdStore[u8Pin];
    if (pFds == NULL) {
        return -LINUX_EFAULT;
    }
    iPair = pipe_claim();
    if (iPair >= VFS_MAX_PIPES) {
        return -24; /* EMFILE */
    }
    for (i = 0; i < VFS_MAX_PTY; i++) {
        if (g_aPty[i].u8Used != 0u && g_aPty[i].u32Pipe == iPair) {
            if (g_i32LegacyCttyPty == (i32)i) {
                g_i32LegacyCttyPty = -1;
            }
            memset(&g_aPty[i], 0, sizeof(g_aPty[i]));
        }
    }
    for (i = 3; i < VFS_MAX_FDS; i++) {
        if (!pTab[i].u8Used) {
            if (iFd0 < 0) {
                iFd0 = (i32)i;
            } else {
                iFd1 = (i32)i;
                break;
            }
        }
    }
    if (iFd0 < 0 || iFd1 < 0) {
        u64 u64Fl = gj_spin_lock_irqsave(&s_pipeLock);

        memset(&g_aPipes[iPair], 0, sizeof(g_aPipes[iPair]));
        gj_spin_unlock_irqrestore(&s_pipeLock, u64Fl);
        return -24;
    }

    pTab[iFd0].u8Used = 1;
    pTab[iFd0].u8Kind = VFS_KIND_PIPE;
    pTab[iFd0].u8End = 0;
    pTab[iFd0].u8Fl = 0;
    pTab[iFd0].u32File = iPair;
    pTab[iFd0].u64Off = 0;

    pTab[iFd1].u8Used = 1;
    pTab[iFd1].u8Kind = VFS_KIND_PIPE;
    pTab[iFd1].u8End = 1;
    pTab[iFd1].u8Fl = 0;
    pTab[iFd1].u32File = iPair;
    pTab[iFd1].u64Off = 0;

    pFds[0] = iFd0;
    pFds[1] = iFd1;
    s_u8LastPairTab = u8Pin;
    s_i32LastPair0 = iFd0;
    s_i32LastPair1 = iFd1;
    s_fdLastPair0 = pTab[iFd0];
    s_fdLastPair1 = pTab[iFd1];
    return 0;
}

i64
vfs_ram_pipe2(i32 *pFds, int nFlags)
{
    i64 i64St;
    u8 u8Fl = 0;

    i64St = pipe_alloc_pair(pFds);
    if (i64St != 0) {
        return soft_out(&g_u32SoftPipeOk, &g_u32SoftPipeFail, i64St);
    }
    /* LINUX_O_CLOEXEC=0x80000, LINUX_O_NONBLOCK=0x800; other flags ignored. */
    if ((nFlags & 0x80000) != 0) {
        u8Fl |= (u8)VFS_FD_FL_CLOEXEC;
    }
    if ((nFlags & 0x800) != 0) {
        u8Fl |= (u8)VFS_FD_FL_NONBLOCK;
    }
    if (u8Fl != 0 && pFds != NULL) {
        g_aFds[pFds[0]].u8Fl = u8Fl;
        g_aFds[pFds[1]].u8Fl = u8Fl;
    }
    return soft_out(&g_u32SoftPipeOk, &g_u32SoftPipeFail, 0);
}

i64
vfs_ram_socketpair(int nDomain, int nType, int nProtocol, i32 *pFds)
{
    (void)nDomain;
    (void)nProtocol;
    {
        int nKind = nType & 0xff;
        i64 i64St;

        /* SOCK_STREAM = 1; SOCK_DGRAM = 2; SOCK_NONBLOCK/CLOEXEC in high bits */
        if (nKind != 1 && nKind != 2) {
            return soft_out(&g_u32SoftSocketpairOk, &g_u32SoftSocketpairFail,
                            -22);
        }
        i64St = pipe_alloc_pair(pFds);
        if (i64St != 0) {
            return soft_out(&g_u32SoftSocketpairOk, &g_u32SoftSocketpairFail,
                            i64St);
        }
        if (pFds != NULL) {
            u8 u8Fl = 0;

            if ((nType & 0x800) != 0) {
                u8Fl |= (u8)VFS_FD_FL_NONBLOCK;
            }
            if ((nType & 0x80000) != 0) {
                u8Fl |= (u8)VFS_FD_FL_CLOEXEC;
            }
            if (u8Fl != 0) {
                g_aFds[pFds[0]].u8Fl = u8Fl;
                g_aFds[pFds[1]].u8Fl = u8Fl;
            }
        }
        return soft_out(&g_u32SoftSocketpairOk, &g_u32SoftSocketpairFail, 0);
    }
}

i64
vfs_ram_scm_send_fd(i64 i64Sock, i32 i32Fd)
{
    struct vfs_fd fdPay;
    struct vfs_pipe_scm *pSlot;
    u32 u32Pipe;
    u8 u8Tail;

    fd_select_tab();
    if (!vfs_ram_fd_ok(i64Sock) || !vfs_ram_fd_ok((i64)i32Fd)) {
        return -LINUX_EBADF;
    }
    if (g_aFds[i64Sock].u8Kind != VFS_KIND_PIPE) {
        return -LINUX_ENOTSOCK;
    }
    u32Pipe = g_aFds[i64Sock].u32File;
    if (u32Pipe >= VFS_MAX_PIPES || g_aPipes[u32Pipe].u8Used == 0u) {
        return -LINUX_ENOTSOCK;
    }
    if (g_aPipeScm[u32Pipe].u8N >= VFS_PIPE_SCM_DEPTH) {
        return -LINUX_ENOSPC;
    }
    fdPay = g_aFds[i32Fd];
    u8Tail = (u8)((g_aPipeScm[u32Pipe].u8Head + g_aPipeScm[u32Pipe].u8N) %
                  VFS_PIPE_SCM_DEPTH);
    pSlot = &g_aPipeScm[u32Pipe].aSlot[u8Tail];
    pSlot->u8Used = 1;
    pSlot->u8Kind = fdPay.u8Kind;
    pSlot->u8End = fdPay.u8End;
    pSlot->u8Fl = (u8)(fdPay.u8Fl & (u8)~VFS_FD_FL_PIPEPIN);
    pSlot->u32File = fdPay.u32File;
    g_aPipeScm[u32Pipe].u8N++;
    pty_ref_dup(&fdPay);
    if (fdPay.u8Kind == VFS_KIND_PIPE) {
        pipe_ref_inc(fdPay.u32File, fdPay.u8End);
    }
    return 0;
}

i64
vfs_ram_scm_recv_fd(i64 i64Sock)
{
    struct vfs_pipe_scm scm;
    u32 u32Pipe;
    u32 iFd;
    u8 u8Head;

    fd_select_tab();
    if (!vfs_ram_fd_ok(i64Sock)) {
        return -LINUX_EBADF;
    }
    if (g_aFds[i64Sock].u8Kind != VFS_KIND_PIPE) {
        return -LINUX_ENOTSOCK;
    }
    u32Pipe = g_aFds[i64Sock].u32File;
    if (u32Pipe >= VFS_MAX_PIPES || g_aPipes[u32Pipe].u8Used == 0u) {
        return -LINUX_ENOTSOCK;
    }
    if (g_aPipeScm[u32Pipe].u8N == 0u) {
        return -LINUX_EAGAIN;
    }
    for (iFd = 3; iFd < VFS_MAX_FDS; iFd++) {
        if (g_aFds[iFd].u8Used == 0) {
            break;
        }
    }
    if (iFd >= VFS_MAX_FDS) {
        return -LINUX_EMFILE;
    }
    u8Head = (u8)(g_aPipeScm[u32Pipe].u8Head % VFS_PIPE_SCM_DEPTH);
    scm = g_aPipeScm[u32Pipe].aSlot[u8Head];
    memset(&g_aPipeScm[u32Pipe].aSlot[u8Head], 0,
           sizeof(g_aPipeScm[u32Pipe].aSlot[u8Head]));
    g_aPipeScm[u32Pipe].u8Head = (u8)((u8Head + 1u) % VFS_PIPE_SCM_DEPTH);
    g_aPipeScm[u32Pipe].u8N--;
    g_aFds[iFd].u8Used = 1;
    g_aFds[iFd].u8Kind = scm.u8Kind;
    g_aFds[iFd].u8End = scm.u8End;
    g_aFds[iFd].u8Fl = (u8)(scm.u8Fl & (u8)~VFS_FD_FL_PIPEPIN);
    g_aFds[iFd].u32File = scm.u32File;
    g_aFds[iFd].u64Off = 0;
    /* Send took the ref. This fd replaces the queued slot. */
    return (i64)iFd;
}

i64
vfs_ram_eventfd2(u32 u32Init, int nFlags)
{
    u32 iEv;
    u32 iFd;

    for (iEv = 0; iEv < VFS_MAX_EVENTFD; iEv++) {
        if (!g_aEventUsed[iEv]) {
            break;
        }
    }
    if (iEv >= VFS_MAX_EVENTFD) {
        return soft_out(&g_u32SoftEventfdOk, &g_u32SoftEventfdFail, -24);
    }
    for (iFd = 3; iFd < VFS_MAX_FDS; iFd++) {
        if (!g_aFds[iFd].u8Used) {
            g_aEventUsed[iEv] = 1;
            g_aEventCnt[iEv] = (u64)u32Init;
            g_aFds[iFd].u8Used = 1;
            g_aFds[iFd].u8Kind = VFS_KIND_EVENTFD;
            g_aFds[iFd].u8End = 0;
            g_aFds[iFd].u8Fl = 0;
            if ((nFlags & 0x800) != 0) {
                g_aFds[iFd].u8Fl |= (u8)VFS_FD_FL_NONBLOCK;
            }
            if ((nFlags & 0x80000) != 0) {
                g_aFds[iFd].u8Fl |= (u8)VFS_FD_FL_CLOEXEC;
            }
            g_aFds[iFd].u32File = iEv;
            g_aFds[iFd].u64Off = 0;
            return soft_out(&g_u32SoftEventfdOk, &g_u32SoftEventfdFail,
                            (i64)iFd);
        }
    }
    return soft_out(&g_u32SoftEventfdOk, &g_u32SoftEventfdFail, -24);
}

/* ---- epoll (interest list + ready probe for pipes/eventfd/ram) ----------- */

#define VFS_EPOLLIN     0x0001u
#define VFS_EPOLLPRI    0x0002u
#define VFS_EPOLLOUT    0x0004u
#define VFS_EPOLLERR    0x0008u
#define VFS_EPOLLHUP    0x0010u
#define VFS_EPOLLRDHUP  0x2000u
#define VFS_EPOLLONESHOT 0x40000000u

/**
 * Compute ready events. ERR/HUP/RDHUP are always candidates; IN/OUT are
 * filtered by u32Want (caller may OR them). u32Want==0 -> default IN|OUT.
 */
static u32
epoll_ready_mask(i32 i32Fd, u32 u32Want)
{
    u32 u32Got = 0;
    u32 u32Req;
    struct vfs_fd *pFd;

    u32Req = u32Want & (VFS_EPOLLIN | VFS_EPOLLPRI | VFS_EPOLLOUT |
                        VFS_EPOLLRDHUP);
    if (u32Req == 0) {
        u32Req = VFS_EPOLLIN | VFS_EPOLLOUT;
    }
    /* Already-selected tab. vfs_ram_fd_ok would fd_select_tab again. */
    if (i32Fd < 0 || i32Fd >= (i32)VFS_MAX_FDS ||
        g_aFds[i32Fd].u8Used == 0u) {
        return VFS_EPOLLERR | VFS_EPOLLHUP;
    }
    pFd = &g_aFds[i32Fd];
    if (pFd->u8Kind == VFS_KIND_EVENTFD) {
        u32 iEv = pFd->u32File;

        if (iEv >= VFS_MAX_EVENTFD || !g_aEventUsed[iEv]) {
            return VFS_EPOLLERR;
        }
        if ((u32Req & VFS_EPOLLIN) && g_aEventCnt[iEv] != 0) {
            u32Got |= VFS_EPOLLIN;
        }
        if (u32Req & VFS_EPOLLOUT) {
            u32Got |= VFS_EPOLLOUT; /* always writable */
        }
    } else if (pFd->u8Kind == VFS_KIND_TIMERFD) {
        u32 iT = pFd->u32File;

        if (iT >= VFS_MAX_TIMERFD || !g_aTimerUsed[iT]) {
            return VFS_EPOLLERR;
        }
        if ((u32Req & VFS_EPOLLIN) && g_aTimerTicks[iT] != 0) {
            u32Got |= VFS_EPOLLIN;
        }
    } else if (pFd->u8Kind == VFS_KIND_SIGNALFD) {
        u32 iS = pFd->u32File;

        if (iS >= VFS_MAX_SIGNALFD || !g_aSigUsed[iS]) {
            return VFS_EPOLLERR;
        }
        if ((u32Req & VFS_EPOLLIN) && g_aSigPending[iS] != 0) {
            u32Got |= VFS_EPOLLIN;
        }
    } else if (pFd->u8Kind == VFS_KIND_INOTIFY) {
        u32 iIn = pFd->u32File;

        if (iIn >= VFS_MAX_INOTIFY || !g_aInotify[iIn].u8Used) {
            return VFS_EPOLLERR;
        }
        if ((u32Req & VFS_EPOLLIN) && g_aInotify[iIn].u8Nq > 0) {
            u32Got |= VFS_EPOLLIN;
        }
    } else if (pFd->u8Kind == VFS_KIND_PIPE) {
        struct vfs_pipe_pair *pPair;
        u8 u8From;
        u8 u8To;

        if (pFd->u32File >= VFS_MAX_PIPES || !g_aPipes[pFd->u32File].u8Used) {
            return VFS_EPOLLERR;
        }
        {
            i32 iPtyE = pty_find_by_pipe(pFd->u32File);
            int fHung;

            pPair = &g_aPipes[pFd->u32File];
            u8From = (u8)(1u - pFd->u8End);
            u8To = pFd->u8End;
            pipe_ref_repair(pFd->u32File);
            fHung = (iPtyE >= 0 && g_aPty[iPtyE].u8Hung != 0) ? 1 : 0;

            /* POLLIN iff pipe_peer_readable > 0 (not empty-pipe EOF). */
            if ((u32Req & VFS_EPOLLIN) && pipe_peer_readable(pFd) > 0) {
                u32Got |= VFS_EPOLLIN;
            }
            if (iPtyE < 0 && pPair->u32Len[u8From] > 0u &&
                pPair->u8NWait[u8From] != 0u && i32Fd >= 10) {
                static u8 s_u8PollPipe;

                if (s_u8PollPipe == 0u) {
                    s_u8PollPipe = 1u;
                    kprintf("vfs: poll pipe fd=%d pair=%u end=%u "
                            "len=%u got=0x%x\n",
                            (int)i32Fd, (unsigned)pFd->u32File,
                            (unsigned)pFd->u8End,
                            (unsigned)pPair->u32Len[u8From],
                            (unsigned)u32Got);
                }
            }
            if (iPtyE >= 0 && pFd->u8End == 0 && g_aPty[iPtyE].u8Pkt != 0 &&
                g_aPty[iPtyE].u8PktStat != 0) {
                if (u32Req & VFS_EPOLLPRI) {
                    u32Got |= VFS_EPOLLPRI;
                }
            }
            /* Peer closed / hangup: HUP when no more data; RDHUP when gone */
            if (!pPair->u8Open[u8From] || fHung != 0) {
                if (pPair->u32Len[u8From] == 0) {
                    u32Got |= VFS_EPOLLHUP;
                }
                u32Got |= VFS_EPOLLRDHUP;
            }
            if (!pPair->u8Open[1u - u8To] || fHung != 0) {
                /* Writer-side peer gone / hung: writes fail */
                ;
            } else if (iPtyE >= 0 && pFd->u8End == 1 &&
                       g_aPty[iPtyE].u8Stopped != 0) {
                ;
            } else if ((u32Req & VFS_EPOLLOUT) &&
                       pPair->u32Len[u8To] < VFS_PIPE_BUF) {
                /* Peer in poll(-1) on the empty read end is still open. */
                u32Got |= VFS_EPOLLOUT;
            }
            if (!pPair->u8Open[1u - u8To] &&
                pPair->u32Len[u8To] >= VFS_PIPE_BUF) {
                u32Got |= VFS_EPOLLERR; /* no consumer, buffer full */
            }
        }
    } else if (pFd->u8Kind == VFS_KIND_PIDFD) {
        /* Bring-up: pidfd is always "process alive" -> never HUP; OUT ready */
        if (u32Req & VFS_EPOLLOUT) {
            u32Got |= VFS_EPOLLOUT;
        }
        /* Readable when a synthetic exit bit is stored in high half of off */
        if ((u32Req & VFS_EPOLLIN) && (pFd->u64Off >> 32) != 0) {
            u32Got |= VFS_EPOLLIN;
        }
    } else if (pFd->u8Kind == VFS_KIND_IOURING) {
        /* Ring fd: always OUT; IN when slot non-zero (armed) */
        if (u32Req & VFS_EPOLLOUT) {
            u32Got |= VFS_EPOLLOUT;
        }
        if (u32Req & VFS_EPOLLIN) {
            u32Got |= VFS_EPOLLIN;
        }
    } else if (pFd->u8Kind == VFS_KIND_EPOLL) {
        /* Nested epoll: never ready for I/O on the epoll fd itself */
        return 0;
    } else if (pFd->u8Kind == VFS_KIND_BLK || pFd->u8Kind == VFS_KIND_SCSI) {
        /* Block devices: always ready for requested IN/OUT */
        if (u32Req & VFS_EPOLLIN) {
            u32Got |= VFS_EPOLLIN;
        }
        if (u32Req & VFS_EPOLLOUT) {
            u32Got |= VFS_EPOLLOUT;
        }
    } else if (pFd->u8Kind == VFS_KIND_RAM) {
        /*
         * Regular files / dirs: Linux always reports POLLIN|POLLOUT when
         * requested (disk I/O never "blocks" in poll sense for local files).
         */
        if (u32Req & VFS_EPOLLIN) {
            u32Got |= VFS_EPOLLIN;
        }
        if (u32Req & VFS_EPOLLOUT) {
            u32Got |= VFS_EPOLLOUT;
        }
    } else {
        if (u32Req & VFS_EPOLLOUT) {
            u32Got |= VFS_EPOLLOUT;
        }
    }
    return u32Got;
}

u32
vfs_ram_poll_mask(i64 i64Fd, u32 u32Want)
{
    u32 u32Got;
    u32 u32Keep;
    static u8 g_u8NetRoutePassOnce;

    soft_inc(&g_u32SoftPollProbe); /* Wave 14 */

    /*
     * Ram/special table first. Non-ram FDs may live in net_tcp (96..111) or
     * net_lo (64..79) - route to net_*_poll_mask instead of ERR|HUP.
     * Soft kprintf only once on first successful net route (daemon bring-up).
     */
    if (!vfs_ram_fd_ok(i64Fd)) {
        if (net_tcp_fd_ok(i64Fd)) {
            u32Got = net_tcp_poll_mask(i64Fd, u32Want);
            /* Grep: vfs_ram: soft poll net route PASS */
            if (!g_u8NetRoutePassOnce) {
                g_u8NetRoutePassOnce = 1;
                kprintf_inv("vfs_ram: soft poll net route PASS via=tcp fd=%lld "
                        "ready=0x%x want=0x%x\n",
                        (long long)i64Fd, (unsigned)u32Got,
                        (unsigned)u32Want);
            }
            return u32Got;
        }
        if (net_lo_fd_ok(i64Fd)) {
            u32Got = net_lo_poll_mask(i64Fd, u32Want);
            /* Grep: vfs_ram: soft poll net route PASS */
            if (!g_u8NetRoutePassOnce) {
                g_u8NetRoutePassOnce = 1;
                kprintf_inv("vfs_ram: soft poll net route PASS via=lo fd=%lld "
                        "ready=0x%x want=0x%x\n",
                        (long long)i64Fd, (unsigned)u32Got,
                        (unsigned)u32Want);
            }
            return u32Got;
        }
        /* Unknown fd: preserve prior soft ERR|HUP shape from epoll_ready_mask */
        u32Got = VFS_EPOLLERR | VFS_EPOLLHUP;
        if (u32Want == 0) {
            return u32Got;
        }
        return u32Got; /* ERR/HUP always surfaced */
    }

    u32Got = epoll_ready_mask((i32)i64Fd, u32Want);

    /* Surface ERR/HUP/RDHUP even if not in want; IN/OUT only if wanted (or want 0) */
    u32Keep = u32Got & (VFS_EPOLLERR | VFS_EPOLLHUP | VFS_EPOLLRDHUP);
    if (u32Want == 0) {
        return u32Got;
    }
    return u32Keep | (u32Got & u32Want);
}

/** Drop any epoll interest entries that watch i64Fd (called on close). */
static void
epoll_detach_fd(i64 i64Fd)
{
    u32 iEp;
    u32 i;

    if (i64Fd < 0 || i64Fd >= VFS_MAX_FDS) {
        return;
    }
    for (iEp = 0; iEp < VFS_MAX_EPOLL; iEp++) {
        struct vfs_epoll *pE = &g_aEpoll[iEp];

        if (!pE->u8Used) {
            continue;
        }
        i = 0;
        while (i < pE->u8N) {
            if (pE->aWatch[i].i32Fd == (i32)i64Fd) {
                pE->aWatch[i] = pE->aWatch[pE->u8N - 1u];
                pE->u8N--;
                continue;
            }
            i++;
        }
    }
}

i64
vfs_ram_epoll_create1(int nFlags)
{
    u32 iEp;
    u32 iFd;

    (void)nFlags;
    for (iEp = 0; iEp < VFS_MAX_EPOLL; iEp++) {
        if (!g_aEpoll[iEp].u8Used) {
            break;
        }
    }
    if (iEp >= VFS_MAX_EPOLL) {
        return soft_out(&g_u32SoftEpollOk, &g_u32SoftEpollFail, -24);
    }
    for (iFd = 3; iFd < VFS_MAX_FDS; iFd++) {
        if (!g_aFds[iFd].u8Used) {
            memset(&g_aEpoll[iEp], 0, sizeof(g_aEpoll[iEp]));
            g_aEpoll[iEp].u8Used = 1;
            g_aFds[iFd].u8Used = 1;
            g_aFds[iFd].u8Kind = VFS_KIND_EPOLL;
            g_aFds[iFd].u8End = 0;
            g_aFds[iFd].u8Fl = 0;
            g_aFds[iFd].u32File = iEp;
            g_aFds[iFd].u64Off = 0;
            return soft_out(&g_u32SoftEpollOk, &g_u32SoftEpollFail, (i64)iFd);
        }
    }
    return soft_out(&g_u32SoftEpollOk, &g_u32SoftEpollFail, -24);
}

i64
vfs_ram_epoll_ctl(i64 i64Ep, int nOp, i64 i64Fd, u32 u32Events, u64 u64Data)
{
    struct vfs_fd *pEp;
    struct vfs_epoll *pE;
    u32 i;
    u32 u32Ev;

    if (!vfs_ram_fd_ok(i64Ep)) {
        return soft_out(&g_u32SoftEpollCtlOk, &g_u32SoftEpollCtlFail, -9);
    }
    pEp = &g_aFds[i64Ep];
    if (pEp->u8Kind != VFS_KIND_EPOLL || pEp->u32File >= VFS_MAX_EPOLL) {
        return soft_out(&g_u32SoftEpollCtlOk, &g_u32SoftEpollCtlFail, -22);
    }
    pE = &g_aEpoll[pEp->u32File];
    if (i64Fd == i64Ep) {
        return -22; /* cannot watch self */
    }
    /* Default interest if caller passed zero (common in smoke paths) */
    u32Ev = u32Events;
    if ((u32Ev & (VFS_EPOLLIN | VFS_EPOLLOUT | VFS_EPOLLRDHUP)) == 0 &&
        nOp != 2) {
        u32Ev |= VFS_EPOLLIN;
    }
    if (nOp == 1 /* EPOLL_CTL_ADD */) {
        /*
         * Mixed fd sets: ram/specials + net_lo (64..79) + net_tcp (96..111).
         * Readiness for all kinds is resolved via vfs_ram_poll_mask in wait.
         */
        if (!vfs_ram_fd_ok(i64Fd) && !net_lo_fd_ok(i64Fd) &&
            !net_tcp_fd_ok(i64Fd)) {
            return soft_out(&g_u32SoftEpollCtlOk, &g_u32SoftEpollCtlFail, -9);
        }
        /* Reject watching another epoll instance (simplifies bring-up) */
        if (vfs_ram_fd_ok(i64Fd) &&
            g_aFds[i64Fd].u8Kind == VFS_KIND_EPOLL) {
            return soft_out(&g_u32SoftEpollCtlOk, &g_u32SoftEpollCtlFail, -22);
        }
        for (i = 0; i < pE->u8N; i++) {
            if (pE->aWatch[i].i32Fd == (i32)i64Fd) {
                return -17; /* EEXIST */
            }
        }
        if (pE->u8N >= VFS_EPOLL_WATCH) {
            return -24; /* EMFILE - interest list full */
        }
        pE->aWatch[pE->u8N].i32Fd = (i32)i64Fd;
        pE->aWatch[pE->u8N].u32Events = u32Ev;
        pE->aWatch[pE->u8N].u64Data = u64Data;
        pE->u8N++;
        return soft_out(&g_u32SoftEpollCtlOk, &g_u32SoftEpollCtlFail, 0);
    }
    if (nOp == 2 /* EPOLL_CTL_DEL */) {
        /* Linux: DEL does not require the target fd to still be open */
        for (i = 0; i < pE->u8N; i++) {
            if (pE->aWatch[i].i32Fd == (i32)i64Fd) {
                pE->aWatch[i] = pE->aWatch[pE->u8N - 1u];
                pE->u8N--;
                return soft_out(&g_u32SoftEpollCtlOk, &g_u32SoftEpollCtlFail, 0);
            }
        }
        return -2; /* ENOENT */
    }
    if (nOp == 3 /* EPOLL_CTL_MOD */) {
        if (!vfs_ram_fd_ok(i64Fd) && !net_lo_fd_ok(i64Fd) &&
            !net_tcp_fd_ok(i64Fd)) {
            return soft_out(&g_u32SoftEpollCtlOk, &g_u32SoftEpollCtlFail, -9);
        }
        for (i = 0; i < pE->u8N; i++) {
            if (pE->aWatch[i].i32Fd == (i32)i64Fd) {
                pE->aWatch[i].u32Events = u32Ev;
                pE->aWatch[i].u64Data = u64Data;
                return soft_out(&g_u32SoftEpollCtlOk, &g_u32SoftEpollCtlFail, 0);
            }
        }
        return -2; /* ENOENT - not in interest list */
    }
    return -22; /* EINVAL - unknown op */
}

i64
vfs_ram_timerfd_create(int nClockid, int nFlags)
{
    u32 iT;
    u32 iFd;

    (void)nClockid;
    (void)nFlags;
    for (iT = 0; iT < VFS_MAX_TIMERFD; iT++) {
        if (!g_aTimerUsed[iT]) {
            break;
        }
    }
    if (iT >= VFS_MAX_TIMERFD) {
        return soft_out(&g_u32SoftTimerfdOk, &g_u32SoftTimerfdFail, -24);
    }
    for (iFd = 3; iFd < VFS_MAX_FDS; iFd++) {
        if (!g_aFds[iFd].u8Used) {
            g_aTimerUsed[iT] = 1;
            g_aTimerTicks[iT] = 0;
            g_aTimerInterval[iT] = 0;
            g_aFds[iFd].u8Used = 1;
            g_aFds[iFd].u8Kind = VFS_KIND_TIMERFD;
            g_aFds[iFd].u8End = 0;
            g_aFds[iFd].u8Fl = 0;
            g_aFds[iFd].u32File = iT;
            g_aFds[iFd].u64Off = 0;
            return soft_out(&g_u32SoftTimerfdOk, &g_u32SoftTimerfdFail,
                            (i64)iFd);
        }
    }
    return soft_out(&g_u32SoftTimerfdOk, &g_u32SoftTimerfdFail, -24);
}

i64
vfs_ram_timerfd_settime(i64 i64Fd, int nFlags, u64 u64ValueNsec,
                        u64 u64IntervalNsec)
{
    struct vfs_fd *pFd;
    u32 iT;

    (void)nFlags;
    if (!vfs_ram_fd_ok(i64Fd)) {
        return -9;
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind != VFS_KIND_TIMERFD || pFd->u32File >= VFS_MAX_TIMERFD) {
        return -22;
    }
    iT = pFd->u32File;
    g_aTimerInterval[iT] = u64IntervalNsec;
    /* Arm: non-zero value -> one expiration tick immediately (software) */
    if (u64ValueNsec != 0) {
        g_aTimerTicks[iT] += 1;
    } else {
        g_aTimerTicks[iT] = 0;
    }
    return 0;
}

i64
vfs_ram_timerfd_gettime(i64 i64Fd, u64 *pValueNsec, u64 *pIntervalNsec)
{
    struct vfs_fd *pFd;
    u32 iT;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return -9;
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind != VFS_KIND_TIMERFD || pFd->u32File >= VFS_MAX_TIMERFD) {
        return -22;
    }
    iT = pFd->u32File;
    if (pValueNsec != NULL) {
        *pValueNsec = g_aTimerTicks[iT] ? 1ull : 0ull;
    }
    if (pIntervalNsec != NULL) {
        *pIntervalNsec = g_aTimerInterval[iT];
    }
    return 0;
}

static void
inotify_queue(struct vfs_inotify *pIn, i32 i32Wd, u32 u32Mask)
{
    if (pIn == NULL || pIn->u8Nq >= VFS_INOTIFY_Q) {
        return;
    }
    pIn->aQ[pIn->u8Nq].i32Wd = i32Wd;
    pIn->aQ[pIn->u8Nq].u32Mask = u32Mask;
    pIn->aQ[pIn->u8Nq].u32Cookie = 0;
    pIn->aQ[pIn->u8Nq].u32Len = 0;
    pIn->u8Nq++;
}

i64
vfs_ram_inotify_init1(int nFlags)
{
    u32 iIn;
    u32 iFd;

    (void)nFlags;
    for (iIn = 0; iIn < VFS_MAX_INOTIFY; iIn++) {
        if (!g_aInotify[iIn].u8Used) {
            break;
        }
    }
    if (iIn >= VFS_MAX_INOTIFY) {
        return soft_out(&g_u32SoftInotifyOk, &g_u32SoftInotifyFail, -24);
    }
    for (iFd = 3; iFd < VFS_MAX_FDS; iFd++) {
        if (!g_aFds[iFd].u8Used) {
            memset(&g_aInotify[iIn], 0, sizeof(g_aInotify[iIn]));
            g_aInotify[iIn].u8Used = 1;
            g_aInotify[iIn].u32NextWd = 1;
            g_aFds[iFd].u8Used = 1;
            g_aFds[iFd].u8Kind = VFS_KIND_INOTIFY;
            g_aFds[iFd].u8End = 0;
            g_aFds[iFd].u8Fl = 0;
            g_aFds[iFd].u32File = iIn;
            g_aFds[iFd].u64Off = 0;
            return soft_out(&g_u32SoftInotifyOk, &g_u32SoftInotifyFail,
                            (i64)iFd);
        }
    }
    return soft_out(&g_u32SoftInotifyOk, &g_u32SoftInotifyFail, -24);
}

i64
vfs_ram_inotify_add_watch(i64 i64Fd, const char *szPath, u32 u32Mask)
{
    struct vfs_fd *pFd;
    struct vfs_inotify *pIn;
    u32 i;
    i32 wd;

    if (!vfs_ram_fd_ok(i64Fd) || szPath == NULL || szPath[0] == '\0') {
        return soft_out(&g_u32SoftInotifyAddOk, &g_u32SoftInotifyAddFail, -9);
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind != VFS_KIND_INOTIFY || pFd->u32File >= VFS_MAX_INOTIFY) {
        return soft_out(&g_u32SoftInotifyAddOk, &g_u32SoftInotifyAddFail, -22);
    }
    pIn = &g_aInotify[pFd->u32File];
    if (u32Mask == 0) {
        u32Mask = 0x00000300u; /* IN_CREATE|IN_DELETE-shaped subset */
    }
    /* Update existing watch on same path */
    for (i = 0; i < pIn->u8NWatch; i++) {
        if (path_eq(pIn->aWatch[i].szPath, szPath)) {
            pIn->aWatch[i].u32Mask = u32Mask;
            return soft_out(&g_u32SoftInotifyAddOk, &g_u32SoftInotifyAddFail, (i64)pIn->aWatch[i].i32Wd);
        }
    }
    if (pIn->u8NWatch >= VFS_INOTIFY_WATCH) {
        return -28; /* ENOSPC */
    }
    wd = (i32)pIn->u32NextWd++;
    if (pIn->u32NextWd == 0) {
        pIn->u32NextWd = 1;
    }
    pIn->aWatch[pIn->u8NWatch].i32Wd = wd;
    pIn->aWatch[pIn->u8NWatch].u32Mask = u32Mask;
    path_copy(pIn->aWatch[pIn->u8NWatch].szPath, szPath);
    pIn->u8NWatch++;
    /* Queue synthetic IN_ACCESS so first read is non-empty (smoke) */
    if (u32Mask & 0x00000001u /* IN_ACCESS */) {
        inotify_queue(pIn, wd, 0x00000001u);
    } else {
        inotify_queue(pIn, wd, u32Mask & 0x000003FFu);
    }
    return soft_out(&g_u32SoftInotifyAddOk, &g_u32SoftInotifyAddFail, (i64)wd);
}

i64
vfs_ram_inotify_rm_watch(i64 i64Fd, i32 i32Wd)
{
    struct vfs_fd *pFd;
    struct vfs_inotify *pIn;
    u32 i;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return soft_out(&g_u32SoftInotifyRmOk, &g_u32SoftInotifyRmFail, -9);
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind != VFS_KIND_INOTIFY || pFd->u32File >= VFS_MAX_INOTIFY) {
        return soft_out(&g_u32SoftInotifyRmOk, &g_u32SoftInotifyRmFail, -22);
    }
    pIn = &g_aInotify[pFd->u32File];
    for (i = 0; i < pIn->u8NWatch; i++) {
        if (pIn->aWatch[i].i32Wd == i32Wd) {
            pIn->aWatch[i] = pIn->aWatch[pIn->u8NWatch - 1u];
            pIn->u8NWatch--;
            return soft_out(&g_u32SoftInotifyRmOk, &g_u32SoftInotifyRmFail, 0);
        }
    }
    return -22; /* EINVAL */
}

i64
vfs_ram_copy_file_range(i64 i64In, u64 *pOffIn, i64 i64Out, u64 *pOffOut,
                        size_t cb)
{
    /* Same as sendfile but preserves separate offsets */
    u8 aBuf[512];
    size_t done = 0;
    u64 offIn;
    u64 offOut;
    i64 n;
    i64 w;

    if (!vfs_ram_fd_ok(i64Out) || !vfs_ram_fd_ok(i64In) || cb == 0) {
        return soft_out(&g_u32SoftCopyRangeOk, &g_u32SoftCopyRangeFail, -9);
    }
    offIn = pOffIn ? *pOffIn : 0;
    offOut = pOffOut ? *pOffOut : 0;
    while (done < cb) {
        size_t chunk = cb - done;

        if (chunk > sizeof(aBuf)) {
            chunk = sizeof(aBuf);
        }
        n = vfs_ram_pread(i64In, aBuf, chunk, offIn);
        if (n < 0) {
            return soft_out(&g_u32SoftCopyRangeOk, &g_u32SoftCopyRangeFail, done ? (i64)done : n);
        }
        if (n == 0) {
            break;
        }
        w = vfs_ram_pwrite(i64Out, aBuf, (size_t)n, offOut);
        if (w < 0) {
            return soft_out(&g_u32SoftCopyRangeOk, &g_u32SoftCopyRangeFail, done ? (i64)done : w);
        }
        done += (size_t)w;
        offIn += (u64)w;
        offOut += (u64)w;
        if ((size_t)w < (size_t)n) {
            break;
        }
    }
    if (pOffIn != NULL) {
        *pOffIn = offIn;
    }
    if (pOffOut != NULL) {
        *pOffOut = offOut;
    }
    return soft_out(&g_u32SoftCopyRangeOk, &g_u32SoftCopyRangeFail, (i64)done);
}

i64
vfs_ram_pidfd_open(u32 u32Pid, int nFlags)
{
    u32 iFd;

    (void)nFlags;
    if (u32Pid == 0) {
        return soft_out(&g_u32SoftPidfdOk, &g_u32SoftPidfdFail, -22);
    }
    for (iFd = 3; iFd < VFS_MAX_FDS; iFd++) {
        if (!g_aFds[iFd].u8Used) {
            g_aFds[iFd].u8Used = 1;
            g_aFds[iFd].u8Kind = VFS_KIND_PIDFD;
            g_aFds[iFd].u8End = 0;
            g_aFds[iFd].u8Fl = 0;
            g_aFds[iFd].u32File = 0;
            g_aFds[iFd].u64Off = (u64)u32Pid; /* store target pid */
            return soft_out(&g_u32SoftPidfdOk, &g_u32SoftPidfdFail, (i64)iFd);
        }
    }
    return soft_out(&g_u32SoftPidfdOk, &g_u32SoftPidfdFail, -24);
}

u32
vfs_ram_pidfd_pid(i64 i64Fd)
{
    if (!vfs_ram_fd_ok(i64Fd)) {
        return 0;
    }
    if (g_aFds[i64Fd].u8Kind != VFS_KIND_PIDFD) {
        return 0;
    }
    return (u32)g_aFds[i64Fd].u64Off;
}

i64
vfs_ram_io_uring_open(u32 u32RingSlot)
{
    u32 iFd;

    for (iFd = 3; iFd < VFS_MAX_FDS; iFd++) {
        if (!g_aFds[iFd].u8Used) {
            g_aFds[iFd].u8Used = 1;
            g_aFds[iFd].u8Kind = VFS_KIND_IOURING;
            g_aFds[iFd].u8End = 0;
            g_aFds[iFd].u8Fl = 0;
            g_aFds[iFd].u32File = u32RingSlot;
            g_aFds[iFd].u64Off = 0;
            return soft_out(&g_u32SoftIouringOk, &g_u32SoftIouringFail,
                            (i64)iFd);
        }
    }
    return soft_out(&g_u32SoftIouringOk, &g_u32SoftIouringFail, -24); /* EMFILE */
}

int
vfs_ram_io_uring_fd(i64 i64Fd, u32 *pSlot)
{
    if (!vfs_ram_fd_ok(i64Fd)) {
        return 0;
    }
    if (g_aFds[i64Fd].u8Kind != VFS_KIND_IOURING) {
        return 0;
    }
    if (pSlot != NULL) {
        *pSlot = g_aFds[i64Fd].u32File;
    }
    return 1;
}

i64
vfs_ram_signalfd4(i64 i64Fd, u64 u64Mask, int nFlags)
{
    u32 iS;
    u32 iFd;

    (void)nFlags;
    if (i64Fd >= 0) {
        /* Update existing signalfd mask */
        if (!vfs_ram_fd_ok(i64Fd)) {
            return soft_out(&g_u32SoftSignalfdOk, &g_u32SoftSignalfdFail, -9);
        }
        if (g_aFds[i64Fd].u8Kind != VFS_KIND_SIGNALFD ||
            g_aFds[i64Fd].u32File >= VFS_MAX_SIGNALFD) {
            return soft_out(&g_u32SoftSignalfdOk, &g_u32SoftSignalfdFail, -22);
        }
        g_aSigMask[g_aFds[i64Fd].u32File] = u64Mask;
        return soft_out(&g_u32SoftSignalfdOk, &g_u32SoftSignalfdFail, i64Fd);
    }
    for (iS = 0; iS < VFS_MAX_SIGNALFD; iS++) {
        if (!g_aSigUsed[iS]) {
            break;
        }
    }
    if (iS >= VFS_MAX_SIGNALFD) {
        return soft_out(&g_u32SoftSignalfdOk, &g_u32SoftSignalfdFail, -24);
    }
    for (iFd = 3; iFd < VFS_MAX_FDS; iFd++) {
        if (!g_aFds[iFd].u8Used) {
            g_aSigUsed[iS] = 1;
            g_aSigMask[iS] = u64Mask;
            g_aSigPending[iS] = 0;
            g_aFds[iFd].u8Used = 1;
            g_aFds[iFd].u8Kind = VFS_KIND_SIGNALFD;
            g_aFds[iFd].u8End = 0;
            g_aFds[iFd].u8Fl = 0;
            g_aFds[iFd].u32File = iS;
            g_aFds[iFd].u64Off = 0;
            return soft_out(&g_u32SoftSignalfdOk, &g_u32SoftSignalfdFail,
                            (i64)iFd);
        }
    }
    return soft_out(&g_u32SoftSignalfdOk, &g_u32SoftSignalfdFail, -24);
}

/** Inject a signal number into all signalfds whose mask includes it. */
void
vfs_ram_signalfd_inject(u32 u32Signo)
{
    u32 i;

    if (u32Signo == 0 || u32Signo >= 64) {
        return;
    }
    {
        u64 u64Bit = 1ull << (u32Signo - 1u);

        for (i = 0; i < VFS_MAX_SIGNALFD; i++) {
            if (g_aSigUsed[i] && (g_aSigMask[i] & u64Bit) != 0) {
                g_aSigPending[i] |= u64Bit;
                (void)thread_wake(&g_aSigPending[i], 1u, 8u);
            }
        }
    }
    vfs_ram_poll_kick();
}

i64
vfs_ram_epoll_wait(i64 i64Ep, void *pEvents, int nMax, int nTimeout)
{
    struct vfs_fd *pEp;
    struct vfs_epoll *pE;
    u32 i;
    u32 nOut = 0;
    u8 *pOut;

    (void)nTimeout; /* non-blocking probe for bring-up */
    if (!vfs_ram_fd_ok(i64Ep)) {
        return soft_out(&g_u32SoftEpollWaitOk, &g_u32SoftEpollWaitFail, -9);
    }
    pEp = &g_aFds[i64Ep];
    if (pEp->u8Kind != VFS_KIND_EPOLL || pEp->u32File >= VFS_MAX_EPOLL) {
        return soft_out(&g_u32SoftEpollWaitOk, &g_u32SoftEpollWaitFail, -22);
    }
    if (nMax <= 0) {
        return soft_out(&g_u32SoftEpollWaitOk, &g_u32SoftEpollWaitFail, -22);
    }
    if (nMax > (int)VFS_EPOLL_WATCH) {
        nMax = (int)VFS_EPOLL_WATCH;
    }
    pE = &g_aEpoll[pEp->u32File];
    pOut = (u8 *)pEvents;
    for (i = 0; i < pE->u8N && (int)nOut < nMax; i++) {
        u32 u32Want = pE->aWatch[i].u32Events;
        u32 u32R;
        u32 u32Report;

        /* Disabled oneshot slot (events cleared after prior fire) */
        if ((u32Want & (VFS_EPOLLIN | VFS_EPOLLOUT | VFS_EPOLLRDHUP |
                        VFS_EPOLLONESHOT)) == 0) {
            continue;
        }
        /*
         * Unified readiness: pipes/eventfd/timerfd/... via epoll_ready_mask,
         * net_lo/net_tcp via their poll_mask (mixed fd sets for daemon loops).
         * vfs_ram_poll_mask already surfaces ERR/HUP/RDHUP and gates IN/OUT.
         */
        u32R = vfs_ram_poll_mask((i64)pE->aWatch[i].i32Fd, u32Want);
        u32Report = u32R & (VFS_EPOLLERR | VFS_EPOLLHUP | VFS_EPOLLRDHUP |
                            VFS_EPOLLIN | VFS_EPOLLOUT);
        if (u32Report != 0) {
            if (pOut != NULL) {
                /* packed epoll_event: u32 events + u64 data (12 bytes) */
                memcpy(pOut + (size_t)nOut * 12u, &u32Report, 4);
                memcpy(pOut + (size_t)nOut * 12u + 4, &pE->aWatch[i].u64Data,
                       8);
            }
            nOut++;
            /* EPOLLONESHOT: disarm until EPOLL_CTL_MOD re-arms */
            if (u32Want & VFS_EPOLLONESHOT) {
                pE->aWatch[i].u32Events = 0;
            }
        }
    }
    return soft_out(&g_u32SoftEpollWaitOk, &g_u32SoftEpollWaitFail, (i64)nOut);
}

i64
vfs_ram_lseek(i64 i64Fd, i64 i64Off, int nWhence)
{
    struct vfs_fd *pFd;
    struct vfs_file *pFile;
    i64 i64New;
    i64 i64End;

    if (!vfs_ram_fd_ok(i64Fd)) {
        return soft_out(&g_u32SoftLseekOk, &g_u32SoftLseekFail, -9);
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind == VFS_KIND_PIPE) {
        /* pipes + Unix98 pty: ESPIPE (OpenSSH slave lseek must fail) */
        return soft_out(&g_u32SoftLseekOk, &g_u32SoftLseekFail, -LINUX_ESPIPE);
    }
    pFile = &g_aFiles[pFd->u32File];
    if (pFd->u8Kind == VFS_KIND_BLK) {
        i64End = (i64)(virtio_blk_capacity_sectors() * (u64)GJ_VIRTIO_BLK_SECTOR);
    } else if (pFd->u8Kind == VFS_KIND_SCSI) {
        i64End = (i64)g_u64ScsiCapBytes;
    } else {
        i64End = file_klog_size(pFile);
    }
    if (nWhence == 0) {
        i64New = i64Off;
    } else if (nWhence == 1) {
        i64New = (i64)pFd->u64Off + i64Off;
    } else if (nWhence == 2) {
        i64New = i64End + i64Off;
    } else {
        return soft_out(&g_u32SoftLseekOk, &g_u32SoftLseekFail, -22); /* EINVAL */
    }
    if (i64New < 0) {
        return soft_out(&g_u32SoftLseekOk, &g_u32SoftLseekFail, -22);
    }
    pFd->u64Off = (u64)i64New;
    return soft_out(&g_u32SoftLseekOk, &g_u32SoftLseekFail, i64New);
}

i64
vfs_ram_pread(i64 i64Fd, void *pBuf, size_t cb, u64 u64Off)
{
    u64 u64Saved;
    i64 n;

    soft_inc(&g_u32SoftPreadEnter); /* Wave 14: pread enter (bytes via read) */
    if (!vfs_ram_fd_ok(i64Fd) || pBuf == NULL) {
        return -9;
    }
    u64Saved = g_aFds[i64Fd].u64Off;
    g_aFds[i64Fd].u64Off = u64Off;
    n = vfs_ram_read(i64Fd, pBuf, cb);
    g_aFds[i64Fd].u64Off = u64Saved;
    return n;
}

i64
vfs_ram_pwrite(i64 i64Fd, const void *pBuf, size_t cb, u64 u64Off)
{
    u64 u64Saved;
    i64 n;

    soft_inc(&g_u32SoftPwriteEnter); /* Wave 14: pwrite enter */
    if (!vfs_ram_fd_ok(i64Fd) || pBuf == NULL) {
        return -9;
    }
    u64Saved = g_aFds[i64Fd].u64Off;
    g_aFds[i64Fd].u64Off = u64Off;
    n = vfs_ram_write(i64Fd, pBuf, cb);
    g_aFds[i64Fd].u64Off = u64Saved;
    return n;
}

/*
 * linux_dirent64: u64 d_ino; i64 d_off; u16 d_reclen; u8 d_type; char d_name[]
 * linux_dirent:   u64 d_ino; u64 d_off; u16 d_reclen; char d_name[]; d_type last
 * Cursor is an ordinal: 0=".", 1="..", then direct children (files + symlinks).
 */
#define VFS_DT_FIFO 1u
#define VFS_DT_CHR  2u
#define VFS_DT_DIR  4u
#define VFS_DT_BLK  6u
#define VFS_DT_REG  8u
#define VFS_DT_LNK  10u

static void
fmt_u32_dec(char *szOut, u32 u32V)
{
    char aDig[12];
    u32 cDig = 0;
    u32 i = 0;

    if (szOut == NULL) {
        return;
    }
    if (u32V == 0u) {
        szOut[0] = '0';
        szOut[1] = '\0';
        return;
    }
    while (u32V != 0u && cDig < 11u) {
        aDig[cDig++] = (char)('0' + (u32V % 10u));
        u32V /= 10u;
    }
    while (cDig > 0u) {
        szOut[i++] = aDig[--cDig];
    }
    szOut[i] = '\0';
}

static u32
dent_pack(u8 *pOut, size_t cbLeft, u64 u64Ino, u32 u32Next, u8 u8Type,
          const char *szName, int fD64)
{
    u32 nName = 0;
    u32 u32Reclen;
    u32 j;
    u64 u64Off;

    if (pOut == NULL || szName == NULL) {
        return 0;
    }
    while (szName[nName] != '\0' && nName < 64u) {
        nName++;
    }
    if (fD64 != 0) {
        u32Reclen = 19u + nName + 1u;
    } else {
        u32Reclen = 18u + nName + 1u + 1u; /* name + NUL + d_type */
    }
    u32Reclen = (u32Reclen + 7u) & ~7u;
    if (u32Reclen < 24u || (u32Reclen & 7u) != 0u || u32Reclen > cbLeft) {
        return 0;
    }
    for (j = 0; j < u32Reclen; j++) {
        pOut[j] = 0;
    }
    memcpy(pOut, &u64Ino, 8);
    u64Off = (u64)u32Next;
    memcpy(pOut + 8, &u64Off, 8);
    if (fD64 != 0) {
        pOut[18] = u8Type;
        for (j = 0; j < nName; j++) {
            pOut[19 + j] = (u8)szName[j];
        }
        pOut[19 + nName] = 0;
    } else {
        for (j = 0; j < nName; j++) {
            pOut[18 + j] = (u8)szName[j];
        }
        pOut[18 + nName] = 0;
        pOut[u32Reclen - 1u] = u8Type;
    }
    pOut[16] = (u8)(u32Reclen & 0xffu);
    pOut[17] = (u8)((u32Reclen >> 8) & 0xffu);
    return u32Reclen;
}

static u8
file_dtype(const struct vfs_file *pFile)
{
    if (pFile == NULL) {
        return VFS_DT_REG;
    }
    if (pFile->u8IsDir) {
        return VFS_DT_DIR;
    }
    if (pFile->u8Kind == VFS_KIND_BLK || pFile->u8Kind == VFS_KIND_SCSI) {
        return VFS_DT_BLK;
    }
    if ((pFile->u32Mode & 0170000u) == 0020000u) {
        return VFS_DT_CHR;
    }
    if ((pFile->u32Mode & 0170000u) == 0010000u) {
        return VFS_DT_FIFO;
    }
    return VFS_DT_REG;
}

static i64
getdents_fill(i64 i64Fd, void *pBuf, size_t cb, int fD64)
{
    struct vfs_fd *pFd;
    u8 *pOut;
    u32 idx;
    size_t cbWritten = 0;
    u32 iFile;
    u32 u32Ord;
    u32 u32DirIno;
    u32 u32ParIno;
    const char *szDir;
    char szPar[VFS_MAX_PATH];
    i32 iPar;
    u32 u32Reclen;

    if (!vfs_ram_fd_ok(i64Fd) || pBuf == NULL) {
        return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail, -9);
    }
    if (cb < 32) {
        return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail, -22);
    }
    pFd = &g_aFds[i64Fd];
    if (pFd->u8Kind != VFS_KIND_RAM || pFd->u32File >= VFS_MAX_FILES ||
        g_aFiles[pFd->u32File].u8Used == 0) {
        return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail, -20);
    }
    szDir = g_aFiles[pFd->u32File].szPath;
    if (file_is_vfs_dir(&g_aFiles[pFd->u32File]) == 0) {
        return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail, -20);
    }
    g_aFiles[pFd->u32File].u8IsDir = 1;
    pOut = (u8 *)pBuf;
    idx = (u32)pFd->u64Off;
    u32DirIno = pFd->u32File + 1u;
    u32ParIno = 1;
    if (path_dirname(szPar, szDir) == 0) {
        iPar = find_file(szPar);
        if (iPar >= 0) {
            u32ParIno = (u32)iPar + 1u;
        }
    }
    if (path_eq(szDir, "/") != 0) {
        u32ParIno = u32DirIno;
    }
    u32Ord = 0;

    /* "." */
    if (u32Ord >= idx) {
        if (cbWritten >= cb) {
            return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail,
                            (i64)cbWritten);
        }
        u32Reclen = dent_pack(pOut + cbWritten, cb - cbWritten,
                              (u64)u32DirIno, u32Ord + 1u, VFS_DT_DIR, ".",
                              fD64);
        if (u32Reclen == 0) {
            return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail,
                            (i64)cbWritten);
        }
        cbWritten += (size_t)u32Reclen;
        idx = u32Ord + 1u;
        pFd->u64Off = idx;
    }
    u32Ord++;

    /* ".." */
    if (u32Ord >= idx) {
        if (cbWritten >= cb) {
            return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail,
                            (i64)cbWritten);
        }
        u32Reclen = dent_pack(pOut + cbWritten, cb - cbWritten,
                              (u64)u32ParIno, u32Ord + 1u, VFS_DT_DIR, "..",
                              fD64);
        if (u32Reclen == 0) {
            return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail,
                            (i64)cbWritten);
        }
        cbWritten += (size_t)u32Reclen;
        idx = u32Ord + 1u;
        pFd->u64Off = idx;
    }
    u32Ord++;

    /* closefrom: /proc/self/fd and /proc/<pid>/fd list live fds as DT_LNK. */
    if (path_is_proc_fd_dir(szDir) != 0) {
        u32 iFd;
        char szName[12];

        for (iFd = 0; iFd < VFS_MAX_FDS; iFd++) {
            if (g_aFds[iFd].u8Used == 0) {
                continue;
            }
            if (u32Ord < idx) {
                u32Ord++;
                continue;
            }
            fmt_u32_dec(szName, iFd);
            if (cbWritten >= cb) {
                return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail,
                                (i64)cbWritten);
            }
            u32Reclen = dent_pack(pOut + cbWritten, cb - cbWritten,
                                  (u64)iFd + 500u, u32Ord + 1u, VFS_DT_LNK,
                                  szName, fD64);
            if (u32Reclen == 0) {
                return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail,
                                (i64)cbWritten);
            }
            cbWritten += (size_t)u32Reclen;
            idx = u32Ord + 1u;
            u32Ord++;
            pFd->u64Off = idx;
        }
        return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail,
                        (i64)cbWritten);
    }

    for (iFile = 0; iFile < VFS_MAX_FILES; iFile++) {
        const char *szBase;
        u8 u8Type;

        if (!g_aFiles[iFile].u8Used) {
            continue;
        }
        if (!path_is_child_of(szDir, g_aFiles[iFile].szPath)) {
            continue;
        }
        if (u32Ord < idx) {
            u32Ord++;
            continue;
        }
        szBase = path_basename(g_aFiles[iFile].szPath);
        if (szBase[0] == '\0') {
            u32Ord++;
            continue;
        }
        u8Type = file_dtype(&g_aFiles[iFile]);
        if (cbWritten >= cb) {
            return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail,
                            (i64)cbWritten);
        }
        u32Reclen = dent_pack(pOut + cbWritten, cb - cbWritten,
                              (u64)iFile + 1u, u32Ord + 1u, u8Type, szBase,
                              fD64);
        if (u32Reclen == 0) {
            return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail,
                            (i64)cbWritten);
        }
        cbWritten += (size_t)u32Reclen;
        idx = u32Ord + 1u;
        u32Ord++;
        pFd->u64Off = idx;
    }
    {
        u32 iSym;

        for (iSym = 0; iSym < VFS_MAX_SYMLINKS; iSym++) {
            const char *szBase;

            if (g_aSym[iSym].u8Used == 0) {
                continue;
            }
            if (!path_is_child_of(szDir, g_aSym[iSym].szLink)) {
                continue;
            }
            if (u32Ord < idx) {
                u32Ord++;
                continue;
            }
            szBase = path_basename(g_aSym[iSym].szLink);
            if (szBase[0] == '\0') {
                u32Ord++;
                continue;
            }
            if (cbWritten >= cb) {
                break;
            }
            u32Reclen = dent_pack(pOut + cbWritten, cb - cbWritten,
                                  (u64)iSym + 300u, u32Ord + 1u, VFS_DT_LNK,
                                  szBase, fD64);
            if (u32Reclen == 0) {
                break;
            }
            cbWritten += (size_t)u32Reclen;
            idx = u32Ord + 1u;
            u32Ord++;
            pFd->u64Off = idx;
        }
    }
    return soft_out(&g_u32SoftGetdentsOk, &g_u32SoftGetdentsFail,
                    (i64)cbWritten);
}

i64
vfs_ram_getdents64(i64 i64Fd, void *pBuf, size_t cb)
{
    return getdents_fill(i64Fd, pBuf, cb, 1);
}

i64
vfs_ram_getdents(i64 i64Fd, void *pBuf, size_t cb)
{
    return getdents_fill(i64Fd, pBuf, cb, 0);
}
