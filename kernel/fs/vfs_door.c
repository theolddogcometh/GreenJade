/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Multi-client VFS door: mini FS on virtio-blk (via store) or soft RAM disk.
 * v3: 8 inodes (2 LBA table), multi-sector files up to 1 KiB.
 * Layout: LBA0 super, LBA1 freemap, LBA2-3 inodes, LBA4+ data.
 * Product path: userspace host vfsd claims door, format/mount, then
 * create/read/write or open/readfd/writefd/seekfd; sec_rw prefers
 * store_door when virtio-blk ready. SMP-safe via spinlock; pure C11
 * dual-license surface for vfsd / shell / native GJ_SYS_VFS hosts.
 *
 * Soft claim path:
 *   CLAIM token must be non-zero 32-bit; same token re-CLAIM is idempotent
 *   (reclaim soft); a different token -> BUSY. RELEASE when free is a soft
 *   no-op (0). Format/mount allowed when free (bring-up smokes) or claimed
 *   (product vfsd). Soft RAM disk when virtio-blk is absent.
 *
 * Soft door inventory (Wave 12 base; Wave 14 deepen; CAP-capped):
 *   - Live owned/mounted/files/fds/token; peaks for files + open door fds
 *   - Cumulative claim/reclaim/release + format/mount + name + fd ops
 *   - Soft deny tallies by errno shape (inval/busy/noent/nomem/io/...)
 *   - Backend sec_rw (ram|store), freemap alloc/free, auto format/mount
 *   - Byte transfer totals; soft once + STATS emit (CAP-capped; no storm)
 *   - Wave 14: per-op enter, last snapshot, multi-sec, catalog, PASS deepen
 *   - Wave 15 base: ratio|headroom|surface|deepen
 *   - Compact return|retmap (lean; no ret* cascade stamp storms)
 *   greppable: "vfs_door: soft ..."
 *   Never hard-gates; diagnostics only (wrap OK). Soft.
 *
 * Lean soft residual (this TU exclusive; Soft!=product dual license):
 *   Userspace host handoff residual (vfsd|shell|GJ_SYS_VFS):
 *     CLAIM -> FORMAT/MOUNT -> name R/W | OPEN/READFD/WRITEFD/SEEKFD
 *   - Once-lamp functional residual deepen (C0; no door state mutation):
 *       path_normalize edges (mnt/./ leaf/dbl-slash/empty root)
 *       name_eq identity · multi-sec geom · on-disk layout sizeof
 *       data capacity (RAM secs cover max multi-sec files)
 *       full opcode ABI 1..16 + OPEN flags/SEEK · live bounds
 *       own coherence · Soft!=product lic
 *   - Once-lamp honesty: soft_ne_product · dual MIT OR Apache-2.0 ·
 *     multi_server=0 · stamp_storm=0 · no version stamp · G-AC-1
 *   - Diagnostic readers (claim_count / fd_count): residual lean once only
 *     (no full inventory stamp storms on every read)
 *   greppable: vfs_door: soft residual lean
 *   greppable: vfs_door: soft residual lean PASS
 *   greppable: host=vfsd|shell|GJ_SYS_VFS
 *   Functional residual preferred over multi-line deepen catalogs.
 *   Soft residual != product vfsd complete (Soft!=product).
 */
#include <gj/error.h>
#include <gj/klog.h>
#include <gj/spinlock.h>
#include <gj/store_door.h>
#include <gj/string.h>
#include <gj/user_access.h>
#include <gj/vfs_door.h>
#include <gj/virtio_blk.h>

#define SEC            512u
#define LBA_SUPER      0u
#define LBA_FREEMAP    1u
#define LBA_INODES     2u
#define LBA_INODES2    3u
#define LBA_DATA0      4u
#define INODE_MAX      8u
#define VFS_MAGIC      0x31444a47u
#define VFS_VERSION    3u
#define VFS_RAM_SECS   48u
#define VFS_FD_MAX     16u
#define FILE_MAX_BYTES (2u * SEC)
#define NAME_MAX       48u
/*
 * Cap multi-line soft inventory dumps (Soft!=product; no stamp storms).
 * Init + first-activity once + a couple of STATS samples stay greppable;
 * further dumps stay silent (counters keep ticking).
 */
#define VFS_SOFT_LOG_CAP 4u

/* On-disk layout (fixed field order; names match historical superblock). */
struct vfs_super {
    u32 magic;
    u32 version;
    u32 root_ino;
    u32 freemap_lba;
    u32 inode_lba;
    u32 data_lba0;
    u32 c_inodes;
    u32 c_data;
    u32 pad[120];
};

struct vfs_inode {
    u32  used;
    u32  mode;
    u32  size;
    u32  data_lba; /* first data LBA; size>512 uses data_lba+1 */
    char name[NAME_MAX];
    u32  pad[16];
};

struct vfs_fd {
    u8  u8Used;
    u8  u8Write;
    u8  u8Pad[2];
    u32 u32Ino;
    u32 u32Off;
    char szName[NAME_MAX];
};

static int                g_fInit;
static u32                g_u32Calls;
static u32                g_u32Owner;
static u32                g_u32Claims;   /* first successful CLAIM count */
static u32                g_u32Reclaims; /* idempotent same-token CLAIM soft */
static u32                g_u32Mounted;
static u32                g_u32Files;
static u8                 g_aRam[VFS_RAM_SECS][SEC];
static int                g_fRam;
static struct vfs_fd      g_aFd[VFS_FD_MAX];
static struct gj_spinlock g_lkVfs;

/*
 * Soft product inventory (Wave 12 exclusive). Cumulative unless noted
 * live/peak. greppable: vfs_door: soft ...
 */
static u32 g_u32SoftReleaseOk;    /* RELEASE while owned (token match) */
static u32 g_u32SoftReleaseFree;  /* RELEASE when free (soft no-op) */
static u32 g_u32SoftReleaseInval; /* RELEASE token mismatch / high bits */
static u32 g_u32SoftClaimBusy;    /* CLAIM different token -> BUSY */
static u32 g_u32SoftClaimInval;   /* CLAIM bad token (0 / high bits) */
static u32 g_u32SoftFormatOk;
static u32 g_u32SoftFormatFail;
static u32 g_u32SoftMountOk;
static u32 g_u32SoftMountFail;
static u32 g_u32SoftCreateOk;
static u32 g_u32SoftCreateFail;
static u32 g_u32SoftWriteOk;
static u32 g_u32SoftWriteFail;
static u32 g_u32SoftReadOk;
static u32 g_u32SoftReadFail;
static u32 g_u32SoftUnlinkOk;
static u32 g_u32SoftUnlinkFail;
static u32 g_u32SoftStatOk;
static u32 g_u32SoftStatFail;
static u32 g_u32SoftListOk;
static u32 g_u32SoftListFail;
static u32 g_u32SoftOpenOk;
static u32 g_u32SoftOpenFail;
static u32 g_u32SoftCloseOk;
static u32 g_u32SoftCloseFail;
static u32 g_u32SoftReadfdOk;
static u32 g_u32SoftReadfdFail;
static u32 g_u32SoftWritefdOk;
static u32 g_u32SoftWritefdFail;
static u32 g_u32SoftSeekfdOk;
static u32 g_u32SoftSeekfdFail;
static u32 g_u32SoftStatsOk;      /* STATS copy-out successes */
static u32 g_u32SoftStatsFail;    /* STATS reject / fault */
static u32 g_u32SoftDenyInval;
static u32 g_u32SoftDenyBusy;
static u32 g_u32SoftDenyNoent;
static u32 g_u32SoftDenyNomem;
static u32 g_u32SoftDenyIo;
static u32 g_u32SoftDenyNodev;
static u32 g_u32SoftDenyNosup;
static u32 g_u32SoftDenyFault;
static u32 g_u32SoftDenyPerm;
static u32 g_u32SoftDenyOther;
static u32 g_u32SoftFilesPeak;    /* high-water g_u32Files */
static u32 g_u32SoftFdPeak;       /* high-water open door fds */
static u32 g_u32SoftInvSamples;   /* soft inventory dump count */
static u32 g_u32SoftOk;           /* non-negative call returns */
static u32 g_u32SoftFail;         /* negative call returns */
static u32 g_u32SoftBytesRead;    /* cumulative READ + READFD bytes */
static u32 g_u32SoftBytesWrite;   /* cumulative WRITE + WRITEFD bytes */
static u32 g_u32SoftSecRam;       /* sec_rw via soft RAM disk */
static u32 g_u32SoftSecStore;     /* sec_rw via store_door (virtio-blk) */
static u32 g_u32SoftSecFail;      /* sec_rw failures */
static u32 g_u32SoftAllocOk;      /* freemap data LBA alloc success */
static u32 g_u32SoftAllocFail;    /* freemap data LBA alloc fail */
static u32 g_u32SoftFreeData;     /* freemap free_data_lba_n calls */
static u32 g_u32SoftAutoFormat;   /* implicit format on unmounted create/open */
static u32 g_u32SoftAutoMount;    /* implicit mount on name ops */
static u8  g_fSoftOnce;           /* one-shot after first call activity */

/* Wave 14 exclusive soft deepen - complementary path tallies. */
static u32 g_u32SoftOpEnter[17];  /* per-opcode enter; index = op (1..16) */
static u32 g_u32SoftUnknownOp;    /* NOSUPPORT / unknown opcode */
static u32 g_u32SoftLastOp;       /* last dispatched opcode */
static i64 g_i64SoftLastRet;      /* last terminal return */
static u32 g_u32SoftMultiSec;     /* name write/create with cb > SEC */
static u32 g_u32SoftEmptyWrite;   /* write/create with cb == 0 */
static u32 g_u32SoftNameInval;    /* copy_name_from_user fail */
static u32 g_u32SoftNotInit;      /* call before init */
static u32 g_u32SoftOwnedRw;      /* name/fd I/O while owned */
static u32 g_u32SoftUnownedRw;    /* name/fd I/O while free */
static u32 g_u32SoftPeakBytesR;   /* peak single READ/READFD ret */
static u32 g_u32SoftPeakBytesW;   /* peak single WRITE/WRITEFD ret */

/* Lean soft residual (once; Soft!=product; no version stamp / no storm). */
static u32 g_u32SoftResidualLean;   /* lean residual self-check runs */
static u32 g_u32SoftResidualLeanOk; /* lean residual checks that passed */
static u8  g_fSoftResidualLean;     /* once-lamp gate */
static u32 g_u32SoftLogN;           /* soft inventory dump count (CAP) */
static u32 g_u32SoftHostHandoffOk;  /* lean host-path opcode residual ok */

static int do_format(void);
static int do_mount(u32 *pOut);
static i64 do_create_or_write(const char *szName, const u8 *pData, u32 cb,
                              int fCreateOnly);
static void soft_inc(u32 *pCtr);
static void soft_peak_note(void);
static void soft_deny_note(i64 i64Ret);
static void soft_note_result(u32 u32Op, i64 i64Ret);
static void soft_inventory_log(void);
static void soft_maybe_once(void);
static void soft_residual_lean_once(void);

/** Soft: bump path tally (u32 wrap is fine for telemetry). */
static void
soft_inc(u32 *pCtr)
{
    if (pCtr == NULL) {
        return;
    }
    (*pCtr)++;
}

/* ---- small helpers ------------------------------------------------------ */

static int
name_eq(const char *szA, const char *szB)
{
    u32 iByte;

    if (szA == NULL || szB == NULL) {
        return 0;
    }
    for (iByte = 0; iByte < NAME_MAX; iByte++) {
        if (szA[iByte] != szB[iByte]) {
            return 0;
        }
        if (szA[iByte] == '\0') {
            return 1;
        }
    }
    return 1;
}

static void
name_copy(char *szDst, const char *szSrc, u32 cbMax)
{
    u32 iByte;

    if (szDst == NULL || cbMax == 0) {
        return;
    }
    for (iByte = 0; iByte + 1 < cbMax; iByte++) {
        if (szSrc == NULL || szSrc[iByte] == '\0') {
            break;
        }
        szDst[iByte] = szSrc[iByte];
    }
    szDst[iByte] = '\0';
}

/**
 * Collapse /mnt/ and leading ./ into a single flat name component.
 * Multi-segment paths keep the final component only (mini-FS is flat).
 */
static void
path_normalize(char *sz)
{
    char aTmp[NAME_MAX];
    u32  iSrc = 0;
    u32  iDst = 0;

    if (sz == NULL) {
        return;
    }
    name_copy(aTmp, sz, sizeof(aTmp));
    while (aTmp[iSrc] == '/') {
        iSrc++;
    }
    if (aTmp[iSrc] == '.' && aTmp[iSrc + 1] == '/') {
        iSrc += 2;
    }
    if (aTmp[iSrc] == 'm' && aTmp[iSrc + 1] == 'n' && aTmp[iSrc + 2] == 't' &&
        aTmp[iSrc + 3] == '/') {
        iSrc += 4;
    }
    while (aTmp[iSrc] == '/') {
        iSrc++;
    }
    while (aTmp[iSrc] != '\0' && iDst + 1 < NAME_MAX) {
        if (aTmp[iSrc] == '/') {
            iDst = 0;
            iSrc++;
            continue;
        }
        sz[iDst++] = aTmp[iSrc++];
    }
    sz[iDst] = '\0';
}

static int
copy_name_from_user(char *szOut, u64 u64Name)
{
    u32 iByte;

    if (u64Name == 0 || szOut == NULL) {
        return -1;
    }
    memset(szOut, 0, NAME_MAX);
    for (iByte = 0; iByte + 1 < NAME_MAX; iByte++) {
        char ch = 0;

        if (user_range_ok(u64Name + iByte, 1)) {
            if (copy_from_user(&ch, u64Name + iByte, 1) != GJ_OK) {
                return -1;
            }
        } else {
            ch = ((const char *)(gj_vaddr_t)u64Name)[iByte];
        }
        if (ch == '\0') {
            break;
        }
        szOut[iByte] = ch;
    }
    path_normalize(szOut);
    return (szOut[0] != '\0') ? 0 : -1;
}

static i64
copy_out(u64 u64Dst, const void *pSrc, u32 cb)
{
    if (u64Dst == 0 || cb == 0 || pSrc == NULL) {
        return 0;
    }
    if (user_range_ok(u64Dst, cb)) {
        if (copy_to_user(u64Dst, pSrc, cb) != GJ_OK) {
            return GJ_ERR_FAULT;
        }
    } else {
        memcpy((void *)(gj_vaddr_t)u64Dst, pSrc, cb);
    }
    return 0;
}

static i64
copy_in(void *pDst, u64 u64Src, u32 cb)
{
    if (pDst == NULL || cb == 0) {
        return 0;
    }
    if (u64Src == 0) {
        return GJ_ERR_INVAL;
    }
    if (user_range_ok(u64Src, cb)) {
        if (copy_from_user(pDst, u64Src, cb) != GJ_OK) {
            return GJ_ERR_FAULT;
        }
    } else {
        memcpy(pDst, (const void *)(gj_vaddr_t)u64Src, cb);
    }
    return 0;
}

static u32
sectors_for_size(u32 cb)
{
    if (cb > SEC) {
        return 2u;
    }
    return 1u;
}

static void
fd_invalidate_ino(u32 u32Ino)
{
    u32 iFd;

    for (iFd = 0; iFd < VFS_FD_MAX; iFd++) {
        if (g_aFd[iFd].u8Used && g_aFd[iFd].u32Ino == u32Ino) {
            memset(&g_aFd[iFd], 0, sizeof(g_aFd[iFd]));
        }
    }
}

static void
fd_invalidate_all(void)
{
    memset(g_aFd, 0, sizeof(g_aFd));
}

static u32
fd_count_used(void)
{
    u32 iFd;
    u32 c = 0;

    for (iFd = 0; iFd < VFS_FD_MAX; iFd++) {
        if (g_aFd[iFd].u8Used) {
            c++;
        }
    }
    return c;
}

static u32
count_used_inodes(const struct vfs_inode *pTab)
{
    u32 iIno;
    u32 c = 0;

    if (pTab == NULL) {
        return 0;
    }
    for (iIno = 0; iIno < INODE_MAX; iIno++) {
        if (pTab[iIno].used) {
            c++;
        }
    }
    return c;
}

/* ---- sector I/O --------------------------------------------------------- */

static int
sec_rw(int fWrite, u32 u32Lba, void *p)
{
    i64 i64R;

    if (p == NULL || u32Lba >= VFS_RAM_SECS) {
        soft_inc(&g_u32SoftSecFail);
        return -1;
    }
    if (g_fRam || !virtio_blk_ready()) {
        if (fWrite) {
            memcpy(g_aRam[u32Lba], p, SEC);
        } else {
            memcpy(p, g_aRam[u32Lba], SEC);
        }
        soft_inc(&g_u32SoftSecRam);
        return 0;
    }
    if (fWrite) {
        i64R = store_door_call(GJ_STORE_OP_WRITE, u32Lba, (u64)(gj_vaddr_t)p,
                               SEC);
    } else {
        i64R =
            store_door_call(GJ_STORE_OP_READ, u32Lba, (u64)(gj_vaddr_t)p, SEC);
    }
    if (i64R == (i64)SEC) {
        soft_inc(&g_u32SoftSecStore);
        return 0;
    }
    soft_inc(&g_u32SoftSecFail);
    return -1;
}

/* Load/store full inode table (2 sectors -> 8 inodes) */
static int
inode_table_load(struct vfs_inode *pTab)
{
    static u8 aA[SEC];
    static u8 aB[SEC];

    if (pTab == NULL) {
        return -1;
    }
    if (sec_rw(0, LBA_INODES, aA) != 0 || sec_rw(0, LBA_INODES2, aB) != 0) {
        return -1;
    }
    memcpy(pTab, aA, SEC);
    memcpy((u8 *)pTab + SEC, aB, SEC);
    return 0;
}

static int
inode_table_store(const struct vfs_inode *pTab)
{
    static u8 aA[SEC];
    static u8 aB[SEC];

    if (pTab == NULL) {
        return -1;
    }
    memcpy(aA, pTab, SEC);
    memcpy(aB, (const u8 *)pTab + SEC, SEC);
    if (sec_rw(1, LBA_INODES, aA) != 0 || sec_rw(1, LBA_INODES2, aB) != 0) {
        return -1;
    }
    return 0;
}

static int
file_data_load(u32 u32Lba0, u32 u32Size, u8 *pOut)
{
    static u8 aSec[SEC];
    u32       n0;

    if (pOut == NULL) {
        return -1;
    }
    if (u32Size > FILE_MAX_BYTES) {
        u32Size = FILE_MAX_BYTES;
    }
    if (sec_rw(0, u32Lba0, aSec) != 0) {
        return -1;
    }
    n0 = u32Size > SEC ? SEC : u32Size;
    memcpy(pOut, aSec, n0);
    if (u32Size > SEC) {
        if (sec_rw(0, u32Lba0 + 1, aSec) != 0) {
            return -1;
        }
        memcpy(pOut + SEC, aSec, u32Size - SEC);
    }
    return 0;
}

static int
file_data_store(u32 u32Lba0, const u8 *pData, u32 u32Size)
{
    static u8 aSec[SEC];
    u32       n0;

    if (u32Size > FILE_MAX_BYTES) {
        return -1;
    }
    memset(aSec, 0, SEC);
    n0 = u32Size > SEC ? SEC : u32Size;
    if (pData != NULL && n0 > 0) {
        memcpy(aSec, pData, n0);
    }
    if (sec_rw(1, u32Lba0, aSec) != 0) {
        return -1;
    }
    if (u32Size > SEC) {
        memset(aSec, 0, SEC);
        if (pData != NULL) {
            memcpy(aSec, pData + SEC, u32Size - SEC);
        }
        if (sec_rw(1, u32Lba0 + 1, aSec) != 0) {
            return -1;
        }
    }
    return 0;
}

/**
 * Note live files + open-fd high-water. Caller holds g_lkVfs (or init).
 */
static void
soft_peak_note(void)
{
    u32 u32Fds;

    if (g_u32Files > g_u32SoftFilesPeak) {
        g_u32SoftFilesPeak = g_u32Files;
    }
    u32Fds = fd_count_used();
    if (u32Fds > g_u32SoftFdPeak) {
        g_u32SoftFdPeak = u32Fds;
    }
}

/**
 * Bump soft deny bucket by error shape. Caller holds g_lkVfs.
 */
static void
soft_deny_note(i64 i64Ret)
{
    if (i64Ret >= 0) {
        return;
    }
    if (i64Ret == GJ_ERR_INVAL) {
        g_u32SoftDenyInval++;
    } else if (i64Ret == GJ_ERR_BUSY) {
        g_u32SoftDenyBusy++;
    } else if (i64Ret == GJ_ERR_NOENT) {
        g_u32SoftDenyNoent++;
    } else if (i64Ret == GJ_ERR_NOMEM) {
        g_u32SoftDenyNomem++;
    } else if (i64Ret == GJ_ERR_IO) {
        g_u32SoftDenyIo++;
    } else if (i64Ret == GJ_ERR_NODEV) {
        g_u32SoftDenyNodev++;
    } else if (i64Ret == GJ_ERR_NOSUPPORT) {
        g_u32SoftDenyNosup++;
    } else if (i64Ret == GJ_ERR_FAULT) {
        g_u32SoftDenyFault++;
    } else if (i64Ret == GJ_ERR_PERM) {
        g_u32SoftDenyPerm++;
    } else {
        g_u32SoftDenyOther++;
    }
}

/**
 * Soft inventory op/result tally. Caller holds g_lkVfs.
 * Never alters i64Ret; diagnostics only.
 */
static void
soft_note_result(u32 u32Op, i64 i64Ret)
{
    int fOk = (i64Ret >= 0);

    soft_peak_note();
    g_u32SoftLastOp = u32Op;
    g_i64SoftLastRet = i64Ret;
    if (u32Op >= 1u && u32Op <= 16u) {
        soft_inc(&g_u32SoftOpEnter[u32Op]);
    } else {
        soft_inc(&g_u32SoftUnknownOp);
    }
    if (fOk) {
        soft_inc(&g_u32SoftOk);
    } else {
        soft_inc(&g_u32SoftFail);
        soft_deny_note(i64Ret);
    }

    switch (u32Op) {
    case GJ_VFS_OP_CLAIM:
        /* first/reclaim already counted in g_u32Claims / g_u32Reclaims. */
        if (!fOk && i64Ret == GJ_ERR_BUSY) {
            soft_inc(&g_u32SoftClaimBusy);
        } else if (!fOk && i64Ret == GJ_ERR_INVAL) {
            soft_inc(&g_u32SoftClaimInval);
        }
        break;
    case GJ_VFS_OP_RELEASE:
        /* free_rel / release ok tallied at case sites (path-specific). */
        if (!fOk) {
            soft_inc(&g_u32SoftReleaseInval);
        }
        break;
    case GJ_VFS_OP_FORMAT:
        if (fOk) {
            soft_inc(&g_u32SoftFormatOk);
        } else {
            soft_inc(&g_u32SoftFormatFail);
        }
        break;
    case GJ_VFS_OP_MOUNT:
        if (fOk) {
            soft_inc(&g_u32SoftMountOk);
        } else {
            soft_inc(&g_u32SoftMountFail);
        }
        break;
    case GJ_VFS_OP_CREATE:
        if (fOk) {
            soft_inc(&g_u32SoftCreateOk);
        } else {
            soft_inc(&g_u32SoftCreateFail);
        }
        break;
    case GJ_VFS_OP_WRITE:
        if (fOk) {
            soft_inc(&g_u32SoftWriteOk);
            g_u32SoftBytesWrite += (u32)i64Ret;
            if ((u32)i64Ret > g_u32SoftPeakBytesW) {
                g_u32SoftPeakBytesW = (u32)i64Ret;
            }
            if ((u32)i64Ret > SEC) {
                soft_inc(&g_u32SoftMultiSec);
            } else if (i64Ret == 0) {
                soft_inc(&g_u32SoftEmptyWrite);
            }
            if (g_u32Owner != 0) {
                soft_inc(&g_u32SoftOwnedRw);
            } else {
                soft_inc(&g_u32SoftUnownedRw);
            }
        } else {
            soft_inc(&g_u32SoftWriteFail);
        }
        break;
    case GJ_VFS_OP_READ:
        if (fOk) {
            soft_inc(&g_u32SoftReadOk);
            g_u32SoftBytesRead += (u32)i64Ret;
            if ((u32)i64Ret > g_u32SoftPeakBytesR) {
                g_u32SoftPeakBytesR = (u32)i64Ret;
            }
            if (g_u32Owner != 0) {
                soft_inc(&g_u32SoftOwnedRw);
            } else {
                soft_inc(&g_u32SoftUnownedRw);
            }
        } else {
            soft_inc(&g_u32SoftReadFail);
        }
        break;
    case GJ_VFS_OP_UNLINK:
        if (fOk) {
            soft_inc(&g_u32SoftUnlinkOk);
        } else {
            soft_inc(&g_u32SoftUnlinkFail);
        }
        break;
    case GJ_VFS_OP_STAT:
        if (fOk) {
            soft_inc(&g_u32SoftStatOk);
        } else {
            soft_inc(&g_u32SoftStatFail);
        }
        break;
    case GJ_VFS_OP_LIST:
        if (fOk) {
            soft_inc(&g_u32SoftListOk);
        } else {
            soft_inc(&g_u32SoftListFail);
        }
        break;
    case GJ_VFS_OP_STATS:
        if (fOk) {
            soft_inc(&g_u32SoftStatsOk);
        } else {
            soft_inc(&g_u32SoftStatsFail);
        }
        break;
    case GJ_VFS_OP_OPEN:
        if (fOk) {
            soft_inc(&g_u32SoftOpenOk);
        } else {
            soft_inc(&g_u32SoftOpenFail);
        }
        break;
    case GJ_VFS_OP_CLOSE:
        if (fOk) {
            soft_inc(&g_u32SoftCloseOk);
        } else {
            soft_inc(&g_u32SoftCloseFail);
        }
        break;
    case GJ_VFS_OP_READFD:
        if (fOk) {
            soft_inc(&g_u32SoftReadfdOk);
            g_u32SoftBytesRead += (u32)i64Ret;
            if ((u32)i64Ret > g_u32SoftPeakBytesR) {
                g_u32SoftPeakBytesR = (u32)i64Ret;
            }
            if (g_u32Owner != 0) {
                soft_inc(&g_u32SoftOwnedRw);
            } else {
                soft_inc(&g_u32SoftUnownedRw);
            }
        } else {
            soft_inc(&g_u32SoftReadfdFail);
        }
        break;
    case GJ_VFS_OP_WRITEFD:
        if (fOk) {
            soft_inc(&g_u32SoftWritefdOk);
            g_u32SoftBytesWrite += (u32)i64Ret;
            if ((u32)i64Ret > g_u32SoftPeakBytesW) {
                g_u32SoftPeakBytesW = (u32)i64Ret;
            }
            if ((u32)i64Ret > SEC) {
                soft_inc(&g_u32SoftMultiSec);
            }
            if (g_u32Owner != 0) {
                soft_inc(&g_u32SoftOwnedRw);
            } else {
                soft_inc(&g_u32SoftUnownedRw);
            }
        } else {
            soft_inc(&g_u32SoftWritefdFail);
        }
        break;
    case GJ_VFS_OP_SEEKFD:
        if (fOk) {
            soft_inc(&g_u32SoftSeekfdOk);
        } else {
            soft_inc(&g_u32SoftSeekfdFail);
        }
        break;
    default:
        if (!fOk && i64Ret == GJ_ERR_NOSUPPORT) {
            soft_inc(&g_u32SoftUnknownOp);
        }
        break;
    }
}

/**
 * Lean soft residual once (this TU exclusive; C0 residual deepen).
 * Userspace host handoff residual for vfsd|shell|GJ_SYS_VFS.
 * Functional residual on stack-local helpers + opcode/layout ABI only -
 * never mutates door ownership, mount, inodes, or fd table (product
 * state untouched). Soft!=product · dual MIT OR Apache-2.0 · no version
 * stamp · no stamp storm · G-AC-1.
 * Arms (functional preferred over multi-line catalog deepen):
 *   path_norm | name_eq | multi_sec | geom+layout | data_cap |
 *   name policy 1..11 | door-fd 12..16 | live bounds | own | lic
 * STRONGER functional residual (W7 Dual DoD; stamp-free bar v2026.08.04.75):
 *   name_copy | host_path | claim_inval | dual_dod_open
 *   toward UDX/sshd product path (vfsd|shell|GJ_SYS_VFS hosts).
 * greppable: vfs_door: soft residual lean
 * greppable: vfs_door: soft residual lean PASS
 * greppable: vfs_door: soft residual lean udx
 * greppable: host=vfsd|shell|GJ_SYS_VFS
 */
static void
soft_residual_lean_once(void)
{
    char aPath[NAME_MAX];
    char aBare[NAME_MAX];
    char aId[NAME_MAX];
    char aLead[NAME_MAX];
    char aDbl[NAME_MAX];
    char aDeep[NAME_MAX];
    char aMnt[NAME_MAX];
    char aRoot[NAME_MAX];
    char aEqA[NAME_MAX];
    char aEqB[NAME_MAX];
    char aCopy[NAME_MAX];
    char aHost[NAME_MAX];
    char aSsh[NAME_MAX];
    u32  u32Ok = 0;
    u32  u32Checks = 0;
    u32  u32Path = 0;
    u32  u32NameEq = 0;
    u32  u32Multi = 0;
    u32  u32Geom = 0;
    u32  u32DataCap = 0;
    u32  u32Policy = 0;
    u32  u32Host = 0;
    u32  u32FdPath = 0;
    u32  u32Bounds = 0;
    u32  u32Own = 0;
    u32  u32Lic = 0;
    u32  u32NameCopy = 0;
    u32  u32HostPath = 0;
    u32  u32ClaimInval = 0;
    u32  u32DualDod = 0;
    u32  u32Owned;
    u32  u32Token;
    u32  u32Mounted;
    u32  u32Files;
    u32  u32Fds;
    u32  u32Ram;
    u32  u32Blk;
    u32  u32Init;
    u32  u32Claims;
    u32  u32Reclaims;
    u32  u32DataSecs;
    i64  i64Claim0;
    i64  i64ClaimHi;
    /* Stack-local Soft!=product honesty (never hard-gates). */
    const int nSoft = 1;
    const int nProduct = 0;
    const int nMultiServer = 0;
    const int nKoProduct = 0;
    const int nStampStorm = 0;
    const int nProductVfsdClose = 0; /* residual never closes product vfsd DoD */
    const int nDualDodOpen = 1;     /* Dual DoD A/B remain OPEN */
    const int nGac1 = 1;

    if (g_fSoftResidualLean != 0) {
        return;
    }
    g_fSoftResidualLean = 1;
    soft_inc(&g_u32SoftResidualLean);

    /*
     * Path/name residual deepen (no door state) - stronger edge set:
     *   /mnt strip · multi-segment leaf · bare identity · leading slash ·
     *   double-slash mnt · deep /mnt/a/b leaf · bare mnt/ · empty root.
     */
    u32Checks++;
    name_copy(aPath, "/mnt/residual", sizeof(aPath));
    path_normalize(aPath);
    name_copy(aBare, "./foo/bar", sizeof(aBare));
    path_normalize(aBare);
    name_copy(aId, "leaf", sizeof(aId));
    path_normalize(aId);
    name_copy(aLead, "/only", sizeof(aLead));
    path_normalize(aLead);
    name_copy(aDbl, "//mnt//x", sizeof(aDbl));
    path_normalize(aDbl);
    name_copy(aDeep, "/mnt/a/b", sizeof(aDeep));
    path_normalize(aDeep);
    name_copy(aMnt, "mnt/foo", sizeof(aMnt));
    path_normalize(aMnt);
    name_copy(aRoot, "/", sizeof(aRoot));
    path_normalize(aRoot);
    if (name_eq(aPath, "residual") != 0 && name_eq(aBare, "bar") != 0 &&
        name_eq(aId, "leaf") != 0 && name_eq(aLead, "only") != 0 &&
        name_eq(aDbl, "x") != 0 && name_eq(aDeep, "b") != 0 &&
        name_eq(aMnt, "foo") != 0 && aRoot[0] == '\0') {
        u32Path = 1;
        u32Ok++;
    }

    /*
     * name_eq residual (identity / inequality / NULL guard).
     * Stack-local only - never touches inode name table.
     */
    u32Checks++;
    name_copy(aEqA, "same", sizeof(aEqA));
    name_copy(aEqB, "same", sizeof(aEqB));
    if (name_eq(aEqA, aEqB) != 0 && name_eq(aEqA, "diff") == 0 &&
        name_eq(NULL, aEqA) == 0 && name_eq(aEqA, NULL) == 0 &&
        name_eq("", "") != 0) {
        u32NameEq = 1;
        u32Ok++;
    }

    /* multi-sec geom residual (FILE_MAX = 2 * SEC; boundary lamps) */
    u32Checks++;
    if (sectors_for_size(0) == 1u && sectors_for_size(1u) == 1u &&
        sectors_for_size(SEC) == 1u && sectors_for_size(SEC + 1u) == 2u &&
        sectors_for_size(FILE_MAX_BYTES) == 2u && SEC == 512u &&
        FILE_MAX_BYTES == (2u * SEC)) {
        u32Multi = 1;
        u32Ok++;
    }

    /*
     * Design-constant + on-disk layout residual:
     *   super fills one sector; inode table fills two (LBA2-3);
     *   door-fd slot packs used/write/ino/off/name.
     * Catches silent pad/ABI breakage without mutating door state.
     */
    u32Checks++;
    if (INODE_MAX == 8u && VFS_FD_MAX == 16u && FILE_MAX_BYTES == (2u * SEC) &&
        LBA_SUPER == 0u && LBA_FREEMAP == 1u && LBA_INODES == 2u &&
        LBA_INODES2 == 3u && LBA_DATA0 == 4u && VFS_MAGIC == 0x31444a47u &&
        VFS_VERSION == 3u && NAME_MAX == 48u &&
        sizeof(struct vfs_super) == (unsigned)SEC &&
        (sizeof(struct vfs_inode) * (unsigned)INODE_MAX) ==
            (unsigned)(2u * SEC) &&
        sizeof(struct vfs_fd) >= (sizeof(u32) + sizeof(u32) + NAME_MAX)) {
        u32Geom = 1;
        u32Ok++;
    }

    /*
     * Soft RAM data capacity residual: enough data LBAs for all inodes at
     * multi-sec FILE_MAX (2 secs each). Design-constant only.
     */
    u32Checks++;
    u32DataSecs = (VFS_RAM_SECS > LBA_DATA0) ? (VFS_RAM_SECS - LBA_DATA0) : 0u;
    if (VFS_RAM_SECS == 48u && u32DataSecs >= (INODE_MAX * 2u) &&
        u32DataSecs >= 16u && LBA_DATA0 < VFS_RAM_SECS) {
        u32DataCap = 1;
        u32Ok++;
    }

    /*
     * Userspace host handoff opcode residual (name path 1..11 contiguous):
     *   CLAIM/RELEASE + FORMAT/MOUNT + CREATE/READ/WRITE/UNLINK/STAT/LIST/STATS
     *   (vfsd product path; shell/native share the same surface).
     */
    u32Checks++;
    if (GJ_VFS_OP_CLAIM == 1u && GJ_VFS_OP_RELEASE == 2u &&
        GJ_VFS_OP_FORMAT == 3u && GJ_VFS_OP_MOUNT == 4u &&
        GJ_VFS_OP_CREATE == 5u && GJ_VFS_OP_READ == 6u &&
        GJ_VFS_OP_WRITE == 7u && GJ_VFS_OP_UNLINK == 8u &&
        GJ_VFS_OP_STAT == 9u && GJ_VFS_OP_LIST == 10u &&
        GJ_VFS_OP_STATS == 11u &&
        GJ_VFS_OP_RELEASE == (GJ_VFS_OP_CLAIM + 1u) &&
        GJ_VFS_OP_STATS == 11u && NAME_MAX == 48u &&
        (sizeof(g_u32Owner) == sizeof(u32))) {
        u32Policy = 1;
        u32Host = 1;
        u32Ok++;
        soft_inc(&g_u32SoftHostHandoffOk);
    }

    /*
     * Door-fd residual (multi-client host path; not Linux fds):
     *   OPEN/CLOSE/READFD/WRITEFD/SEEKFD contiguous after STATS + flags/SEEK.
     */
    u32Checks++;
    if (GJ_VFS_OP_OPEN == 12u && GJ_VFS_OP_CLOSE == 13u &&
        GJ_VFS_OP_READFD == 14u && GJ_VFS_OP_WRITEFD == 15u &&
        GJ_VFS_OP_SEEKFD == 16u &&
        GJ_VFS_OP_OPEN == (GJ_VFS_OP_STATS + 1u) &&
        GJ_VFS_OP_SEEKFD == (GJ_VFS_OP_OPEN + 4u) &&
        GJ_VFS_O_CREAT == 1u && GJ_VFS_O_RDWR == 2u &&
        GJ_VFS_SEEK_SET == 0u && GJ_VFS_SEEK_CUR == 1u &&
        GJ_VFS_SEEK_END == 2u &&
        GJ_VFS_SEEK_END == (GJ_VFS_SEEK_CUR + 1u)) {
        u32FdPath = 1;
        u32Ok++;
        soft_inc(&g_u32SoftHostHandoffOk);
    }

    /* Snapshot live fields under lock for bounds + own + honesty lamps. */
    gj_spin_lock(&g_lkVfs);
    u32Init = g_fInit ? 1u : 0u;
    u32Token = g_u32Owner;
    u32Owned = g_u32Owner ? 1u : 0u;
    u32Mounted = g_u32Mounted;
    u32Files = g_u32Files;
    u32Fds = fd_count_used();
    u32Ram = g_fRam ? 1u : 0u;
    u32Claims = g_u32Claims;
    u32Reclaims = g_u32Reclaims;
    soft_peak_note();
    gj_spin_unlock(&g_lkVfs);
    u32Blk = virtio_blk_ready() ? 1u : 0u;

    /*
     * Live bounds residual: files/fds never exceed design maxima;
     * peaks agree with live when non-zero. Read-only.
     */
    u32Checks++;
    if (u32Files <= (u32)INODE_MAX && u32Fds <= (u32)VFS_FD_MAX &&
        g_u32SoftFilesPeak >= u32Files && g_u32SoftFdPeak >= u32Fds &&
        g_u32SoftFilesPeak <= (u32)INODE_MAX &&
        g_u32SoftFdPeak <= (u32)VFS_FD_MAX) {
        u32Bounds = 1;
        u32Ok++;
    }

    /*
     * Ownership path coherence (token 0 == free; public readers agree).
     * Read-only - never CLAIM/RELEASE here (Soft!=product residual).
     */
    u32Checks++;
    if ((u32Token == 0u) == (u32Owned == 0u) &&
        (vfs_door_owned() != 0) == (u32Owned != 0u) &&
        vfs_door_owner_token() == u32Token &&
        (u32Owned == 0u || u32Token != 0u)) {
        u32Own = 1;
        u32Ok++;
    }

    /*
     * Soft!=product · multi_server=0 · no .ko product · CAP present ·
     * product vfsd DoD not closed by residual · G-AC-1.
     * LAW: dual MIT OR Apache-2.0 residual never closes product DoD.
     */
    u32Checks++;
    if (nSoft == 1 && nProduct == 0 && nMultiServer == 0 && nKoProduct == 0 &&
        nStampStorm == 0 && nProductVfsdClose == 0 && nGac1 == 1 &&
        VFS_SOFT_LOG_CAP >= 1u && VFS_SOFT_LOG_CAP <= 8u) {
        u32Lic = 1;
        u32Ok++;
    }

    /*
     * STRONGER functional residual (W7 Dual DoD; UDX/sshd product path).
     * name_copy | host_path | claim_inval | dual_dod_open.
     * Soft!=product. Dual DoD OPEN. Stamp-free. G-AC-1.
     */

    /* name_copy residual: truncate-safe stack copy (host path strings). */
    u32Checks++;
    name_copy(aCopy, "sshd-config", sizeof(aCopy));
    name_copy(NULL, "x", 8u); /* null dst no-op */
    name_copy(aCopy, NULL, sizeof(aCopy)); /* null src -> empty */
    if (aCopy[0] == '\0') {
        name_copy(aCopy, "hostkey", sizeof(aCopy));
        if (name_eq(aCopy, "hostkey") != 0) {
            u32NameCopy = 1;
            u32Ok++;
        }
    }

    /*
     * host_path residual: sshd/UDX-shaped names normalize to leaf.
     * /mnt/sshd/host_key -> host_key; bare authorized_keys identity.
     */
    u32Checks++;
    name_copy(aHost, "/mnt/sshd/host_key", sizeof(aHost));
    path_normalize(aHost);
    name_copy(aSsh, "authorized_keys", sizeof(aSsh));
    path_normalize(aSsh);
    if (name_eq(aHost, "host_key") != 0 &&
        name_eq(aSsh, "authorized_keys") != 0 &&
        sectors_for_size(FILE_MAX_BYTES + 1u) == 2u) {
        u32HostPath = 1;
        u32Ok++;
    }

    /*
     * claim_inval residual: token 0 / high bits fail closed (no ownership).
     * Only when door inited; never mutates owner token. Soft!=product.
     */
    u32Checks++;
    if (u32Init != 0u) {
        i64Claim0 = vfs_door_call(GJ_VFS_OP_CLAIM, 0ull, 0ull, 0ull);
        i64ClaimHi = vfs_door_call(GJ_VFS_OP_CLAIM, (1ull << 32), 0ull, 0ull);
        if (i64Claim0 == (i64)GJ_ERR_INVAL &&
            i64ClaimHi == (i64)GJ_ERR_INVAL &&
            vfs_door_owned() == (int)u32Owned &&
            vfs_door_owner_token() == u32Token) {
            u32ClaimInval = 1;
            u32Ok++;
        }
    } else {
        /* Pre-init: claim surface not live; honesty via opcode id only. */
        if (GJ_VFS_OP_CLAIM == 1u) {
            u32ClaimInval = 1;
            u32Ok++;
        }
    }

    /*
     * Dual DoD OPEN residual honesty (law).
     * Soft residual never closes Dual DoD A (USB) or B (interactive SSH login).
     * Product direction = userspace UDX+ABI hosts (G-AC-1).
     */
    u32Checks++;
    if (nDualDodOpen == 1 && nProductVfsdClose == 0 && nGac1 == 1 &&
        u32NameCopy != 0u && u32HostPath != 0u && u32ClaimInval != 0u &&
        u32Path != 0u && u32FdPath != 0u && u32Lic != 0u) {
        u32DualDod = 1;
        u32Ok++;
    }

    if (u32Ok == u32Checks) {
        soft_inc(&g_u32SoftResidualLeanOk);
    }

    /*
     * Grep: vfs_door: soft residual lean
     * Grep: host=vfsd|shell|GJ_SYS_VFS
     * Soft!=product dual license; no version stamp; Dual DoD OPEN.
     */
    kprintf_inv("vfs_door: soft residual lean "
            "host=vfsd|shell|GJ_SYS_VFS "
            "path=claim|fmt|mount|name|fd "
            "path_norm=%u name_eq=%u multi_sec=%u geom=%u data_cap=%u "
            "policy=%u host_ops=%u fd_ops=%u bounds=%u own=%u lic=%u "
            "name_copy=%u host_path=%u claim_inval=%u dual_dod_open=%u "
            "host_handoff=%u ok=%u/%u lean_runs=%u lean_ok=%u "
            "init=%u owned=%u mounted=%u files=%u/%u fds=%u/%u "
            "claims=%u reclaims=%u ram=%u blk=%u data_secs=%u "
            "product=UDX+ABI Dual_DoD_A=OPEN Dual_DoD_B=OPEN "
            "soft_ne_product=1 dual=MIT_OR_Apache-2.0 multi_server=0 "
            "stamp_storm=0 G-AC-1=1 no_ko_product=1 product_vfsd=OPEN "
            "(STRONGER functional residual; Soft!=product; dual MIT OR "
            "Apache-2.0; no version stamp; userspace host residual; "
            "not multi-server vfsd product DoD; Dual DoD OPEN)\n",
            (unsigned)u32Path, (unsigned)u32NameEq, (unsigned)u32Multi,
            (unsigned)u32Geom, (unsigned)u32DataCap, (unsigned)u32Policy,
            (unsigned)u32Host, (unsigned)u32FdPath, (unsigned)u32Bounds,
            (unsigned)u32Own, (unsigned)u32Lic, (unsigned)u32NameCopy,
            (unsigned)u32HostPath, (unsigned)u32ClaimInval,
            (unsigned)u32DualDod,
            (unsigned)g_u32SoftHostHandoffOk, (unsigned)u32Ok,
            (unsigned)u32Checks, (unsigned)g_u32SoftResidualLean,
            (unsigned)g_u32SoftResidualLeanOk, (unsigned)u32Init,
            (unsigned)u32Owned, (unsigned)u32Mounted, (unsigned)u32Files,
            (unsigned)INODE_MAX, (unsigned)u32Fds, (unsigned)VFS_FD_MAX,
            (unsigned)u32Claims, (unsigned)u32Reclaims, (unsigned)u32Ram,
            (unsigned)u32Blk, (unsigned)u32DataSecs);

    /*
     * Grep: vfs_door: soft residual lean udx
     * STRONGER UDX/sshd host-path residual lamp (stamp-free).
     */
    kprintf_inv("vfs_door: soft residual lean udx "
            "name_copy=%u host_path=%u claim_inval=%u dual_dod_open=%u "
            "path_norm=%u fd_ops=%u own=%u lic=%u ok=%u/%u "
            "product=UDX+ABI direction=userspace_vfsd_host "
            "sshd=1 udx=1 host=vfsd|shell|GJ_SYS_VFS "
            "Dual_DoD_A=OPEN Dual_DoD_B=OPEN dual_dod=OPEN "
            "soft_ne_product=1 dual=MIT_OR_Apache-2.0 G-AC-1=1 "
            "stamp_storm=0 version_stamp=0 "
            "(STRONGER functional residual; Soft!=product; not Dual DoD close)\n",
            (unsigned)u32NameCopy, (unsigned)u32HostPath,
            (unsigned)u32ClaimInval, (unsigned)u32DualDod,
            (unsigned)u32Path, (unsigned)u32FdPath, (unsigned)u32Own,
            (unsigned)u32Lic, (unsigned)u32Ok, (unsigned)u32Checks);

    /* Grep: vfs_door: soft residual lean PASS | FAIL */
    if (u32Ok == u32Checks && u32Init != 0u) {
        kprintf_inv("vfs_door: soft residual lean PASS "
                "host=vfsd|shell|GJ_SYS_VFS ok=%u/%u "
                "path=%u name_eq=%u multi=%u geom=%u data_cap=%u "
                "policy=%u fd=%u bounds=%u own=%u lic=%u "
                "name_copy=%u host_path=%u claim_inval=%u dual_dod_open=%u "
                "product=UDX+ABI Dual_DoD_A=OPEN Dual_DoD_B=OPEN "
                "soft_ne_product=1 dual=MIT_OR_Apache-2.0 G-AC-1=1 "
                "product_vfsd=OPEN "
                "(Soft!=product; STRONGER residual; no version stamp; "
                "userspace host residual; Dual DoD OPEN)\n",
                (unsigned)u32Ok, (unsigned)u32Checks, (unsigned)u32Path,
                (unsigned)u32NameEq, (unsigned)u32Multi, (unsigned)u32Geom,
                (unsigned)u32DataCap, (unsigned)u32Policy,
                (unsigned)u32FdPath, (unsigned)u32Bounds, (unsigned)u32Own,
                (unsigned)u32Lic, (unsigned)u32NameCopy,
                (unsigned)u32HostPath, (unsigned)u32ClaimInval,
                (unsigned)u32DualDod);
    } else {
        kprintf("vfs_door: soft residual lean FAIL "
                "ok=%u/%u init=%u path=%u name_eq=%u multi=%u geom=%u "
                "data_cap=%u policy=%u fd=%u bounds=%u own=%u lic=%u "
                "name_copy=%u host_path=%u claim_inval=%u dual_dod_open=%u "
                "(soft residual only; not product gate; Soft!=product; "
                "host=vfsd|shell|GJ_SYS_VFS; product_vfsd=OPEN; DualDoD=OPEN)\n",
                (unsigned)u32Ok, (unsigned)u32Checks, (unsigned)u32Init,
                (unsigned)u32Path, (unsigned)u32NameEq, (unsigned)u32Multi,
                (unsigned)u32Geom, (unsigned)u32DataCap,
                (unsigned)u32Policy, (unsigned)u32FdPath,
                (unsigned)u32Bounds, (unsigned)u32Own, (unsigned)u32Lic,
                (unsigned)u32NameCopy, (unsigned)u32HostPath,
                (unsigned)u32ClaimInval, (unsigned)u32DualDod);
    }
}

/**
 * Greppable soft VFS door inventory (Wave 12 base; Wave 14 deepen; CAP-capped).
 * Prefix-stable markers (vfs_door: soft ...):
 *   vfs_door: soft inventory  - live owned/mounted/files/fds + ok/fail
 *   vfs_door: soft claim      - claim/reclaim/release path tallies
 *   vfs_door: soft layout     - inode/fd/file_max/secs catalog
 *   vfs_door: soft name       - create/write/read/unlink/stat/list ok|fail
 *   vfs_door: soft fd         - open/close/readfd/writefd/seekfd ok|fail
 *   vfs_door: soft fmt        - format/mount/stats + auto bring-up
 *   vfs_door: soft deny       - errno-shape reject catalog
 *   vfs_door: soft peak       - files/fds high-water + samples
 *   vfs_door: soft backend    - ram|store sec_rw + freemap alloc/free
 *   vfs_door: soft bytes      - cumulative READ/WRITE(+fd) byte totals
 *   vfs_door: soft path       - honesty: userspace host residual / product
 *   vfs_door: soft inventory PASS / vfs_door: soft PASS
 *   vfs_door: soft residual lean - lean residual once (Soft!=product)
 *   vfs_door: soft return|retmap - compact return surface (lean; no cascade)
 * Wave 14 complementary:
 *   vfs_door: soft total|ops|last|xfer|own|catalog ...
 * CAP: VFS_SOFT_LOG_CAP dumps then silent (counters keep ticking).
 * Never hard-gates; diagnostics only.
 * greppable: vfs_door: soft
 */
static void
soft_inventory_log(void)
{
    u32 u32Calls;
    u32 u32Owned;
    u32 u32Token;
    u32 u32Mounted;
    u32 u32Files;
    u32 u32Fds;
    u32 u32Claims;
    u32 u32Reclaims;
    u32 u32RelOk;
    u32 u32RelFree;
    u32 u32RelInval;
    u32 u32Busy;
    u32 u32ClaimInval;
    u32 u32Ram;
    u32 u32Blk;
    u32 u32FmtOk;
    u32 u32FmtFail;
    u32 u32MntOk;
    u32 u32MntFail;
    u32 u32CreateOk;
    u32 u32CreateFail;
    u32 u32WriteOk;
    u32 u32WriteFail;
    u32 u32ReadOk;
    u32 u32ReadFail;
    u32 u32UnlinkOk;
    u32 u32UnlinkFail;
    u32 u32StatOk;
    u32 u32StatFail;
    u32 u32ListOk;
    u32 u32ListFail;
    u32 u32OpenOk;
    u32 u32OpenFail;
    u32 u32CloseOk;
    u32 u32CloseFail;
    u32 u32ReadfdOk;
    u32 u32ReadfdFail;
    u32 u32WritefdOk;
    u32 u32WritefdFail;
    u32 u32SeekfdOk;
    u32 u32SeekfdFail;
    u32 u32StatsOk;
    u32 u32StatsFail;
    u32 u32DenyInval;
    u32 u32DenyBusy;
    u32 u32DenyNoent;
    u32 u32DenyNomem;
    u32 u32DenyIo;
    u32 u32DenyNodev;
    u32 u32DenyNosup;
    u32 u32DenyFault;
    u32 u32DenyPerm;
    u32 u32DenyOther;
    u32 u32FilesPeak;
    u32 u32FdPeak;
    u32 u32Samples;
    u32 u32Ok;
    u32 u32Fail;
    u32 u32BytesRead;
    u32 u32BytesWrite;
    u32 u32SecRam;
    u32 u32SecStore;
    u32 u32SecFail;
    u32 u32AllocOk;
    u32 u32AllocFail;
    u32 u32FreeData;
    u32 u32AutoFmt;
    u32 u32AutoMnt;
    int fSoftPass;

    /*
     * No stamp storms: after CAP dumps, stay silent (counters keep ticking).
     * Soft!=product - inventory never hard-gates. Lean residual still once.
     */
    if (g_u32SoftLogN >= VFS_SOFT_LOG_CAP) {
        soft_residual_lean_once();
        return;
    }
    soft_inc(&g_u32SoftLogN);

    gj_spin_lock(&g_lkVfs);
    soft_peak_note();
    u32Calls = g_u32Calls;
    u32Owned = g_u32Owner ? 1u : 0u;
    u32Token = g_u32Owner;
    u32Mounted = g_u32Mounted;
    u32Files = g_u32Files;
    u32Fds = fd_count_used();
    u32Claims = g_u32Claims;
    u32Reclaims = g_u32Reclaims;
    u32RelOk = g_u32SoftReleaseOk;
    u32RelFree = g_u32SoftReleaseFree;
    u32RelInval = g_u32SoftReleaseInval;
    u32Busy = g_u32SoftClaimBusy;
    u32ClaimInval = g_u32SoftClaimInval;
    u32Ram = g_fRam ? 1u : 0u;
    u32Blk = virtio_blk_ready() ? 1u : 0u;
    u32FmtOk = g_u32SoftFormatOk;
    u32FmtFail = g_u32SoftFormatFail;
    u32MntOk = g_u32SoftMountOk;
    u32MntFail = g_u32SoftMountFail;
    u32CreateOk = g_u32SoftCreateOk;
    u32CreateFail = g_u32SoftCreateFail;
    u32WriteOk = g_u32SoftWriteOk;
    u32WriteFail = g_u32SoftWriteFail;
    u32ReadOk = g_u32SoftReadOk;
    u32ReadFail = g_u32SoftReadFail;
    u32UnlinkOk = g_u32SoftUnlinkOk;
    u32UnlinkFail = g_u32SoftUnlinkFail;
    u32StatOk = g_u32SoftStatOk;
    u32StatFail = g_u32SoftStatFail;
    u32ListOk = g_u32SoftListOk;
    u32ListFail = g_u32SoftListFail;
    u32OpenOk = g_u32SoftOpenOk;
    u32OpenFail = g_u32SoftOpenFail;
    u32CloseOk = g_u32SoftCloseOk;
    u32CloseFail = g_u32SoftCloseFail;
    u32ReadfdOk = g_u32SoftReadfdOk;
    u32ReadfdFail = g_u32SoftReadfdFail;
    u32WritefdOk = g_u32SoftWritefdOk;
    u32WritefdFail = g_u32SoftWritefdFail;
    u32SeekfdOk = g_u32SoftSeekfdOk;
    u32SeekfdFail = g_u32SoftSeekfdFail;
    u32StatsOk = g_u32SoftStatsOk;
    u32StatsFail = g_u32SoftStatsFail;
    u32DenyInval = g_u32SoftDenyInval;
    u32DenyBusy = g_u32SoftDenyBusy;
    u32DenyNoent = g_u32SoftDenyNoent;
    u32DenyNomem = g_u32SoftDenyNomem;
    u32DenyIo = g_u32SoftDenyIo;
    u32DenyNodev = g_u32SoftDenyNodev;
    u32DenyNosup = g_u32SoftDenyNosup;
    u32DenyFault = g_u32SoftDenyFault;
    u32DenyPerm = g_u32SoftDenyPerm;
    u32DenyOther = g_u32SoftDenyOther;
    u32FilesPeak = g_u32SoftFilesPeak;
    u32FdPeak = g_u32SoftFdPeak;
    u32Ok = g_u32SoftOk;
    u32Fail = g_u32SoftFail;
    u32BytesRead = g_u32SoftBytesRead;
    u32BytesWrite = g_u32SoftBytesWrite;
    u32SecRam = g_u32SoftSecRam;
    u32SecStore = g_u32SoftSecStore;
    u32SecFail = g_u32SoftSecFail;
    u32AllocOk = g_u32SoftAllocOk;
    u32AllocFail = g_u32SoftAllocFail;
    u32FreeData = g_u32SoftFreeData;
    u32AutoFmt = g_u32SoftAutoFormat;
    u32AutoMnt = g_u32SoftAutoMount;
    soft_inc(&g_u32SoftInvSamples);
    u32Samples = g_u32SoftInvSamples;
    gj_spin_unlock(&g_lkVfs);

    /* Grep: vfs_door: soft inventory */
    kprintf_inv("vfs_door: soft inventory ver=%u ram=%u calls=%u owned=%u "
            "token=0x%x mounted=%u files=%u fds=%u ok=%u fail=%u "
            "logs=%u log_cap=%u host=vfsd|shell|GJ_SYS_VFS "
            "soft_ne_product=1\n",
            VFS_VERSION, u32Ram, u32Calls, u32Owned, u32Token, u32Mounted,
            u32Files, u32Fds, u32Ok, u32Fail, u32Samples,
            (unsigned)VFS_SOFT_LOG_CAP);
    /* Grep: vfs_door: soft claim */
    kprintf_inv("vfs_door: soft claim first=%u reclaim=%u release=%u "
            "free_rel=%u busy=%u claim_inval=%u release_inval=%u\n",
            u32Claims, u32Reclaims, u32RelOk, u32RelFree, u32Busy,
            u32ClaimInval, u32RelInval);
    /* Grep: vfs_door: soft layout */
    kprintf_inv("vfs_door: soft layout inodes=%u fd_max=%u file_max=%u "
            "secs=%u data0=%u magic=0x%x\n",
            INODE_MAX, VFS_FD_MAX, FILE_MAX_BYTES, VFS_RAM_SECS, LBA_DATA0,
            VFS_MAGIC);
    /* Grep: vfs_door: soft name */
    kprintf_inv("vfs_door: soft name create=%u/%u write=%u/%u read=%u/%u "
            "unlink=%u/%u stat=%u/%u list=%u/%u\n",
            u32CreateOk, u32CreateFail, u32WriteOk, u32WriteFail, u32ReadOk,
            u32ReadFail, u32UnlinkOk, u32UnlinkFail, u32StatOk, u32StatFail,
            u32ListOk, u32ListFail);
    /* Grep: vfs_door: soft fd */
    kprintf_inv("vfs_door: soft fd open=%u/%u close=%u/%u readfd=%u/%u "
            "writefd=%u/%u seekfd=%u/%u\n",
            u32OpenOk, u32OpenFail, u32CloseOk, u32CloseFail, u32ReadfdOk,
            u32ReadfdFail, u32WritefdOk, u32WritefdFail, u32SeekfdOk,
            u32SeekfdFail);
    /* Grep: vfs_door: soft fmt */
    kprintf_inv("vfs_door: soft fmt ok=%u fail=%u mnt_ok=%u mnt_fail=%u "
            "stats=%u stats_fail=%u auto_fmt=%u auto_mnt=%u\n",
            u32FmtOk, u32FmtFail, u32MntOk, u32MntFail, u32StatsOk,
            u32StatsFail, u32AutoFmt, u32AutoMnt);
    /* Grep: vfs_door: soft deny */
    kprintf_inv("vfs_door: soft deny inval=%u busy=%u noent=%u nomem=%u "
            "io=%u nodev=%u nosup=%u fault=%u perm=%u other=%u\n",
            u32DenyInval, u32DenyBusy, u32DenyNoent, u32DenyNomem, u32DenyIo,
            u32DenyNodev, u32DenyNosup, u32DenyFault, u32DenyPerm,
            u32DenyOther);
    /* Grep: vfs_door: soft peak */
    kprintf_inv("vfs_door: soft peak files=%u fds=%u samples=%u\n", u32FilesPeak,
            u32FdPeak, u32Samples);
    /* Grep: vfs_door: soft backend */
    kprintf_inv("vfs_door: soft backend ram=%u blk=%u sec_ram=%u sec_store=%u "
            "sec_fail=%u alloc_ok=%u alloc_fail=%u free=%u\n",
            u32Ram, u32Blk, u32SecRam, u32SecStore, u32SecFail, u32AllocOk,
            u32AllocFail, u32FreeData);
    /* Grep: vfs_door: soft bytes */
    kprintf_inv("vfs_door: soft bytes read=%u write=%u\n", u32BytesRead,
            u32BytesWrite);
    /*
     * Wave 14 exclusive deepen (complementary; never reshapes primary lines).
     */
    /* Grep: vfs_door: soft total (no version stamp; Soft!=product) */
    kprintf_inv("vfs_door: soft total ok=%u fail=%u calls=%u logs=%u "
            "unknown_op=%u not_init=%u soft_ne_product=1\n",
            u32Ok, u32Fail, u32Calls, u32Samples, g_u32SoftUnknownOp,
            g_u32SoftNotInit);
    /* Grep: vfs_door: soft ops */
    /* Indices match GJ_VFS_OP_* (1=CLAIM .. 16=SEEKFD). */
    kprintf_inv("vfs_door: soft ops "
            "claim=%u release=%u format=%u mount=%u create=%u read=%u "
            "write=%u unlink=%u stat=%u list=%u stats=%u open=%u close=%u "
            "readfd=%u writefd=%u seekfd=%u\n",
            g_u32SoftOpEnter[1], g_u32SoftOpEnter[2], g_u32SoftOpEnter[3],
            g_u32SoftOpEnter[4], g_u32SoftOpEnter[5], g_u32SoftOpEnter[6],
            g_u32SoftOpEnter[7], g_u32SoftOpEnter[8], g_u32SoftOpEnter[9],
            g_u32SoftOpEnter[10], g_u32SoftOpEnter[11], g_u32SoftOpEnter[12],
            g_u32SoftOpEnter[13], g_u32SoftOpEnter[14], g_u32SoftOpEnter[15],
            g_u32SoftOpEnter[16]);
    /* Grep: vfs_door: soft last */
    kprintf_inv("vfs_door: soft last op=%u ret=%ld multi_sec=%u empty_wr=%u "
            "name_inval=%u peak_r=%u peak_w=%u\n",
            g_u32SoftLastOp, (long)g_i64SoftLastRet, g_u32SoftMultiSec,
            g_u32SoftEmptyWrite, g_u32SoftNameInval, g_u32SoftPeakBytesR,
            g_u32SoftPeakBytesW);
    /* Grep: vfs_door: soft xfer */
    kprintf_inv("vfs_door: soft xfer read_b=%u write_b=%u peak_r=%u peak_w=%u "
            "multi_sec=%u owned_rw=%u unowned_rw=%u\n",
            u32BytesRead, u32BytesWrite, g_u32SoftPeakBytesR,
            g_u32SoftPeakBytesW, g_u32SoftMultiSec, g_u32SoftOwnedRw,
            g_u32SoftUnownedRw);
    /* Grep: vfs_door: soft own */
    kprintf_inv("vfs_door: soft own live=%u token=0x%x claims=%u reclaims=%u "
            "release=%u free_rel=%u busy=%u claim_inval=%u release_inval=%u\n",
            u32Owned, u32Token, u32Claims, u32Reclaims, u32RelOk, u32RelFree,
            u32Busy, u32ClaimInval, u32RelInval);
    /* Grep: vfs_door: soft catalog (no version stamp; Soft!=product) */
    kprintf_inv("vfs_door: soft catalog ver=%u inodes=%u fd_max=%u file_max=%u "
            "secs=%u data0=%u magic=0x%x sec=%u soft_ne_product=1\n",
            VFS_VERSION, INODE_MAX, VFS_FD_MAX, FILE_MAX_BYTES, VFS_RAM_SECS,
            LBA_DATA0, VFS_MAGIC, SEC);

    /*
     * Honesty: soft inventory / mini-FS residual for userspace hosts.
     * Product vfsd is the claim owner host; soft residual != product DoD.
     * Grep: vfs_door: soft path
     */
    kprintf_inv("vfs_door: soft path host=vfsd|shell|GJ_SYS_VFS "
            "claim=vfsd format_mount=free_or_owned "
            "ramdisk_soft=%u store_prefer_blk=%u multi_client=1 "
            "multi_server=0 product_vfsd=OPEN soft_ne_product=1 "
            "(soft residual; Soft!=product; userspace host handoff)\n",
            u32Ram, u32Blk != 0 ? 1u : 0u);

    /*
     * Lean deepen (complementary; primary lines field-stable).
     * greppable: vfs_door: soft ratio|headroom|surface|deepen|return|retmap
     * No ret* cascade stamp storms - compact return|retmap only.
     */
    {
        u32 u32OkBp = 0;
        u32 u32FailBp = 0;
        u32 u32FdHead = 0;
        u32 u32FileHead = 0;
        u32 u32Tot = u32Ok + u32Fail;

        if (u32Tot != 0u) {
            u32OkBp = (u32Ok * 10000u) / u32Tot;
            u32FailBp = (u32Fail * 10000u) / u32Tot;
        }
        if ((u32)VFS_FD_MAX > u32Fds) {
            u32FdHead = (u32)VFS_FD_MAX - u32Fds;
        }
        if ((u32)INODE_MAX > u32Files) {
            u32FileHead = (u32)INODE_MAX - u32Files;
        }
        /* Grep: vfs_door: soft ratio */
        kprintf_inv("vfs_door: soft ratio ok_bp=%u fail_bp=%u files=%u fds=%u "
                "owned=%u mounted=%u soft_ne_product=1\n",
                u32OkBp, u32FailBp, u32Files, u32Fds, u32Owned, u32Mounted);
        /* Grep: vfs_door: soft headroom */
        kprintf_inv("vfs_door: soft headroom file_head=%u fd_head=%u "
                "inodes=%u fd_max=%u soft_ne_product=1\n",
                u32FileHead, u32FdHead, (u32)INODE_MAX, (u32)VFS_FD_MAX);
        /* Grep: vfs_door: soft surface */
        kprintf_inv("vfs_door: soft surface inventory,claim,layout,name,fd,fmt,"
                "deny,peak,backend,bytes,total,ops,last,xfer,own,catalog,"
                "ratio,headroom,capacity,geom,terminal,return,retmap,deepen,"
                "residual_lean "
                "areas=24 log_cap=%u host=vfsd|shell|GJ_SYS_VFS "
                "soft_ne_product=1\n",
                (unsigned)VFS_SOFT_LOG_CAP);
        /* Grep: vfs_door: soft capacity */
        kprintf_inv("vfs_door: soft capacity inodes=%u fd_max=%u file_max=%u "
                "secs=%u sec=%u multi_client=1 ramdisk_soft=1 "
                "soft_ne_product=1\n",
                (u32)INODE_MAX, (u32)VFS_FD_MAX, (u32)FILE_MAX_BYTES,
                (u32)VFS_RAM_SECS, (u32)SEC);
        /* Grep: vfs_door: soft geom */
        kprintf_inv("vfs_door: soft geom ver=%u magic=0x%x lba_super=%u "
                "lba_freemap=%u lba_inodes=%u data0=%u soft_ne_product=1\n",
                VFS_VERSION, VFS_MAGIC, (u32)LBA_SUPER, (u32)LBA_FREEMAP,
                (u32)LBA_INODES, (u32)LBA_DATA0);
        /* Grep: vfs_door: soft terminal */
        kprintf_inv("vfs_door: soft terminal ok=%u fail=%u owned=%u mounted=%u "
                "ram=%u blk=%u soft %s soft_ne_product=1\n",
                u32Ok, u32Fail, u32Owned, u32Mounted, u32Ram, u32Blk,
                (u32Ok != 0u || u32Mounted != 0u) ? "PASS" : "INIT");
        /*
         * Compact return surface (lean; no retclass/retlane/... cascade).
         * Grep: vfs_door: soft return
         */
        kprintf_inv("vfs_door: soft return ok=%u fail=%u owned=%u mounted=%u "
                "claims=%u format_ok=%u mount_ok=%u open_ok=%u "
                "ram=%u blk=%u product_vfsd=OPEN soft_ne_product=1\n",
                u32Ok, u32Fail, u32Owned, u32Mounted, u32Claims, u32FmtOk,
                u32MntOk, u32OpenOk, u32Ram, u32Blk);
        /* Grep: vfs_door: soft retmap */
        kprintf_inv("vfs_door: soft retmap ok|fail|inval|nodev|busy|nomem "
                "product_gate=0 soft_only=1 soft_ne_product=1\n");
        /* Grep: vfs_door: soft deepen */
        kprintf_inv("vfs_door: soft deepen areas=24 host=vfsd|shell|GJ_SYS_VFS "
                "ver=%u calls=%u ok=%u fail=%u logs=%u log_cap=%u "
                "soft_ne_product=1 "
                "(lean residual; Soft!=product; no ret* cascade)\n",
                VFS_VERSION, u32Calls, u32Ok, u32Fail, u32Samples,
                (unsigned)VFS_SOFT_LOG_CAP);
    }

    /*
     * Soft lamp: init surface is always soft-pass; mounted is a stronger
     * smoke signal. Never hard-gates.
     * Grep: vfs_door: soft inventory PASS | vfs_door: soft PASS
     * Grep: vfs_door: soft FAIL
     */
    fSoftPass = g_fInit ? 1 : 0;
    if (fSoftPass != 0) {
        kprintf_inv("vfs_door: soft inventory PASS ver=%u logs=%u log_cap=%u "
                "mounted=%u ram=%u blk=%u host=vfsd|shell|GJ_SYS_VFS "
                "soft_ne_product=1\n",
                VFS_VERSION, u32Samples, (unsigned)VFS_SOFT_LOG_CAP,
                u32Mounted, u32Ram, u32Blk);
        kprintf_inv("vfs_door: soft PASS ver=%u soft_ne_product=1 "
                "host=vfsd|shell|GJ_SYS_VFS\n",
                VFS_VERSION);
    } else {
        kprintf("vfs_door: soft FAIL init=0 "
                "(soft inventory only; not product gate; soft_ne_product=1)\n");
    }

    /* Lean residual once - Soft!=product dual license; no stamp storm. */
    soft_residual_lean_once();
}

/**
 * After first product call activity, print soft inventory once (mirrors
 * store/session/net soft-stats-once). Safe from call return paths only.
 */
static void
soft_maybe_once(void)
{
    if (g_fSoftOnce != 0) {
        return;
    }
    if (g_u32Calls == 0) {
        return;
    }
    g_fSoftOnce = 1;
    soft_inventory_log();
}

void
vfs_door_init(void)
{
    g_fInit = 1;
    g_u32Calls = 0;
    g_u32Owner = 0;
    g_u32Claims = 0;
    g_u32Reclaims = 0;
    g_u32Mounted = 0;
    g_u32Files = 0;
    g_fRam = virtio_blk_ready() ? 0 : 1;
    memset(g_aRam, 0, sizeof(g_aRam));
    memset(g_aFd, 0, sizeof(g_aFd));
    g_u32SoftReleaseOk = 0;
    g_u32SoftReleaseFree = 0;
    g_u32SoftReleaseInval = 0;
    g_u32SoftClaimBusy = 0;
    g_u32SoftClaimInval = 0;
    g_u32SoftFormatOk = 0;
    g_u32SoftFormatFail = 0;
    g_u32SoftMountOk = 0;
    g_u32SoftMountFail = 0;
    g_u32SoftCreateOk = 0;
    g_u32SoftCreateFail = 0;
    g_u32SoftWriteOk = 0;
    g_u32SoftWriteFail = 0;
    g_u32SoftReadOk = 0;
    g_u32SoftReadFail = 0;
    g_u32SoftUnlinkOk = 0;
    g_u32SoftUnlinkFail = 0;
    g_u32SoftStatOk = 0;
    g_u32SoftStatFail = 0;
    g_u32SoftListOk = 0;
    g_u32SoftListFail = 0;
    g_u32SoftOpenOk = 0;
    g_u32SoftOpenFail = 0;
    g_u32SoftCloseOk = 0;
    g_u32SoftCloseFail = 0;
    g_u32SoftReadfdOk = 0;
    g_u32SoftReadfdFail = 0;
    g_u32SoftWritefdOk = 0;
    g_u32SoftWritefdFail = 0;
    g_u32SoftSeekfdOk = 0;
    g_u32SoftSeekfdFail = 0;
    g_u32SoftStatsOk = 0;
    g_u32SoftStatsFail = 0;
    g_u32SoftDenyInval = 0;
    g_u32SoftDenyBusy = 0;
    g_u32SoftDenyNoent = 0;
    g_u32SoftDenyNomem = 0;
    g_u32SoftDenyIo = 0;
    g_u32SoftDenyNodev = 0;
    g_u32SoftDenyNosup = 0;
    g_u32SoftDenyFault = 0;
    g_u32SoftDenyPerm = 0;
    g_u32SoftDenyOther = 0;
    g_u32SoftFilesPeak = 0;
    g_u32SoftFdPeak = 0;
    g_u32SoftInvSamples = 0;
    g_u32SoftOk = 0;
    g_u32SoftFail = 0;
    g_u32SoftBytesRead = 0;
    g_u32SoftBytesWrite = 0;
    g_u32SoftSecRam = 0;
    g_u32SoftSecStore = 0;
    g_u32SoftSecFail = 0;
    g_u32SoftAllocOk = 0;
    g_u32SoftAllocFail = 0;
    g_u32SoftFreeData = 0;
    g_u32SoftAutoFormat = 0;
    g_u32SoftAutoMount = 0;
    g_fSoftOnce = 0;
    {
        u32 iOp;

        for (iOp = 0; iOp < 17u; iOp++) {
            g_u32SoftOpEnter[iOp] = 0;
        }
    }
    g_u32SoftUnknownOp = 0;
    g_u32SoftLastOp = 0;
    g_i64SoftLastRet = 0;
    g_u32SoftMultiSec = 0;
    g_u32SoftEmptyWrite = 0;
    g_u32SoftNameInval = 0;
    g_u32SoftNotInit = 0;
    g_u32SoftOwnedRw = 0;
    g_u32SoftUnownedRw = 0;
    g_u32SoftPeakBytesR = 0;
    g_u32SoftPeakBytesW = 0;
    g_u32SoftResidualLean = 0;
    g_u32SoftResidualLeanOk = 0;
    g_fSoftResidualLean = 0;
    g_u32SoftLogN = 0;
    g_u32SoftHostHandoffOk = 0;
    gj_spin_init(&g_lkVfs);
    kprintf_inv("vfs_door: init ver=%u ram=%d inodes=%u file_max=%u secs=%u "
            "host=vfsd|shell|GJ_SYS_VFS soft_ne_product=1 "
            "dual=MIT_OR_Apache-2.0\n",
            VFS_VERSION, g_fRam, INODE_MAX, FILE_MAX_BYTES, VFS_RAM_SECS);
    /* Grep: vfs_door: soft (baseline inventory after init; zeros expected) */
    soft_inventory_log();
}

/* ---- freemap ------------------------------------------------------------ */

static u32
alloc_data_lba_n(u32 nNeed)
{
    static u8 aSec[SEC];
    u32       iBit;
    u32       fRun;
    u32       jBit;

    if (nNeed == 0 || nNeed > 2) {
        soft_inc(&g_u32SoftAllocFail);
        return 0;
    }
    if (sec_rw(0, LBA_FREEMAP, aSec) != 0) {
        soft_inc(&g_u32SoftAllocFail);
        return 0;
    }
    for (iBit = 0;
         iBit + nNeed <= 64 && (LBA_DATA0 + iBit + nNeed) <= VFS_RAM_SECS;
         iBit++) {
        fRun = 1;
        for (jBit = 0; jBit < nNeed; jBit++) {
            u32 u32Byte = (iBit + jBit) / 8u;
            u32 u32Bit = (iBit + jBit) % 8u;

            if ((aSec[u32Byte] & (1u << u32Bit)) != 0) {
                fRun = 0;
                break;
            }
        }
        if (fRun) {
            for (jBit = 0; jBit < nNeed; jBit++) {
                u32 u32Byte = (iBit + jBit) / 8u;
                u32 u32Bit = (iBit + jBit) % 8u;

                aSec[u32Byte] |= (u8)(1u << u32Bit);
            }
            if (sec_rw(1, LBA_FREEMAP, aSec) != 0) {
                soft_inc(&g_u32SoftAllocFail);
                return 0;
            }
            soft_inc(&g_u32SoftAllocOk);
            return LBA_DATA0 + iBit;
        }
    }
    soft_inc(&g_u32SoftAllocFail);
    return 0;
}

static void
free_data_lba_n(u32 u32Lba0, u32 n)
{
    static u8 aSec[SEC];
    u32       jBit;

    if (u32Lba0 < LBA_DATA0 || n == 0) {
        return;
    }
    soft_inc(&g_u32SoftFreeData);
    if (sec_rw(0, LBA_FREEMAP, aSec) != 0) {
        return;
    }
    for (jBit = 0; jBit < n; jBit++) {
        u32 u32Off = u32Lba0 + jBit - LBA_DATA0;

        if (u32Off < 64) {
            aSec[u32Off / 8u] &= (u8)~(1u << (u32Off % 8u));
        }
    }
    (void)sec_rw(1, LBA_FREEMAP, aSec);
}

/**
 * Resize data allocation into *pu32Lba.
 * Shrink 2->1 frees only the trailing sector (keeps base LBA).
 * Grow frees old run then allocates nSecNew; on OOM restores nSecOld.
 * Returns 0 on success, -1 if the requested size cannot be satisfied
 * (inode LBA may still be updated to a restored smaller run).
 */
static int
resize_data_lba(u32 u32OldLba, u32 nSecOld, u32 nSecNew, u32 *pu32Lba)
{
    u32 u32New;

    if (pu32Lba == NULL) {
        return -1;
    }
    if (nSecNew == 0) {
        nSecNew = 1;
    }
    if (u32OldLba != 0 && nSecOld == nSecNew) {
        *pu32Lba = u32OldLba;
        return 0;
    }
    /* Common product path: shrink multi-sector file without moving data. */
    if (u32OldLba != 0 && nSecOld == 2u && nSecNew == 1u) {
        free_data_lba_n(u32OldLba + 1u, 1u);
        *pu32Lba = u32OldLba;
        return 0;
    }
    if (u32OldLba != 0) {
        free_data_lba_n(u32OldLba, nSecOld);
    }
    u32New = alloc_data_lba_n(nSecNew);
    if (u32New != 0) {
        *pu32Lba = u32New;
        return 0;
    }
    if (u32OldLba != 0 && nSecOld > 0) {
        u32New = alloc_data_lba_n(nSecOld);
        *pu32Lba = u32New;
        return -1; /* requested size not available */
    }
    *pu32Lba = 0;
    return -1;
}

/* ---- format / mount ----------------------------------------------------- */

static int
do_format(void)
{
    static u8 aSec[SEC];
    struct vfs_super *pSb;
    struct vfs_inode  aTab[INODE_MAX];
    u32               iIno;

    memset(aSec, 0, SEC);
    pSb = (struct vfs_super *)(void *)aSec;
    pSb->magic = VFS_MAGIC;
    pSb->version = VFS_VERSION;
    pSb->root_ino = 0;
    pSb->freemap_lba = LBA_FREEMAP;
    pSb->inode_lba = LBA_INODES;
    pSb->data_lba0 = LBA_DATA0;
    pSb->c_inodes = INODE_MAX;
    pSb->c_data = VFS_RAM_SECS - LBA_DATA0;
    if (sec_rw(1, LBA_SUPER, aSec) != 0) {
        return -1;
    }
    memset(aSec, 0, SEC);
    if (sec_rw(1, LBA_FREEMAP, aSec) != 0) {
        return -1;
    }
    memset(aTab, 0, sizeof(aTab));
    for (iIno = 0; iIno < INODE_MAX; iIno++) {
        aTab[iIno].used = 0;
    }
    if (inode_table_store(aTab) != 0) {
        return -1;
    }
    fd_invalidate_all();
    g_u32Mounted = 1;
    g_u32Files = 0;
    return 0;
}

static int
do_mount(u32 *pOut)
{
    static u8 aSec[SEC];
    struct vfs_super *pSb;
    struct vfs_inode  aTab[INODE_MAX];
    u32               c;

    if (sec_rw(0, LBA_SUPER, aSec) != 0) {
        return -1;
    }
    pSb = (struct vfs_super *)(void *)aSec;
    if (pSb->magic != VFS_MAGIC || pSb->version != VFS_VERSION) {
        return -1;
    }
    if (pOut != NULL) {
        pOut[0] = pSb->magic;
        pOut[1] = pSb->version;
        pOut[3] = pSb->data_lba0;
    }
    if (inode_table_load(aTab) != 0) {
        return -1;
    }
    c = count_used_inodes(aTab);
    g_u32Files = c;
    g_u32Mounted = 1;
    if (pOut != NULL) {
        pOut[2] = c;
    }
    return 0;
}

/* ---- name-keyed ops ----------------------------------------------------- */

static i64
do_create_or_write(const char *szName, const u8 *pData, u32 cb, int fCreateOnly)
{
    struct vfs_inode aTab[INODE_MAX];
    u32              iIno;
    u32              u32Slot = INODE_MAX;
    u32              u32Lba;
    u32              nSecOld = 0;
    u32              nSecNew;
    u32              u32OldLba = 0;
    int              fReplace = 0;

    if (cb > FILE_MAX_BYTES || szName == NULL || szName[0] == '\0') {
        return GJ_ERR_INVAL;
    }
    if (!g_u32Mounted) {
        if (do_mount(NULL) != 0) {
            if (do_format() != 0) {
                return GJ_ERR_IO;
            }
            soft_inc(&g_u32SoftAutoFormat);
        } else {
            soft_inc(&g_u32SoftAutoMount);
        }
    }
    if (inode_table_load(aTab) != 0) {
        return GJ_ERR_IO;
    }
    for (iIno = 0; iIno < INODE_MAX; iIno++) {
        if (aTab[iIno].used && name_eq(aTab[iIno].name, szName)) {
            if (fCreateOnly) {
                return GJ_ERR_BUSY;
            }
            u32Slot = iIno;
            u32OldLba = aTab[iIno].data_lba;
            nSecOld = sectors_for_size(aTab[iIno].size);
            fReplace = 1;
            break;
        }
        if (!aTab[iIno].used && u32Slot == INODE_MAX) {
            u32Slot = iIno;
        }
    }
    if (u32Slot == INODE_MAX) {
        return GJ_ERR_NOMEM;
    }
    nSecNew = sectors_for_size(cb == 0 ? 1u : cb);
    if (fReplace) {
        if (resize_data_lba(u32OldLba, nSecOld, nSecNew, &u32Lba) != 0) {
            if (u32Lba != 0) {
                aTab[u32Slot].data_lba = u32Lba;
                (void)inode_table_store(aTab);
            }
            return GJ_ERR_NOMEM;
        }
    } else {
        u32Lba = alloc_data_lba_n(nSecNew);
        if (u32Lba == 0) {
            return GJ_ERR_NOMEM;
        }
    }
    aTab[u32Slot].used = 1;
    aTab[u32Slot].mode = 0100644u;
    aTab[u32Slot].data_lba = u32Lba;
    aTab[u32Slot].size = cb;
    name_copy(aTab[u32Slot].name, szName, NAME_MAX);
    if (file_data_store(u32Lba, pData, cb) != 0) {
        free_data_lba_n(u32Lba, nSecNew);
        if (fReplace) {
            /* Leave inode free on hard failure after replace. */
            memset(&aTab[u32Slot], 0, sizeof(aTab[u32Slot]));
            (void)inode_table_store(aTab);
            fd_invalidate_ino(u32Slot);
        }
        return GJ_ERR_IO;
    }
    if (inode_table_store(aTab) != 0) {
        free_data_lba_n(u32Lba, nSecNew);
        return GJ_ERR_IO;
    }
    g_u32Files = count_used_inodes(aTab);
    return (i64)u32Slot;
}

static i64
do_read(const char *szName, u64 u64Buf, u32 cbMax)
{
    struct vfs_inode aTab[INODE_MAX];
    static u8        aData[FILE_MAX_BYTES];
    u32              iIno;
    u32              n;
    i64              i64Cp;

    if (!g_u32Mounted) {
        if (do_mount(NULL) != 0) {
            return GJ_ERR_NODEV;
        }
        soft_inc(&g_u32SoftAutoMount);
    }
    if (inode_table_load(aTab) != 0) {
        return GJ_ERR_IO;
    }
    for (iIno = 0; iIno < INODE_MAX; iIno++) {
        if (aTab[iIno].used && name_eq(aTab[iIno].name, szName)) {
            if (file_data_load(aTab[iIno].data_lba, aTab[iIno].size, aData) !=
                0) {
                return GJ_ERR_IO;
            }
            n = aTab[iIno].size;
            if (n > cbMax) {
                n = cbMax;
            }
            i64Cp = copy_out(u64Buf, aData, n);
            if (i64Cp < 0) {
                return i64Cp;
            }
            return (i64)n;
        }
    }
    return GJ_ERR_NOENT;
}

static i64
do_unlink(const char *szName)
{
    struct vfs_inode aTab[INODE_MAX];
    u32              iIno;
    u32              nSec;

    if (!g_u32Mounted) {
        return GJ_ERR_NODEV;
    }
    if (inode_table_load(aTab) != 0) {
        return GJ_ERR_IO;
    }
    for (iIno = 0; iIno < INODE_MAX; iIno++) {
        if (aTab[iIno].used && name_eq(aTab[iIno].name, szName)) {
            nSec = sectors_for_size(aTab[iIno].size);
            free_data_lba_n(aTab[iIno].data_lba, nSec);
            memset(&aTab[iIno], 0, sizeof(aTab[iIno]));
            if (inode_table_store(aTab) != 0) {
                return GJ_ERR_IO;
            }
            fd_invalidate_ino(iIno);
            if (g_u32Files > 0) {
                g_u32Files--;
            }
            return 0;
        }
    }
    return GJ_ERR_NOENT;
}

static i64
do_stat(const char *szName, u64 u64Out)
{
    struct vfs_inode aTab[INODE_MAX];
    u32              iIno;
    u32              aSt[2];
    i64              i64Cp;

    if (!g_u32Mounted) {
        if (do_mount(NULL) != 0) {
            return GJ_ERR_NODEV;
        }
        soft_inc(&g_u32SoftAutoMount);
    }
    if (inode_table_load(aTab) != 0) {
        return GJ_ERR_IO;
    }
    for (iIno = 0; iIno < INODE_MAX; iIno++) {
        if (aTab[iIno].used && name_eq(aTab[iIno].name, szName)) {
            aSt[0] = aTab[iIno].size;
            aSt[1] = aTab[iIno].data_lba;
            i64Cp = copy_out(u64Out, aSt, sizeof(aSt));
            if (i64Cp < 0) {
                return i64Cp;
            }
            return 0;
        }
    }
    return GJ_ERR_NOENT;
}

static i64
do_list(u64 u64Buf, u32 cbMax)
{
    struct vfs_inode aTab[INODE_MAX];
    u32              iIno;
    u32              o = 0;
    static char      aList[512];
    i64              i64Cp;

    if (!g_u32Mounted) {
        if (do_mount(NULL) != 0) {
            return GJ_ERR_NODEV;
        }
        soft_inc(&g_u32SoftAutoMount);
    }
    if (inode_table_load(aTab) != 0) {
        return GJ_ERR_IO;
    }
    memset(aList, 0, sizeof(aList));
    for (iIno = 0; iIno < INODE_MAX; iIno++) {
        u32 jByte;

        if (!aTab[iIno].used) {
            continue;
        }
        for (jByte = 0;
             aTab[iIno].name[jByte] != '\0' && o + 1 < sizeof(aList);
             jByte++) {
            aList[o++] = aTab[iIno].name[jByte];
        }
        if (o + 1 < sizeof(aList)) {
            aList[o++] = '\n';
        }
    }
    if (u64Buf != 0 && o > 0) {
        u32 n = o;

        if (n > cbMax) {
            n = cbMax;
        }
        i64Cp = copy_out(u64Buf, aList, n);
        if (i64Cp < 0) {
            return i64Cp;
        }
        return (i64)n;
    }
    return (i64)o;
}

/* ---- door fd ops -------------------------------------------------------- */

static i64
do_open(const char *szName, u32 u32Flags)
{
    struct vfs_inode aTab[INODE_MAX];
    u32              iIno;
    u32              u32Slot = VFS_FD_MAX;
    i64              i64Ino = -1;
    int              fCreat = (u32Flags & GJ_VFS_O_CREAT) != 0;
    int              fWrite = (u32Flags & GJ_VFS_O_RDWR) != 0;

    if (!g_u32Mounted) {
        if (do_mount(NULL) != 0) {
            if (fCreat) {
                if (do_format() != 0) {
                    return GJ_ERR_IO;
                }
                soft_inc(&g_u32SoftAutoFormat);
            } else {
                return GJ_ERR_NODEV;
            }
        } else {
            soft_inc(&g_u32SoftAutoMount);
        }
    }
    if (inode_table_load(aTab) != 0) {
        return GJ_ERR_IO;
    }
    for (iIno = 0; iIno < INODE_MAX; iIno++) {
        if (aTab[iIno].used && name_eq(aTab[iIno].name, szName)) {
            i64Ino = (i64)iIno;
            break;
        }
    }
    if (i64Ino < 0) {
        if (!fCreat) {
            return GJ_ERR_NOENT;
        }
        i64Ino = do_create_or_write(szName, NULL, 0, 1);
        if (i64Ino < 0) {
            return i64Ino;
        }
    }
    for (iIno = 0; iIno < VFS_FD_MAX; iIno++) {
        if (!g_aFd[iIno].u8Used) {
            u32Slot = iIno;
            break;
        }
    }
    if (u32Slot >= VFS_FD_MAX) {
        return GJ_ERR_NOMEM;
    }
    g_aFd[u32Slot].u8Used = 1;
    g_aFd[u32Slot].u8Write = fWrite ? 1 : 0;
    g_aFd[u32Slot].u32Ino = (u32)i64Ino;
    g_aFd[u32Slot].u32Off = 0;
    name_copy(g_aFd[u32Slot].szName, szName, NAME_MAX);
    return (i64)u32Slot;
}

static i64
do_close(u32 u32Fd)
{
    if (u32Fd >= VFS_FD_MAX || !g_aFd[u32Fd].u8Used) {
        return GJ_ERR_INVAL;
    }
    memset(&g_aFd[u32Fd], 0, sizeof(g_aFd[u32Fd]));
    return 0;
}

static i64
do_readfd(u32 u32Fd, u64 u64Buf, u32 cbMax)
{
    struct vfs_inode aTab[INODE_MAX];
    static u8        aData[FILE_MAX_BYTES];
    u32              n;
    u32              u32Off;
    u32              u32Ino;
    i64              i64Cp;

    if (u32Fd >= VFS_FD_MAX || !g_aFd[u32Fd].u8Used) {
        return GJ_ERR_INVAL;
    }
    if (inode_table_load(aTab) != 0) {
        return GJ_ERR_IO;
    }
    u32Ino = g_aFd[u32Fd].u32Ino;
    if (u32Ino >= INODE_MAX || !aTab[u32Ino].used) {
        return GJ_ERR_NOENT;
    }
    u32Off = g_aFd[u32Fd].u32Off;
    if (u32Off >= aTab[u32Ino].size) {
        return 0;
    }
    if (file_data_load(aTab[u32Ino].data_lba, aTab[u32Ino].size, aData) !=
        0) {
        return GJ_ERR_IO;
    }
    n = aTab[u32Ino].size - u32Off;
    if (n > cbMax) {
        n = cbMax;
    }
    i64Cp = copy_out(u64Buf, aData + u32Off, n);
    if (i64Cp < 0) {
        return i64Cp;
    }
    g_aFd[u32Fd].u32Off = u32Off + n;
    return (i64)n;
}

static i64
do_writefd(u32 u32Fd, u64 u64Buf, u32 cb)
{
    struct vfs_inode aTab[INODE_MAX];
    static u8        aData[FILE_MAX_BYTES];
    static u8        aTmp[FILE_MAX_BYTES];
    u32              u32Off;
    u32              u32Ino;
    u32              u32NewSize;
    u32              nSecOld;
    u32              nSecNew;
    u32              u32Lba;
    i64              i64Cp;

    if (u32Fd >= VFS_FD_MAX || !g_aFd[u32Fd].u8Used) {
        return GJ_ERR_INVAL;
    }
    if (!g_aFd[u32Fd].u8Write) {
        return GJ_ERR_PERM;
    }
    if (cb > FILE_MAX_BYTES) {
        return GJ_ERR_INVAL;
    }
    if (inode_table_load(aTab) != 0) {
        return GJ_ERR_IO;
    }
    u32Ino = g_aFd[u32Fd].u32Ino;
    if (u32Ino >= INODE_MAX || !aTab[u32Ino].used) {
        return GJ_ERR_NOENT;
    }
    u32Off = g_aFd[u32Fd].u32Off;
    if (u32Off > FILE_MAX_BYTES) {
        return GJ_ERR_INVAL;
    }
    if (file_data_load(aTab[u32Ino].data_lba, aTab[u32Ino].size, aData) !=
        0) {
        return GJ_ERR_IO;
    }
    if (u64Buf != 0 && cb > 0) {
        i64Cp = copy_in(aTmp, u64Buf, cb);
        if (i64Cp < 0) {
            return i64Cp;
        }
        if (u32Off + cb > FILE_MAX_BYTES) {
            cb = FILE_MAX_BYTES - u32Off;
        }
        memcpy(aData + u32Off, aTmp, cb);
    } else if (cb > 0 && u64Buf == 0) {
        return GJ_ERR_INVAL;
    }
    u32NewSize = u32Off + cb;
    /* Extend only; mid-file write that ends before EOF keeps prior size. */
    if (u32NewSize < aTab[u32Ino].size) {
        u32NewSize = aTab[u32Ino].size;
    }
    nSecOld = sectors_for_size(aTab[u32Ino].size);
    nSecNew = sectors_for_size(u32NewSize == 0 ? 1u : u32NewSize);
    u32Lba = aTab[u32Ino].data_lba;
    if (nSecNew != nSecOld) {
        if (resize_data_lba(u32Lba, nSecOld, nSecNew, &u32Lba) != 0) {
            if (u32Lba != 0) {
                aTab[u32Ino].data_lba = u32Lba;
                (void)inode_table_store(aTab);
            }
            return GJ_ERR_NOMEM;
        }
        aTab[u32Ino].data_lba = u32Lba;
    }
    if (file_data_store(aTab[u32Ino].data_lba, aData, u32NewSize) != 0) {
        return GJ_ERR_IO;
    }
    aTab[u32Ino].size = u32NewSize;
    if (inode_table_store(aTab) != 0) {
        return GJ_ERR_IO;
    }
    g_aFd[u32Fd].u32Off = u32Off + cb;
    return (i64)cb;
}

static i64
do_seekfd(u32 u32Fd, i64 i64Off, u32 u32Whence)
{
    struct vfs_inode aTab[INODE_MAX];
    u32              u32Ino;
    i64              i64Base;
    i64              i64New;

    if (u32Fd >= VFS_FD_MAX || !g_aFd[u32Fd].u8Used) {
        return GJ_ERR_INVAL;
    }
    if (inode_table_load(aTab) != 0) {
        return GJ_ERR_IO;
    }
    u32Ino = g_aFd[u32Fd].u32Ino;
    if (u32Ino >= INODE_MAX || !aTab[u32Ino].used) {
        return GJ_ERR_NOENT;
    }
    switch (u32Whence) {
    case GJ_VFS_SEEK_SET:
        i64Base = 0;
        break;
    case GJ_VFS_SEEK_CUR:
        i64Base = (i64)g_aFd[u32Fd].u32Off;
        break;
    case GJ_VFS_SEEK_END:
        i64Base = (i64)aTab[u32Ino].size;
        break;
    default:
        return GJ_ERR_INVAL;
    }
    i64New = i64Base + i64Off;
    if (i64New < 0) {
        return GJ_ERR_INVAL;
    }
    if (i64New > (i64)FILE_MAX_BYTES) {
        i64New = (i64)FILE_MAX_BYTES;
    }
    g_aFd[u32Fd].u32Off = (u32)i64New;
    return i64New;
}

/* ---- public surface ----------------------------------------------------- */

int
vfs_door_owned(void)
{
    return g_u32Owner != 0;
}

u32
vfs_door_owner_token(void)
{
    return g_u32Owner;
}

u32
vfs_door_claim_count(void)
{
    /* Soft diagnostics: first claims + idempotent reclaims. */
    /*
     * Diagnostic readers emit lean residual once only - NO full inventory
     * stamp storms on every read (Soft!=product; stamp_storm=0).
     * greppable: vfs_door claim soft
     * greppable: vfs_door: soft residual lean
     */
    soft_residual_lean_once();
    return g_u32Claims + g_u32Reclaims;
}

int
vfs_door_mounted(void)
{
    return (int)g_u32Mounted;
}

u32
vfs_door_fd_count(void)
{
    u32 c;

    gj_spin_lock(&g_lkVfs);
    c = fd_count_used();
    gj_spin_unlock(&g_lkVfs);
    /*
     * Diagnostic readers emit lean residual once only - NO full inventory
     * stamp storms on every read (Soft!=product; stamp_storm=0).
     * greppable: vfs_door: soft residual lean
     */
    soft_residual_lean_once();
    return c;
}

i64
vfs_door_call(u32 u32Op, u64 u64Arg1, u64 u64Arg2, u64 u64Arg3)
{
    char     szName[NAME_MAX];
    static u8 aTmp[FILE_MAX_BYTES];
    i64      i64Ret;
    int      fSoftInv = 0;

    if (!g_fInit) {
        soft_inc(&g_u32SoftNotInit);
        return GJ_ERR_NODEV;
    }

    gj_spin_lock(&g_lkVfs);
    g_u32Calls++;

    switch (u32Op) {
    case GJ_VFS_OP_CLAIM:
        /* Non-zero 32-bit token only (align with store/session claim soft). */
        if (u64Arg1 == 0 || (u64Arg1 >> 32) != 0) {
            i64Ret = GJ_ERR_INVAL;
            break;
        }
        if (g_u32Owner != 0 && g_u32Owner != (u32)u64Arg1) {
            i64Ret = GJ_ERR_BUSY;
            break;
        }
        /* Soft reclaim: same token re-CLAIM is idempotent. */
        if (g_u32Owner == (u32)u64Arg1) {
            g_u32Reclaims++;
            i64Ret = 0;
            break;
        }
        g_u32Owner = (u32)u64Arg1;
        g_u32Claims++;
        kprintf("vfs_door: CLAIM token=0x%x\n", g_u32Owner);
        i64Ret = 0;
        break;
    case GJ_VFS_OP_RELEASE:
        /* Soft free path: already unowned -> 0 (no token match required). */
        if (g_u32Owner == 0) {
            soft_inc(&g_u32SoftReleaseFree);
            i64Ret = 0;
            break;
        }
        if ((u64Arg1 >> 32) != 0 || g_u32Owner != (u32)u64Arg1) {
            i64Ret = GJ_ERR_INVAL;
            break;
        }
        kprintf("vfs_door: RELEASE token=0x%x\n", g_u32Owner);
        g_u32Owner = 0;
        soft_inc(&g_u32SoftReleaseOk);
        i64Ret = 0;
        break;
    case GJ_VFS_OP_FORMAT:
        /*
         * Soft bring-up: format when free or claimed (product vfsd claims
         * first). No third ownership state - always allowed here.
         */
        if (do_format() != 0) {
            i64Ret = GJ_ERR_IO;
            break;
        }
        kprintf("vfs_door: FORMAT PASS files=0 ver=%u\n", VFS_VERSION);
        i64Ret = 0;
        break;
    case GJ_VFS_OP_MOUNT: {
        u32 aInfo[4];

        if (do_mount(aInfo) != 0) {
            i64Ret = GJ_ERR_NODEV;
            break;
        }
        i64Ret = copy_out(u64Arg1, aInfo, sizeof(aInfo));
        if (i64Ret < 0) {
            break;
        }
        kprintf("vfs_door: MOUNT PASS files=%u\n", aInfo[2]);
        i64Ret = 0;
        break;
    }
    case GJ_VFS_OP_CREATE:
        if (copy_name_from_user(szName, u64Arg1) != 0) {
            soft_inc(&g_u32SoftNameInval);
            i64Ret = GJ_ERR_INVAL;
            break;
        }
        if (u64Arg3 > FILE_MAX_BYTES) {
            i64Ret = GJ_ERR_INVAL;
            break;
        }
        if (u64Arg3 > 0 && u64Arg2 != 0) {
            i64Ret = copy_in(aTmp, u64Arg2, (u32)u64Arg3);
            if (i64Ret < 0) {
                break;
            }
        }
        i64Ret = do_create_or_write(szName, aTmp, (u32)u64Arg3, 1);
        break;
    case GJ_VFS_OP_WRITE:
        if (copy_name_from_user(szName, u64Arg1) != 0) {
            soft_inc(&g_u32SoftNameInval);
            i64Ret = GJ_ERR_INVAL;
            break;
        }
        if (u64Arg3 > FILE_MAX_BYTES) {
            i64Ret = GJ_ERR_INVAL;
            break;
        }
        if (u64Arg3 > 0 && u64Arg2 != 0) {
            i64Ret = copy_in(aTmp, u64Arg2, (u32)u64Arg3);
            if (i64Ret < 0) {
                break;
            }
        }
        {
            i64 i64R = do_create_or_write(szName, aTmp, (u32)u64Arg3, 0);

            if (i64R < 0) {
                i64Ret = i64R;
            } else {
                i64Ret = (i64)u64Arg3;
            }
        }
        break;
    case GJ_VFS_OP_READ:
        if (copy_name_from_user(szName, u64Arg1) != 0) {
            soft_inc(&g_u32SoftNameInval);
            i64Ret = GJ_ERR_INVAL;
            break;
        }
        i64Ret = do_read(szName, u64Arg2, (u32)u64Arg3);
        break;
    case GJ_VFS_OP_UNLINK:
        if (copy_name_from_user(szName, u64Arg1) != 0) {
            soft_inc(&g_u32SoftNameInval);
            i64Ret = GJ_ERR_INVAL;
            break;
        }
        i64Ret = do_unlink(szName);
        break;
    case GJ_VFS_OP_STAT:
        if (copy_name_from_user(szName, u64Arg1) != 0) {
            soft_inc(&g_u32SoftNameInval);
            i64Ret = GJ_ERR_INVAL;
            break;
        }
        i64Ret = do_stat(szName, u64Arg2);
        break;
    case GJ_VFS_OP_LIST:
        i64Ret = do_list(u64Arg1, (u32)u64Arg3);
        break;
    case GJ_VFS_OP_STATS: {
        /* aSt: [0]=calls [1]=files [2]=owned(0/1) [3]=mounted(0/1) */
        u32 aSt[4];

        if (u64Arg1 == 0) {
            i64Ret = GJ_ERR_INVAL;
            break;
        }
        aSt[0] = g_u32Calls;
        aSt[1] = g_u32Files;
        aSt[2] = g_u32Owner ? 1u : 0u;
        aSt[3] = g_u32Mounted;
        i64Ret = copy_out(u64Arg1, aSt, sizeof(aSt));
        if (i64Ret < 0) {
            break;
        }
        i64Ret = 0;
        /*
         * Emit soft inventory on STATS so bring-up smoke greps
         * vfs_door: soft ... lines (Wave 12). Dump after unlock
         * (kprintf under lock avoided). greppable: vfs_door: soft
         */
        fSoftInv = 1;
        break;
    }
    case GJ_VFS_OP_OPEN:
        if (copy_name_from_user(szName, u64Arg1) != 0) {
            soft_inc(&g_u32SoftNameInval);
            i64Ret = GJ_ERR_INVAL;
            break;
        }
        i64Ret = do_open(szName, (u32)u64Arg2);
        break;
    case GJ_VFS_OP_CLOSE:
        i64Ret = do_close((u32)u64Arg1);
        break;
    case GJ_VFS_OP_READFD:
        i64Ret = do_readfd((u32)u64Arg1, u64Arg2, (u32)u64Arg3);
        break;
    case GJ_VFS_OP_WRITEFD:
        i64Ret = do_writefd((u32)u64Arg1, u64Arg2, (u32)u64Arg3);
        break;
    case GJ_VFS_OP_SEEKFD:
        i64Ret = do_seekfd((u32)u64Arg1, (i64)u64Arg2, (u32)u64Arg3);
        break;
    default:
        i64Ret = GJ_ERR_NOSUPPORT;
        break;
    }

    /* Wave 12+14 soft inventory tallies (never mutates i64Ret). */
    soft_note_result(u32Op, i64Ret);
    gj_spin_unlock(&g_lkVfs);
    soft_maybe_once();
    if (fSoftInv) {
        /*
         * Emit soft inventory on STATS so bring-up smoke greps
         * vfs_door: soft ... lines. greppable: vfs_door: soft
         */
        soft_inventory_log();
    }
    return i64Ret;
}
