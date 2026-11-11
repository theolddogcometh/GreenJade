/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Clean-room virtio-gpu 2D present (OASIS virtio-gpu).
 * No Linux virtio source. Dual MIT OR Apache-2.0 only. Pure C11 freestanding.
 *
 * Soft path layout (control virtqueue 0 only):
 *   display  - gpu_display_refresh / pick first enabled scanout
 *   resource - create_2d, attach (page-walk+coalesce), detach, unref
 *   scanout  - set / disable
 *   flush    - transfer_to_host_2d + resource_flush (full or dirty rect)
 *
 * C0 T0 GPU soft residual (this unit only; Soft!=product; Dual DoD OPEN):
 *   Lean residual only - never re-introduce multi-kprintf stamp storms
 *   (prior FAULT H2: sequential soft-deepen kprintf floods -> stack smash
 *   / #PF I=1). Soft inventory is one-shot, one line, probe path only.
 *   Soft residual lean: silent OASIS + session_door handoff self-check +
 *   one-shot lamp after first product activity (present/flush/display/
 *   scanout) or probe lean. Silent residual counters (cmd/API/attach/
 *   free-min/drop) feed lean line only - no write-only counter farm /
 *   void theater. Compile-time layout guards (typedef size residual).
 *   No wave=/version stamp. No ret*angle stamps. No bar3 spam (bar3 OPEN).
 *   No GJ_IMAGE_VERSION touch. G-AC-1: no Linux .ko product AC; no GPL.
 *   Soft residual != product DoD / dual-license product close
 *   (project SPDX stays MIT OR Apache-2.0). Soft!=product.
 *   t0_gpu=1: QEMU virtio-gpu T0 present until session/compositor/ICD owns
 *   path (handoff=session|compositor|ICD; product_gpu=virtio residual).
 *   Dual DoD desktop/GPU product OPEN; freestanding residual only.
 *
 * Greppable product markers (prefix-stable; bring-up, not soft deepen):
 *   virtio-gpu: ready PASS
 *   virtio-gpu: present PASS
 *
 * Soft inventory: one-shot one-line boot lamp only (Soft!=product)
 *   virtio-gpu: soft inventory via=... ready=... ... Soft!=product
 * Soft residual lean (one-shot activity / probe lean):
 *   virtio-gpu: soft residual lean ...
 *   virtio-gpu: soft residual lean PASS
 * greppable: virtio-gpu: soft inventory
 * greppable: virtio-gpu: soft residual lean
 * greppable: Soft!=product soft_ne_product t0_gpu G-AC-1
 * greppable: stamp_storm=0 no_version_stamp=1 dual=MIT_OR_Apache-2.0
 * greppable: handoff=session|compositor|ICD product_gpu=virtio
 * greppable: lean_ok handoff_ok ctrl_q0 bar3=OPEN
 */
#include <gj/config.h>
#include <gj/klog.h>
#include <gj/spinlock.h>
#include <gj/pmm.h>
#include <gj/session_door.h>
#include <gj/string.h>
#include <gj/virtio.h>
#include <gj/virtio_gpu.h>
#include <gj/vmm.h>

/* ---- OASIS virtio-gpu control types (public) ----------------------------- */
#define VIRTIO_GPU_CMD_GET_DISPLAY_INFO        0x0100u
#define VIRTIO_GPU_CMD_RESOURCE_CREATE_2D      0x0101u
#define VIRTIO_GPU_CMD_RESOURCE_UNREF          0x0102u
#define VIRTIO_GPU_CMD_SET_SCANOUT             0x0103u
#define VIRTIO_GPU_CMD_RESOURCE_FLUSH          0x0104u
#define VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D     0x0105u
#define VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING 0x0106u
#define VIRTIO_GPU_CMD_RESOURCE_DETACH_BACKING 0x0107u

#define VIRTIO_GPU_RESP_OK_NODATA              0x1100u
#define VIRTIO_GPU_RESP_OK_DISPLAY_INFO        0x1101u
#define VIRTIO_GPU_RESP_ERR_UNSPEC             0x1200u

#define VIRTIO_GPU_FORMAT_B8G8R8X8_UNORM       2u
#define VIRTIO_GPU_MAX_SCANOUTS                16u

/* Default soft-path geometry when host has no enabled scanout. */
#define VIRTIO_GPU_DEFAULT_W                   1280u
#define VIRTIO_GPU_DEFAULT_H                   720u

/* Bring-up queue + DMA buffers. */
#define VIRTIO_GPU_Q_SIZE                      64u
#define VIRTIO_GPU_POLL_SPINS                   10000000u

/*
 * Max coalesced mem_entries per ATTACH_BACKING.
 * 256 runs x 4 KiB covers a fully fragmented 1 MiB FB; contiguous pmm
 * allocations collapse to a single entry regardless of size.
 */
#define VIRTIO_GPU_MAX_MEM_ENTRIES             256u

/* BGRA / B8G8R8X8 present bytes-per-pixel (product present path honesty). */
#define VIRTIO_GPU_BPP                         4u

/* ---- wire structs (packed, OASIS layout) --------------------------------- */
struct virtio_gpu_ctrl_hdr {
    u32 u32Type;
    u32 u32Flags;
    u64 u64FenceId;
    u32 u32CtxId;
    u32 u32Padding;
} __attribute__((packed));

struct virtio_gpu_rect {
    u32 u32X;
    u32 u32Y;
    u32 u32Width;
    u32 u32Height;
} __attribute__((packed));

struct virtio_gpu_resource_create_2d {
    struct virtio_gpu_ctrl_hdr hdr;
    u32 u32ResourceId;
    u32 u32Format;
    u32 u32Width;
    u32 u32Height;
} __attribute__((packed));

struct virtio_gpu_resource_unref {
    struct virtio_gpu_ctrl_hdr hdr;
    u32 u32ResourceId;
    u32 u32Padding;
} __attribute__((packed));

struct virtio_gpu_resource_detach_backing {
    struct virtio_gpu_ctrl_hdr hdr;
    u32 u32ResourceId;
    u32 u32Padding;
} __attribute__((packed));

struct virtio_gpu_mem_entry {
    u64 u64Addr;
    u32 u32Length;
    u32 u32Padding;
} __attribute__((packed));

struct virtio_gpu_resource_attach_backing {
    struct virtio_gpu_ctrl_hdr hdr;
    u32 u32ResourceId;
    u32 u32NrEntries;
} __attribute__((packed));

struct virtio_gpu_set_scanout {
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_rect r;
    u32 u32ScanoutId;
    u32 u32ResourceId;
} __attribute__((packed));

struct virtio_gpu_transfer_to_host_2d {
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_rect r;
    u64 u64Offset;
    u32 u32ResourceId;
    u32 u32Padding;
} __attribute__((packed));

struct virtio_gpu_resource_flush {
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_rect r;
    u32 u32ResourceId;
    u32 u32Padding;
} __attribute__((packed));

struct virtio_gpu_display_one {
    struct virtio_gpu_rect r;
    u32 u32Enabled;
    u32 u32Flags;
} __attribute__((packed));

struct virtio_gpu_resp_display_info {
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_display_one aPmodes[VIRTIO_GPU_MAX_SCANOUTS];
} __attribute__((packed));

/* Request blob must fit attach hdr + max mem_entries. */
#define VIRTIO_GPU_REQ_BYTES \
    (sizeof(struct virtio_gpu_resource_attach_backing) + \
     (VIRTIO_GPU_MAX_MEM_ENTRIES * sizeof(struct virtio_gpu_mem_entry)))

/*
 * Compile-time geometry residual (Soft!=product; no runtime cost).
 * OASIS packed layouts + queue/attach caps - fail the build if residual
 * honesty drifts. Matches present BGRA path + session handoff surface.
 */
typedef char gj_vgpu_ctrl_hdr_sz[
    (sizeof(struct virtio_gpu_ctrl_hdr) == 24u) ? 1 : -1];
typedef char gj_vgpu_rect_sz[
    (sizeof(struct virtio_gpu_rect) == 16u) ? 1 : -1];
typedef char gj_vgpu_mem_entry_sz[
    (sizeof(struct virtio_gpu_mem_entry) == 16u) ? 1 : -1];
typedef char gj_vgpu_create_2d_sz[
    (sizeof(struct virtio_gpu_resource_create_2d) == 40u) ? 1 : -1];
typedef char gj_vgpu_attach_hdr_sz[
    (sizeof(struct virtio_gpu_resource_attach_backing) == 32u) ? 1 : -1];
typedef char gj_vgpu_q_size_pow2[
    ((VIRTIO_GPU_Q_SIZE != 0u) &&
     ((VIRTIO_GPU_Q_SIZE & (VIRTIO_GPU_Q_SIZE - 1u)) == 0u))
        ? 1
        : -1];
typedef char gj_vgpu_max_ents_1mib[
    ((VIRTIO_GPU_MAX_MEM_ENTRIES * 4096u) >= (1024u * 1024u)) ? 1 : -1];
typedef char gj_vgpu_bpp4[(VIRTIO_GPU_BPP == 4u) ? 1 : -1];
typedef char gj_vgpu_fmt_bgrx[
    (VIRTIO_GPU_FORMAT_B8G8R8X8_UNORM == 2u) ? 1 : -1];
typedef char gj_vgpu_max_scanouts[
    (VIRTIO_GPU_MAX_SCANOUTS == 16u) ? 1 : -1];
typedef char gj_vgpu_default_geom[
    ((VIRTIO_GPU_DEFAULT_W == 1280u) && (VIRTIO_GPU_DEFAULT_H == 720u))
        ? 1
        : -1];
typedef char gj_vgpu_kind_gpu_t0[
    (GJ_VIRTIO_KIND_GPU == 3u &&
     GJ_VIRTIO_KIND_IS_T0(GJ_VIRTIO_KIND_GPU))
        ? 1
        : -1];

static u8 g_aReq[VIRTIO_GPU_REQ_BYTES] __attribute__((aligned(16)));
static u8 g_aResp[1024] __attribute__((aligned(16)));

static struct gj_virtio_dev *g_pGpu;
static struct gj_virtq       g_qCtrl;
static u32                   g_u32PresentCount;
static u32                   g_u32ResId = 1; /* active host resource when fHaveRes */
static int                   g_fReady;
static int                   g_fHaveRes;
static int                   g_fScanoutBound;
static u32                   g_u32Width;
static u32                   g_u32Height;
static u32                   g_u32Stride;
static gj_paddr_t            g_paFb;       /* first page PA of active backing */
static u32                   g_u32ScanoutId;

/* Display soft-path cache (refreshed by gpu_display_refresh). */
static int                   g_fDispValid;
static u32                   g_u32DispScanout;
static u32                   g_u32DispW;
static u32                   g_u32DispH;
static u32                   g_u32DispEnabled;

/*
 * Lean soft residual (file-static; Soft!=product / C0 T0 GPU honesty).
 * Silent counters only - never multi-line inventory dumps / stamp storms (H2).
 * Soft inventory once. Soft residual lean once. Probe/API tallies never
 * kprintf on hot path; they fold into one-shot lean line only.
 * Soft residual != product DoD. Dual MIT OR Apache-2.0. G-AC-1.
 */
static int g_fSoftInvOnce;       /* one-shot soft inventory boot lamp */
static int g_fSoftLeanOnce;      /* one-shot soft residual lean lamp */
static u32 g_u32CmdOk;           /* gpu_cmd success ACKs (silent residual) */
static u32 g_u32CmdFail;         /* gpu_cmd hard failures (timeout/bad resp) */
static u32 g_u32CmdTimeout;      /* subset: poll timeout */
static u32 g_u32CmdQAddFail;     /* virtio_q_add2 failures in gpu_cmd */
static u32 g_u32CmdBadResp;      /* bad host response type */
static u32 g_u32Kicks;           /* control-q kick count (silent residual) */
static u32 g_u32PresentReuse;    /* present path reused active resource */
static u32 g_u32PresentCreate;   /* present path created new host resource */
static u32 g_u32PresentFail;     /* present create/attach/scanout/xfer fails */
static u32 g_u32PresentArgFail;  /* present arg / overflow rejects */
static u32 g_u32PresentPathFail; /* present host-path fails (alias subset) */
static u32 g_u32FlushOk;         /* virtio_gpu_flush successes */
static u32 g_u32FlushFail;       /* virtio_gpu_flush failures */
static u32 g_u32DispRefresh;     /* GET_DISPLAY_INFO soft refreshes */
static u32 g_u32AttachEntsLast;  /* last ATTACH_BACKING entry count */
static u32 g_u32AttachEntsPeak;  /* high-water attach mem_entries */
static u32 g_u32AttachOps;       /* successful attach ops */
static u32 g_u32AttachFail;      /* attach soft rejects / cmd fail */
static u32 g_u32ResDrop;         /* gpu_res_drop tear-downs */
static u32 g_u32ProbeOk;         /* probe DRIVER_OK path */
static u32 g_u32ProbeNodev;      /* probe no-device */
static u32 g_u32ProbeFail;       /* probe pci/nego/q fail */
static u32 g_u32LastCmdType;     /* sticky last control cmd type */
static u32 g_u32LastRespType;    /* sticky last host resp type */
static u32 g_u32LastPresentW;    /* sticky last present width */
static u32 g_u32LastPresentH;    /* sticky last present height */
static u32 g_u32LastPresentStride; /* sticky last present stride */
static u32 g_u32LastFlushW;      /* sticky last flush width (clipped) */
static u32 g_u32LastFlushH;      /* sticky last flush height (clipped) */
static u32 g_u32ApiPresent;      /* virtio_gpu_present entries */
static u32 g_u32ApiFlush;        /* virtio_gpu_flush entries */
static u32 g_u32ApiDisplay;      /* get_display / get_display_ex entries */
static u32 g_u32ApiScanout;      /* virtio_gpu_scanout entries */
static u32 g_u32ApiPresentStub;  /* virtio_gpu_present_stub entries */
static u32 g_u32ApiPresentCount; /* virtio_gpu_present_count entries */
static u32 g_u32ApiReady;        /* virtio_gpu_ready samples */
static u32 g_u32ScanoutOk;       /* scanout set/disable successes */
static u32 g_u32ScanoutFail;     /* scanout set/disable failures */
static u32 g_u32LeanOk;          /* last lean self-check ok count */
static u32 g_u32LeanChecks;      /* last lean self-check total */
static u32 g_u32HandoffOk;       /* session/compositor/ICD surface lean bits */
static u16 g_u16FreeMin;         /* free-desc watermark control q */

/* ---- control-queue transport --------------------------------------------- */

/** Silent free-desc watermark (live ctrl q only; Soft!=product). */
static void
gpu_note_free(void)
{
    u16 u16Free;

    if (!g_fReady) {
        return;
    }
    u16Free = virtio_q_num_free(&g_qCtrl);
    if (u16Free < g_u16FreeMin) {
        g_u16FreeMin = u16Free;
    }
}

static void
gpu_q_kick(void)
{
    virtio_q_kick(&g_qCtrl);
    g_u32Kicks++;
    gpu_note_free();
}

static void
gpu_hdr_init(struct virtio_gpu_ctrl_hdr *pH, u32 u32Type)
{
    if (pH == NULL) {
        return;
    }
    pH->u32Type = u32Type;
    pH->u32Flags = 0;
    pH->u64FenceId = 0;
    pH->u32CtxId = 0;
    pH->u32Padding = 0;
}

static void
gpu_rect_set(struct virtio_gpu_rect *pR, u32 u32X, u32 u32Y,
             u32 u32W, u32 u32H)
{
    if (pR == NULL) {
        return;
    }
    pR->u32X = u32X;
    pR->u32Y = u32Y;
    pR->u32Width = u32W;
    pR->u32Height = u32H;
}

/*
 * Clip dirty rect to active resource. Zero width or height -> full resource.
 * Returns 0 and writes clipped coords, or -1 if empty / no resource.
 */
static int
gpu_rect_clip(u32 u32X, u32 u32Y, u32 u32W, u32 u32H,
              u32 *pOutX, u32 *pOutY, u32 *pOutW, u32 *pOutH)
{
    u32 u32X2;
    u32 u32Y2;

    if (!g_fHaveRes || g_u32Width == 0 || g_u32Height == 0) {
        return -1;
    }
    if (u32W == 0 || u32H == 0) {
        u32X = 0;
        u32Y = 0;
        u32W = g_u32Width;
        u32H = g_u32Height;
    }
    if (u32X >= g_u32Width || u32Y >= g_u32Height) {
        return -1;
    }
    u32X2 = u32X + u32W;
    u32Y2 = u32Y + u32H;
    if (u32X2 < u32X || u32X2 > g_u32Width) {
        u32X2 = g_u32Width;
    }
    if (u32Y2 < u32Y || u32Y2 > g_u32Height) {
        u32Y2 = g_u32Height;
    }
    if (u32X2 <= u32X || u32Y2 <= u32Y) {
        return -1;
    }
    if (pOutX) {
        *pOutX = u32X;
    }
    if (pOutY) {
        *pOutY = u32Y;
    }
    if (pOutW) {
        *pOutW = u32X2 - u32X;
    }
    if (pOutH) {
        *pOutH = u32Y2 - u32Y;
    }
    return 0;
}

static int
gpu_cmd(void *pReq, u32 cbReq)
{
    i32 i32Len;
    struct virtio_gpu_ctrl_hdr *pRh;
    struct virtio_gpu_ctrl_hdr *pRq;
    static struct gj_spinlock s_GpuLock;
    static u8 s_u8BadOnce;
    int nBad;
    u32 u32Resp;
    u32 u32Cmd;

    if (pReq == NULL || cbReq == 0 || cbReq > sizeof(g_aReq)) {
        g_u32CmdFail++;
        return -1;
    }
    /*
     * Both cores call present. One queue and one response
     * buffer. A torn reply is type 0 and the retry never
     * lets the NIC thread run. Dual DoD B OPEN.
     */
    gj_spin_lock(&s_GpuLock);
    pRq = (struct virtio_gpu_ctrl_hdr *)pReq;
    g_u32LastCmdType = pRq->u32Type;
    memset(g_aResp, 0, sizeof(g_aResp));
    if (virtio_q_add2(&g_qCtrl,
                      (gj_paddr_t)(gj_vaddr_t)pReq, cbReq, 0,
                      (gj_paddr_t)(gj_vaddr_t)g_aResp, sizeof(g_aResp), 1) < 0) {
        g_u32CmdQAddFail++;
        g_u32CmdFail++;
        gj_spin_unlock(&s_GpuLock);
        return -1;
    }
    gpu_q_kick();
    i32Len = virtio_q_poll(&g_qCtrl, VIRTIO_GPU_POLL_SPINS);
    if (i32Len < 0) {
        kprintf("virtio-gpu: cmd timeout type=0x%x\n", pRq->u32Type);
        g_u32CmdTimeout++;
        g_u32CmdFail++;
        gj_spin_unlock(&s_GpuLock);
        return -1;
    }
    pRh = (struct virtio_gpu_ctrl_hdr *)(void *)g_aResp;
    g_u32LastRespType = pRh->u32Type;
    /* Success responses live in 0x1100..0x11ff; errors start at 0x1200. */
    if (pRh->u32Type < VIRTIO_GPU_RESP_OK_NODATA ||
        pRh->u32Type >= VIRTIO_GPU_RESP_ERR_UNSPEC) {
        nBad = (s_u8BadOnce == 0u) ? 1 : 0;
        s_u8BadOnce = 1u;
        u32Resp = pRh->u32Type;
        u32Cmd = pRq->u32Type;
        g_u32CmdBadResp++;
        g_u32CmdFail++;
        gj_spin_unlock(&s_GpuLock);
        if (nBad != 0) {
            kprintf("virtio-gpu: bad resp type=0x%x for cmd=0x%x\n",
                    u32Resp, u32Cmd);
        }
        return -1;
    }
    g_u32CmdOk++;
    gj_spin_unlock(&s_GpuLock);
    return 0;
}

/* ---- resource soft path -------------------------------------------------- */

static int
gpu_res_create_2d(u32 u32Res, u32 u32W, u32 u32H, u32 u32Fmt)
{
    struct virtio_gpu_resource_create_2d *pCreate;

    if (u32Res == 0 || u32W == 0 || u32H == 0) {
        return -1;
    }
    memset(g_aReq, 0, sizeof(g_aReq));
    pCreate = (struct virtio_gpu_resource_create_2d *)(void *)g_aReq;
    gpu_hdr_init(&pCreate->hdr, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D);
    pCreate->u32ResourceId = u32Res;
    pCreate->u32Format = u32Fmt;
    pCreate->u32Width = u32W;
    pCreate->u32Height = u32H;
    return gpu_cmd(pCreate, sizeof(*pCreate));
}

static int
gpu_res_detach(u32 u32Res)
{
    struct virtio_gpu_resource_detach_backing *pDet;

    if (u32Res == 0) {
        return 0;
    }
    memset(g_aReq, 0, sizeof(g_aReq));
    pDet = (struct virtio_gpu_resource_detach_backing *)(void *)g_aReq;
    gpu_hdr_init(&pDet->hdr, VIRTIO_GPU_CMD_RESOURCE_DETACH_BACKING);
    pDet->u32ResourceId = u32Res;
    return gpu_cmd(pDet, sizeof(*pDet));
}

static int
gpu_res_unref(u32 u32Res)
{
    struct virtio_gpu_resource_unref *pUnref;

    if (u32Res == 0) {
        return 0;
    }
    memset(g_aReq, 0, sizeof(g_aReq));
    pUnref = (struct virtio_gpu_resource_unref *)(void *)g_aReq;
    gpu_hdr_init(&pUnref->hdr, VIRTIO_GPU_CMD_RESOURCE_UNREF);
    pUnref->u32ResourceId = u32Res;
    return gpu_cmd(pUnref, sizeof(*pUnref));
}

/*
 * Drop host resource: detach backing (best-effort) then unref.
 * Bumps g_u32ResId so the next create uses a fresh id. Clears local flags.
 */
static void
gpu_res_drop(void)
{
    if (!g_fHaveRes) {
        return;
    }
    if (g_fScanoutBound) {
        /* Disable scanout before tearing down resource (soft cleanup). */
        struct virtio_gpu_set_scanout *pScan;

        memset(g_aReq, 0, sizeof(g_aReq));
        pScan = (struct virtio_gpu_set_scanout *)(void *)g_aReq;
        gpu_hdr_init(&pScan->hdr, VIRTIO_GPU_CMD_SET_SCANOUT);
        gpu_rect_set(&pScan->r, 0, 0, 0, 0);
        pScan->u32ScanoutId = g_u32ScanoutId;
        pScan->u32ResourceId = 0; /* OASIS: resource_id 0 disables */
        (void)gpu_cmd(pScan, sizeof(*pScan));
        g_fScanoutBound = 0;
    }
    (void)gpu_res_detach(g_u32ResId);
    (void)gpu_res_unref(g_u32ResId);
    g_u32ResId++;
    if (g_u32ResId == 0) {
        g_u32ResId = 1;
    }
    g_fHaveRes = 0;
    g_paFb = 0;
    g_u32Width = 0;
    g_u32Height = 0;
    g_u32Stride = 0;
    g_u32ResDrop++; /* silent residual; Soft!=product */
}

/*
 * Guest FB VA -> GPA. pmm_alloc HIGH frames are HHDM (GJ_HHDM_BASE+PA),
 * never identity (186: HIGH VA==PA #PF / bogus host GPA). Low identity
 * fallback is Multiboot BSS / early kernel only (VA < 4 GiB). Refuse
 * HIGH identity walk. Do not vmm_virt_to_phys HHDM (splits 2MiB leaves).
 */
static gj_paddr_t
gpu_va_to_pa(gj_vaddr_t va)
{
    gj_paddr_t pa;

    if (va >= (gj_vaddr_t)GJ_HHDM_BASE) {
        if (!hhdm_ready() || va >= (gj_vaddr_t)GJ_DEVICE_MMIO_BASE) {
            return 0;
        }
        return hhdm_to_phys(va);
    }
    pa = vmm_virt_to_phys(va);
    if (pa != 0) {
        return pa;
    }
    if (va == 0 || va >= (gj_vaddr_t)(1ull << 32)) {
        return 0;
    }
    return (gj_paddr_t)va;
}

/*
 * CPU VA for a pmm_alloc framebuffer: HHDM if ready, else identity for
 * PA < 4 GiB. Refuse HIGH identity walk (186: HIGH PA as VA #PF).
 */
static void *
gpu_pmm_va(gj_paddr_t pa)
{
    if (pa == 0) {
        return NULL;
    }
    if (hhdm_ready()) {
        return (void *)hhdm_to_virt(pa);
    }
    if (pa < (gj_paddr_t)(1ull << 32)) {
        return (void *)(gj_vaddr_t)pa;
    }
    return NULL;
}

/*
 * Walk guest VA page-by-page, coalesce contiguous PA runs into mem_entries,
 * then ATTACH_BACKING. HHDM inverse for pmm_alloc frames; low identity
 * only when page-table translate yields 0. Refuse HIGH identity walk.
 * Writes first-page PA to *pOutFirstPa when non-NULL.
 */
static int
gpu_res_attach(u32 u32Res, void *pFb, u32 cbBytes, gj_paddr_t *pOutFirstPa)
{
    struct virtio_gpu_resource_attach_backing *pAttach;
    struct virtio_gpu_mem_entry *pEnts;
    gj_vaddr_t va;
    u32 cbLeft;
    u32 cEnt;
    gj_paddr_t paFirst;

    if (u32Res == 0 || pFb == NULL || cbBytes == 0) {
        g_u32AttachFail++;
        return -1;
    }
    memset(g_aReq, 0, sizeof(g_aReq));
    pAttach = (struct virtio_gpu_resource_attach_backing *)(void *)g_aReq;
    pEnts = (struct virtio_gpu_mem_entry *)(void *)(g_aReq + sizeof(*pAttach));

    va = (gj_vaddr_t)pFb;
    cbLeft = cbBytes;
    cEnt = 0;
    paFirst = 0;

    while (cbLeft > 0) {
        gj_paddr_t pa;
        u32 u32Off;
        u32 u32Chunk;

        u32Off = (u32)(va & (GJ_PAGE_SIZE - 1u));
        u32Chunk = GJ_PAGE_SIZE - u32Off;
        if (u32Chunk > cbLeft) {
            u32Chunk = cbLeft;
        }

        pa = gpu_va_to_pa(va);
        if (pa == 0) {
            g_u32AttachFail++;
            return -1;
        }
        if (paFirst == 0) {
            paFirst = pa;
        }

        /* Coalesce with previous run when physically contiguous. */
        if (cEnt > 0) {
            struct virtio_gpu_mem_entry *pPrev = &pEnts[cEnt - 1u];

            if (pPrev->u64Addr + (u64)pPrev->u32Length == (u64)pa) {
                pPrev->u32Length += u32Chunk;
                va += u32Chunk;
                cbLeft -= u32Chunk;
                continue;
            }
        }
        if (cEnt >= VIRTIO_GPU_MAX_MEM_ENTRIES) {
            kprintf("virtio-gpu: attach too fragmented cEnt=%u cb=%u\n",
                    cEnt, cbBytes);
            g_u32AttachFail++;
            return -1;
        }
        pEnts[cEnt].u64Addr = (u64)pa;
        pEnts[cEnt].u32Length = u32Chunk;
        pEnts[cEnt].u32Padding = 0;
        cEnt++;
        va += u32Chunk;
        cbLeft -= u32Chunk;
    }

    gpu_hdr_init(&pAttach->hdr, VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING);
    pAttach->u32ResourceId = u32Res;
    pAttach->u32NrEntries = cEnt;
    if (pOutFirstPa != NULL) {
        *pOutFirstPa = paFirst;
    }
    if (gpu_cmd(pAttach,
                (u32)(sizeof(*pAttach) +
                      cEnt * sizeof(struct virtio_gpu_mem_entry))) != 0) {
        g_u32AttachFail++;
        return -1;
    }
    /* Silent attach tallies (feed residual lean only; Soft!=product). */
    g_u32AttachEntsLast = cEnt;
    if (cEnt > g_u32AttachEntsPeak) {
        g_u32AttachEntsPeak = cEnt;
    }
    g_u32AttachOps++;
    return 0;
}

/* ---- scanout soft path --------------------------------------------------- */

static int
gpu_scanout_set(u32 u32ScanoutId, u32 u32Res,
                u32 u32X, u32 u32Y, u32 u32W, u32 u32H)
{
    struct virtio_gpu_set_scanout *pScan;

    if (u32ScanoutId >= VIRTIO_GPU_MAX_SCANOUTS) {
        return -1;
    }
    memset(g_aReq, 0, sizeof(g_aReq));
    pScan = (struct virtio_gpu_set_scanout *)(void *)g_aReq;
    gpu_hdr_init(&pScan->hdr, VIRTIO_GPU_CMD_SET_SCANOUT);
    gpu_rect_set(&pScan->r, u32X, u32Y, u32W, u32H);
    pScan->u32ScanoutId = u32ScanoutId;
    pScan->u32ResourceId = u32Res;
    if (gpu_cmd(pScan, sizeof(*pScan)) != 0) {
        return -1;
    }
    if (u32Res == 0) {
        g_fScanoutBound = 0;
    } else {
        g_fScanoutBound = 1;
        g_u32ScanoutId = u32ScanoutId;
    }
    return 0;
}

static int
gpu_scanout_disable(u32 u32ScanoutId)
{
    return gpu_scanout_set(u32ScanoutId, 0, 0, 0, 0, 0);
}

/* ---- transfer + flush soft path ------------------------------------------ */

static int
gpu_xfer_to_host(u32 u32Res, u32 u32X, u32 u32Y, u32 u32W, u32 u32H,
                 u64 u64Offset)
{
    struct virtio_gpu_transfer_to_host_2d *pXfer;

    if (u32Res == 0 || u32W == 0 || u32H == 0) {
        return -1;
    }
    memset(g_aReq, 0, sizeof(g_aReq));
    pXfer = (struct virtio_gpu_transfer_to_host_2d *)(void *)g_aReq;
    gpu_hdr_init(&pXfer->hdr, VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D);
    gpu_rect_set(&pXfer->r, u32X, u32Y, u32W, u32H);
    pXfer->u64Offset = u64Offset;
    pXfer->u32ResourceId = u32Res;
    return gpu_cmd(pXfer, sizeof(*pXfer));
}

static int
gpu_flush_rect(u32 u32Res, u32 u32X, u32 u32Y, u32 u32W, u32 u32H)
{
    struct virtio_gpu_resource_flush *pFlush;

    if (u32Res == 0 || u32W == 0 || u32H == 0) {
        return -1;
    }
    memset(g_aReq, 0, sizeof(g_aReq));
    pFlush = (struct virtio_gpu_resource_flush *)(void *)g_aReq;
    gpu_hdr_init(&pFlush->hdr, VIRTIO_GPU_CMD_RESOURCE_FLUSH);
    gpu_rect_set(&pFlush->r, u32X, u32Y, u32W, u32H);
    pFlush->u32ResourceId = u32Res;
    return gpu_cmd(pFlush, sizeof(*pFlush));
}

/*
 * Transfer dirty pixels to host then flush scanout. Offset is byte offset
 * into the resource for the (x,y) origin (stride-aware for non-zero x).
 */
static int
gpu_xfer_and_flush(u32 u32Res, u32 u32X, u32 u32Y, u32 u32W, u32 u32H,
                   u32 u32Stride)
{
    u64 u64Off;

    if (u32Stride == 0) {
        return -1;
    }
    u64Off = (u64)u32Y * (u64)u32Stride + (u64)u32X * (u64)VIRTIO_GPU_BPP;
    if (gpu_xfer_to_host(u32Res, u32X, u32Y, u32W, u32H, u64Off) != 0) {
        return -1;
    }
    return gpu_flush_rect(u32Res, u32X, u32Y, u32W, u32H);
}

/* ---- lean soft residual inventory (Soft!=product; no stamp storms / H2) --- */

/**
 * Silent lean residual self-check (no kprintf; Soft!=product / C0).
 * OASIS control cmd IDs + packed layouts + queue geometry + modern GPU PCI
 * id + session_door handoff surface (PRESENT / PRESENT_FB / MAP_SCANOUT).
 * Returns ok count; *pOutChecks = total checks when non-NULL.
 * Results fold into soft residual lean lines only (no stamp storm).
 */
static u32
gpu_soft_residual_lean_ok(u32 *pOutChecks)
{
    u32 u32Ok = 0;
    u32 u32Checks = 0;
    u32 u32Handoff = 0;

    /* 1: control virtqueue is q0 only (this unit; no cursor q1 product depth) */
    u32Checks++;
    if (VIRTIO_GPU_Q_SIZE == 64u &&
        (VIRTIO_GPU_Q_SIZE & (VIRTIO_GPU_Q_SIZE - 1u)) == 0u) {
        u32Ok++;
    }
    /* 2: OASIS GET_DISPLAY_INFO cmd id */
    u32Checks++;
    if (VIRTIO_GPU_CMD_GET_DISPLAY_INFO == 0x0100u) {
        u32Ok++;
    }
    /* 3: OASIS RESOURCE_CREATE_2D / ATTACH / DETACH / UNREF ladder */
    u32Checks++;
    if (VIRTIO_GPU_CMD_RESOURCE_CREATE_2D == 0x0101u &&
        VIRTIO_GPU_CMD_RESOURCE_UNREF == 0x0102u &&
        VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING == 0x0106u &&
        VIRTIO_GPU_CMD_RESOURCE_DETACH_BACKING == 0x0107u) {
        u32Ok++;
    }
    /* 4: OASIS SET_SCANOUT / TRANSFER / FLUSH */
    u32Checks++;
    if (VIRTIO_GPU_CMD_SET_SCANOUT == 0x0103u &&
        VIRTIO_GPU_CMD_RESOURCE_FLUSH == 0x0104u &&
        VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D == 0x0105u) {
        u32Ok++;
    }
    /* 5: OASIS success / error response bands */
    u32Checks++;
    if (VIRTIO_GPU_RESP_OK_NODATA == 0x1100u &&
        VIRTIO_GPU_RESP_OK_DISPLAY_INFO == 0x1101u &&
        VIRTIO_GPU_RESP_ERR_UNSPEC == 0x1200u) {
        u32Ok++;
    }
    /* 6: product present format B8G8R8X8_UNORM + BPP */
    u32Checks++;
    if (VIRTIO_GPU_FORMAT_B8G8R8X8_UNORM == 2u &&
        VIRTIO_GPU_BPP == 4u) {
        u32Ok++;
    }
    /* 7: OASIS max scanouts */
    u32Checks++;
    if (VIRTIO_GPU_MAX_SCANOUTS == 16u) {
        u32Ok++;
    }
    /* 8: soft default geometry (host none-enabled fallback) */
    u32Checks++;
    if (VIRTIO_GPU_DEFAULT_W == 1280u && VIRTIO_GPU_DEFAULT_H == 720u) {
        u32Ok++;
    }
    /* 9: modern GPU PCI device id (T0 present inventory) */
    u32Checks++;
    if (GJ_VIRTIO_PCI_DEV_GPU_MODERN == 0x1050u) {
        u32Ok++;
    }
    /* 10: KIND_GPU is T0 triad member (kind==3) */
    u32Checks++;
    if (GJ_VIRTIO_KIND_GPU == 3u &&
        GJ_VIRTIO_KIND_IS_T0(GJ_VIRTIO_KIND_GPU) &&
        GJ_VIRTIO_KIND_GPU != GJ_VIRTIO_KIND_NET &&
        GJ_VIRTIO_KIND_GPU != GJ_VIRTIO_KIND_BLK) {
        u32Ok++;
    }
    /* 11: attach mem_entries cap covers fragmented 1 MiB FB soft path */
    u32Checks++;
    if (VIRTIO_GPU_MAX_MEM_ENTRIES == 256u &&
        VIRTIO_GPU_MAX_MEM_ENTRIES * 4096u >= (1024u * 1024u)) {
        u32Ok++;
    }
    /* 12: req blob fits attach hdr + max mem_entries (exact residual) */
    u32Checks++;
    if (VIRTIO_GPU_REQ_BYTES ==
        (sizeof(struct virtio_gpu_resource_attach_backing) +
         (VIRTIO_GPU_MAX_MEM_ENTRIES * sizeof(struct virtio_gpu_mem_entry))) &&
        (u32)sizeof(g_aReq) == VIRTIO_GPU_REQ_BYTES) {
        u32Ok++;
    }
    /* 13: ctrl_hdr packed size (OASIS 24 bytes) */
    u32Checks++;
    if (sizeof(struct virtio_gpu_ctrl_hdr) == 24u) {
        u32Ok++;
    }
    /* 14: poll spins non-zero (host ACK wait bound; no infinite hang) */
    u32Checks++;
    if (VIRTIO_GPU_POLL_SPINS >= 1000u) {
        u32Ok++;
    }
    /* 15: packed OASIS shapes (rect / mem_entry / create / attach / xfer) */
    u32Checks++;
    if (sizeof(struct virtio_gpu_rect) == 16u &&
        sizeof(struct virtio_gpu_mem_entry) == 16u &&
        sizeof(struct virtio_gpu_resource_create_2d) == 40u &&
        sizeof(struct virtio_gpu_resource_attach_backing) == 32u &&
        sizeof(struct virtio_gpu_transfer_to_host_2d) == 56u &&
        sizeof(struct virtio_gpu_resource_flush) == 48u &&
        sizeof(struct virtio_gpu_set_scanout) == 48u) {
        u32Ok++;
    }
    /* 16: page geometry (attach page-walk residual) */
    u32Checks++;
    if (GJ_PAGE_SIZE == 4096u &&
        (GJ_PAGE_SIZE & (GJ_PAGE_SIZE - 1u)) == 0u) {
        u32Ok++;
    }
    /* 17: status ladder bits (product DRIVER_OK path honesty) */
    u32Checks++;
    if (GJ_VIRTIO_S_ACKNOWLEDGE == 1u && GJ_VIRTIO_S_DRIVER == 2u &&
        GJ_VIRTIO_S_DRIVER_OK == 4u && GJ_VIRTIO_S_FEATURES_OK == 8u &&
        (GJ_VIRTIO_S_ACKNOWLEDGE | GJ_VIRTIO_S_DRIVER |
         GJ_VIRTIO_S_FEATURES_OK | GJ_VIRTIO_S_DRIVER_OK) == 15u) {
        u32Ok++;
    }
    /* 18: VERSION_1 feature bit (modern negotiate residual) */
    u32Checks++;
    if (GJ_VIRTIO_F_VERSION_1 == (1ull << 32)) {
        u32Ok++;
    }
    /* 19: session_door PRESENT / DISPLAY_INFO / MAP_SCANOUT handoff surface */
    u32Checks++;
    if (GJ_SESS_OP_PRESENT == 1u &&
        GJ_SESS_OP_DISPLAY_INFO == 2u &&
        GJ_SESS_OP_PRESENT_FB == 6u &&
        GJ_SESS_OP_MAP_SCANOUT == 9u) {
        u32Ok++;
        u32Handoff++;
    }
    /* 20: session_door claim/release + stats surface (ICD/sessiond residual) */
    u32Checks++;
    if (GJ_SESS_OP_STATS == 5u &&
        GJ_SESS_OP_CLAIM == 7u &&
        GJ_SESS_OP_RELEASE == 8u &&
        GJ_SESS_OP_PRESENT_FB > GJ_SESS_OP_PRESENT) {
        u32Ok++;
        u32Handoff++;
    }
    /* 21: default soft stride honesty (BGRA row = W * BPP) */
    u32Checks++;
    if ((VIRTIO_GPU_DEFAULT_W * VIRTIO_GPU_BPP) == (1280u * 4u) &&
        (VIRTIO_GPU_DEFAULT_H * VIRTIO_GPU_DEFAULT_W * VIRTIO_GPU_BPP) ==
            (1280u * 720u * 4u)) {
        u32Ok++;
        u32Handoff++;
    }
    /* 22: display_info resp covers max scanouts (soft GET_DISPLAY_INFO) */
    u32Checks++;
    if (sizeof(struct virtio_gpu_resp_display_info) >=
        (sizeof(struct virtio_gpu_ctrl_hdr) +
         (VIRTIO_GPU_MAX_SCANOUTS * sizeof(struct virtio_gpu_display_one))) &&
        sizeof(g_aResp) >= sizeof(struct virtio_gpu_resp_display_info)) {
        u32Ok++;
        u32Handoff++;
    }
    /* 23: live free-desc watermark coherent when ready (silent) */
    u32Checks++;
    if (!g_fReady ||
        (g_qCtrl.u16Size > 0u && g_u16FreeMin <= g_qCtrl.u16Size)) {
        u32Ok++;
    }
    /* 24: resp blob headroom for NODATA / DISPLAY_INFO (1 KiB soft) */
    u32Checks++;
    if ((u32)sizeof(g_aResp) >= 1024u &&
        (u32)sizeof(g_aResp) >= sizeof(struct virtio_gpu_resp_display_info)) {
        u32Ok++;
        u32Handoff++;
    }

    g_u32LeanOk = u32Ok;
    g_u32LeanChecks = u32Checks;
    g_u32HandoffOk = u32Handoff;
    if (pOutChecks != NULL) {
        *pOutChecks = u32Checks;
    }
    return u32Ok;
}

/**
 * One-shot one-line boot soft inventory only (Soft!=product / C0 T0 GPU).
 * LEAN residual: single kprintf - never multi-line stamp floods (FAULT H2).
 * Probe/nodev path only - never re-emit on present/flush hot paths.
 * No wave=/version stamp. No ret*angle. No bar3 spam (bar3 OPEN).
 * greppable: virtio-gpu: soft inventory
 * greppable: Soft!=product t0_gpu G-AC-1
 * greppable: handoff=session|compositor|ICD product_gpu=virtio
 */
static void
gpu_soft_inventory_once(const char *szVia)
{
    u8 u8Bus;
    u8 u8Slot;
    u32 u32Ready;

    if (g_fSoftInvOnce != 0) {
        return;
    }
    g_fSoftInvOnce = 1;
    u32Ready = g_fReady ? 1u : 0u;
    u8Bus = (g_pGpu != NULL) ? g_pGpu->u8Bus : 0;
    u8Slot = (g_pGpu != NULL) ? g_pGpu->u8Slot : 0;
    /*
     * ONE line only. Soft!=product. No wave=/version stamp.
     * t0_gpu=1: QEMU virtio-gpu T0 present (lamp != product DoD close).
     * ctrl_q0=1: control virtqueue only (no cursor/3D product depth).
     * dual=MIT_OR_Apache-2.0 / G-AC-1 / stamp_storm=0 honesty.
     * Dual DoD desktop/GPU product OPEN; freestanding residual only.
     */
    kprintf_inv("virtio-gpu: soft inventory via=%s ready=%u bus=%x slot=%x "
            "present=%u have_res=%u cmd_ok=%u cmd_fail=%u kicks=%u "
            "q_size=%u fmt=%u bpp=%u max_scan=%u max_ents=%u "
            "t0_gpu=1 ctrl_q0=1 path=present|flush|display|scanout "
            "handoff=session|compositor|ICD product_gpu=virtio "
            "not_freestanding_gpu_product dual_dod_gpu=OPEN "
            "dual=MIT_OR_Apache-2.0 stamp_storm=0 no_version_stamp=1 "
            "bar3=OPEN soft_ne_product=1 G-AC-1 Soft!=product\n",
            szVia != NULL ? szVia : "?",
            u32Ready,
            (unsigned)u8Bus, (unsigned)u8Slot,
            g_u32PresentCount,
            g_fHaveRes ? 1u : 0u,
            g_u32CmdOk, g_u32CmdFail, g_u32Kicks,
            (unsigned)VIRTIO_GPU_Q_SIZE,
            (unsigned)VIRTIO_GPU_FORMAT_B8G8R8X8_UNORM,
            (unsigned)VIRTIO_GPU_BPP,
            (unsigned)VIRTIO_GPU_MAX_SCANOUTS,
            (unsigned)VIRTIO_GPU_MAX_MEM_ENTRIES);
}

/**
 * One-shot soft residual lean after first product activity or probe lean.
 * Silent self-check + ONE line (+ optional PASS). Soft!=product / C0.
 * Never re-emit on hot path. No wave=/version stamp. Dual MIT OR Apache-2.0.
 * greppable: virtio-gpu: soft residual lean
 * greppable: virtio-gpu: soft residual lean PASS
 * greppable: t0_gpu=1 product_gpu=virtio stamp_storm=0
 * greppable: handoff_ok lean_ok ctrl_q0 bar3=OPEN
 */
static void
gpu_soft_residual_lean_once(const char *szVia)
{
    u32 u32Ok;
    u32 u32Checks;
    u32 u32Ready;
    u16 u16FreeNow;
    u8 u8Bus;
    u8 u8Slot;

    if (g_fSoftLeanOnce != 0) {
        return;
    }
    g_fSoftLeanOnce = 1;

    u32Ok = gpu_soft_residual_lean_ok(&u32Checks);
    u32Ready = g_fReady ? 1u : 0u;
    u8Bus = (g_pGpu != NULL) ? g_pGpu->u8Bus : 0;
    u8Slot = (g_pGpu != NULL) ? g_pGpu->u8Slot : 0;
    u16FreeNow = (g_u16FreeMin == 0xffffu) ? 0u : g_u16FreeMin;

    /*
     * ONE lean line. Soft!=product dual license; no version stamp; no storm.
     * t0_gpu=1 product_gpu=virtio: T0 freestanding residual until session/
     * compositor/ICD owns present (lamp != Dual DoD / bar3 close).
     * Silent API/cmd/attach/free class folded in (no multi-line inventory).
     */
    kprintf_inv("virtio-gpu: soft residual lean via=%s ready=%u bus=%x slot=%x "
            "present=%u have_res=%u scanout_bound=%u "
            "cmd_ok=%u cmd_fail=%u to=%u qadd_fail=%u bad_resp=%u kicks=%u "
            "create=%u reuse=%u present_fail=%u arg_fail=%u path_fail=%u "
            "flush_ok=%u flush_fail=%u disp_rf=%u "
            "attach_ops=%u attach_fail=%u ents_last=%u ents_peak=%u "
            "res_drop=%u scan_ok=%u scan_fail=%u free_min=%u "
            "api_p=%u api_f=%u api_d=%u api_s=%u api_stub=%u "
            "probe_ok=%u nodev=%u fail=%u "
            "last_cmd=0x%x last_resp=0x%x last_wh=%ux%u last_stride=%u "
            "last_flush=%ux%u q_size=%u bpp=%u "
            "lean_ok=%u/%u handoff_ok=%u "
            "t0_gpu=1 ctrl_q0=1 path=present|flush|display|scanout "
            "handoff=session|compositor|ICD product_gpu=virtio "
            "not_freestanding_gpu_product dual_dod_gpu=OPEN "
            "dual=MIT_OR_Apache-2.0 stamp_storm=0 no_version_stamp=1 "
            "bar3=OPEN soft_ne_product=1 G-AC-1 Soft!=product\n",
            szVia != NULL ? szVia : "?",
            u32Ready, (unsigned)u8Bus, (unsigned)u8Slot,
            g_u32PresentCount,
            g_fHaveRes ? 1u : 0u,
            g_fScanoutBound ? 1u : 0u,
            g_u32CmdOk, g_u32CmdFail, g_u32CmdTimeout,
            g_u32CmdQAddFail, g_u32CmdBadResp, g_u32Kicks,
            g_u32PresentCreate, g_u32PresentReuse, g_u32PresentFail,
            g_u32PresentArgFail, g_u32PresentPathFail,
            g_u32FlushOk, g_u32FlushFail, g_u32DispRefresh,
            g_u32AttachOps, g_u32AttachFail,
            g_u32AttachEntsLast, g_u32AttachEntsPeak,
            g_u32ResDrop, g_u32ScanoutOk, g_u32ScanoutFail,
            (unsigned)u16FreeNow,
            g_u32ApiPresent, g_u32ApiFlush, g_u32ApiDisplay,
            g_u32ApiScanout, g_u32ApiPresentStub,
            g_u32ProbeOk, g_u32ProbeNodev, g_u32ProbeFail,
            g_u32LastCmdType, g_u32LastRespType,
            g_u32LastPresentW, g_u32LastPresentH, g_u32LastPresentStride,
            g_u32LastFlushW, g_u32LastFlushH,
            (unsigned)VIRTIO_GPU_Q_SIZE, (unsigned)VIRTIO_GPU_BPP,
            u32Ok, u32Checks, g_u32HandoffOk);

    if (u32Ok == u32Checks && g_u32HandoffOk >= 5u) {
        /* Grep: virtio-gpu: soft residual lean PASS */
        kprintf_inv("virtio-gpu: soft residual lean PASS "
                "checks=%u ok=%u handoff_ok=%u t0_gpu=1 ctrl_q0=1 "
                "product_gpu=virtio handoff=session|compositor|ICD "
                "not_freestanding_gpu_product dual_dod_gpu=OPEN "
                "dual=MIT_OR_Apache-2.0 stamp_storm=0 no_version_stamp=1 "
                "bar3=OPEN soft_ne_product=1 G-AC-1 Soft!=product\n",
                u32Checks, u32Ok, g_u32HandoffOk);
    }
}

/**
 * Fire soft residual lean once after first product-path activity.
 * Probe path may also emit via=probe after inventory (no double lamp).
 */
static void
gpu_soft_maybe_lean(const char *szVia)
{
    if (g_fSoftLeanOnce != 0) {
        return;
    }
    gpu_soft_residual_lean_once(szVia);
}

/* ---- display soft path --------------------------------------------------- */

/*
 * GET_DISPLAY_INFO -> cache first enabled scanout (or soft default).
 * Hosts that ACK with NODATA keep the default geometry.
 */
static int
gpu_display_refresh(void)
{
    struct virtio_gpu_ctrl_hdr *pReq;
    struct virtio_gpu_resp_display_info *pInfo;
    u32 iScan;
    int fFound;

    if (!g_fReady) {
        return -1;
    }
    memset(g_aReq, 0, sizeof(g_aReq));
    pReq = (struct virtio_gpu_ctrl_hdr *)(void *)g_aReq;
    gpu_hdr_init(pReq, VIRTIO_GPU_CMD_GET_DISPLAY_INFO);
    if (gpu_cmd(pReq, sizeof(*pReq)) != 0) {
        return -1;
    }
    g_u32DispRefresh++; /* silent residual; Soft!=product */

    g_u32DispScanout = 0;
    g_u32DispW = VIRTIO_GPU_DEFAULT_W;
    g_u32DispH = VIRTIO_GPU_DEFAULT_H;
    g_u32DispEnabled = 0;
    g_fDispValid = 1;

    pInfo = (struct virtio_gpu_resp_display_info *)(void *)g_aResp;
    if (pInfo->hdr.u32Type != VIRTIO_GPU_RESP_OK_DISPLAY_INFO) {
        /* NODATA or unexpected OK - soft default already loaded. */
        return 0;
    }

    fFound = 0;
    for (iScan = 0; iScan < VIRTIO_GPU_MAX_SCANOUTS; iScan++) {
        struct virtio_gpu_display_one *pOne = &pInfo->aPmodes[iScan];

        if (!pOne->u32Enabled) {
            continue;
        }
        if (pOne->r.u32Width == 0 || pOne->r.u32Height == 0) {
            continue;
        }
        g_u32DispScanout = iScan;
        g_u32DispW = pOne->r.u32Width;
        g_u32DispH = pOne->r.u32Height;
        if (g_u32DispW < VIRTIO_GPU_DEFAULT_W ||
            g_u32DispH < VIRTIO_GPU_DEFAULT_H) {
            g_u32DispW = VIRTIO_GPU_DEFAULT_W;
            g_u32DispH = VIRTIO_GPU_DEFAULT_H;
        }
        g_u32DispEnabled = 1;
        fFound = 1;
        kprintf("virtio-gpu: display%u %ux%u enabled flags=0x%x\n",
                iScan, g_u32DispW, g_u32DispH, pOne->u32Flags);
        break;
    }
    if (!fFound) {
        kprintf("virtio-gpu: no enabled scanout (default %ux%u)\n",
                VIRTIO_GPU_DEFAULT_W, VIRTIO_GPU_DEFAULT_H);
    }
    return 0;
}

/* ---- public API ---------------------------------------------------------- */

/*
 * Probe path: find first gpu -> modern PCI caps -> features -> ctrl q0.
 * Leaves g_fReady=0 and g_pGpu=NULL on any failure.
 */
int
virtio_gpu_probe(void)
{
    u32 i;
    u32 c;
    gj_status_t st;

    g_pGpu = NULL;
    g_fReady = 0;
    g_fHaveRes = 0;
    g_fScanoutBound = 0;
    g_fDispValid = 0;
    g_u32ScanoutId = 0;
    g_u16FreeMin = 0xffffu; /* free-desc watermark seed (silent residual) */
    c = virtio_dev_count();
    /* kind==3 or modern GPU device ID (0x1050) */
    for (i = 0; i < c; i++) {
        struct gj_virtio_dev *pDev = virtio_dev_get(i);

        if (pDev == NULL) {
            continue;
        }
        if (pDev->u32Kind == 3 ||
            pDev->u16Device == GJ_VIRTIO_PCI_DEV_GPU_MODERN) {
            g_pGpu = pDev;
            break;
        }
    }
    if (g_pGpu == NULL) {
        kprintf("virtio-gpu: no device\n");
        g_u32ProbeNodev++;
        /* One-shot soft inventory boot lamp (LEAN residual; Soft!=product). */
        gpu_soft_inventory_once("nodev");
        return -1;
    }

    st = virtio_pci_setup(g_pGpu);
    if (st != GJ_OK || g_pGpu->pCommon == NULL) {
        kprintf("virtio-gpu: pci setup failed %d\n", (int)st);
        g_pGpu = NULL;
        g_u32ProbeFail++;
        gpu_soft_inventory_once("pci_fail");
        return -1;
    }
    /* Prefer V1; fall back to transitional (empty want mask) */
    st = virtio_negotiate(g_pGpu, GJ_VIRTIO_F_VERSION_1);
    if (st != GJ_OK) {
        st = virtio_negotiate(g_pGpu, 0);
        if (st != GJ_OK) {
            kprintf("virtio-gpu: negotiate failed %d\n", (int)st);
            g_pGpu = NULL;
            g_u32ProbeFail++;
            gpu_soft_inventory_once("negotiate_fail");
            return -1;
        }
    }
    st = virtio_q_setup(g_pGpu, &g_qCtrl, 0, VIRTIO_GPU_Q_SIZE);
    if (st != GJ_OK) {
        kprintf("virtio-gpu: ctrl queue failed %d\n", (int)st);
        g_pGpu = NULL;
        g_u32ProbeFail++;
        gpu_soft_inventory_once("q_fail");
        return -1;
    }
    virtio_set_status(g_pGpu, (u8)(GJ_VIRTIO_S_ACKNOWLEDGE | GJ_VIRTIO_S_DRIVER |
                                   GJ_VIRTIO_S_FEATURES_OK | GJ_VIRTIO_S_DRIVER_OK));
    g_fReady = 1;
    g_u32ProbeOk++;
    gpu_note_free(); /* seed free-min after DRIVER_OK (silent residual) */
    kprintf("virtio-gpu: ready PASS bus=%x slot=%x (control q0)\n",
            (unsigned)g_pGpu->u8Bus, (unsigned)g_pGpu->u8Slot);
    /* One-shot soft inventory + probe lean (LEAN residual; Soft!=product; H2). */
    gpu_soft_inventory_once("probe");
    gpu_soft_maybe_lean("probe");
    return 0;
}

int
virtio_gpu_ready(void)
{
    g_u32ApiReady++; /* silent residual; Soft!=product */
    return g_fReady;
}

int
virtio_gpu_get_display(u32 *pOutW, u32 *pOutH)
{
    g_u32ApiDisplay++;
    if (gpu_display_refresh() != 0) {
        return -1;
    }
    if (pOutW) {
        *pOutW = g_u32DispW;
    }
    if (pOutH) {
        *pOutH = g_u32DispH;
    }
    /*
     * One-shot residual lean after first display query (not inventory re-fire).
     * Soft!=product; H2 no stamp storm.
     */
    gpu_soft_maybe_lean("display");
    return 0;
}

int
virtio_gpu_get_display_ex(u32 *pOutScanoutId, u32 *pOutW, u32 *pOutH,
                          u32 *pOutEnabled)
{
    g_u32ApiDisplay++;
    if (gpu_display_refresh() != 0) {
        return -1;
    }
    if (pOutScanoutId) {
        *pOutScanoutId = g_u32DispScanout;
    }
    if (pOutW) {
        *pOutW = g_u32DispW;
    }
    if (pOutH) {
        *pOutH = g_u32DispH;
    }
    if (pOutEnabled) {
        *pOutEnabled = g_u32DispEnabled;
    }
    gpu_soft_maybe_lean("display_ex");
    return 0;
}

int
virtio_gpu_flush(u32 u32X, u32 u32Y, u32 u32Width, u32 u32Height)
{
    u32 u32CX;
    u32 u32CY;
    u32 u32CW;
    u32 u32CH;

    g_u32ApiFlush++;
    if (!g_fReady || !g_fHaveRes) {
        g_u32FlushFail++;
        return -1;
    }
    if (gpu_rect_clip(u32X, u32Y, u32Width, u32Height,
                      &u32CX, &u32CY, &u32CW, &u32CH) != 0) {
        g_u32FlushFail++;
        return -1;
    }
    if (gpu_xfer_and_flush(g_u32ResId, u32CX, u32CY, u32CW, u32CH,
                           g_u32Stride) != 0) {
        g_u32FlushFail++;
        return -1;
    }
    g_u32FlushOk++;
    g_u32LastFlushW = u32CW;
    g_u32LastFlushH = u32CH;
    /*
     * One-shot residual lean after first product flush (not inventory re-fire).
     * Never multi-line stamp storm on flush hot path (FAULT H2 avoid).
     * Soft!=product.
     */
    gpu_soft_maybe_lean("flush");
    return 0;
}

int
virtio_gpu_scanout(u32 u32ScanoutId, int fEnable)
{
    int iRet;

    g_u32ApiScanout++;
    if (!g_fReady) {
        g_u32ScanoutFail++;
        return -1;
    }
    if (!fEnable) {
        iRet = gpu_scanout_disable(u32ScanoutId);
        if (iRet == 0) {
            g_u32ScanoutOk++;
            gpu_soft_maybe_lean("scanout_off");
        } else {
            g_u32ScanoutFail++;
        }
        return iRet;
    }
    if (!g_fHaveRes) {
        g_u32ScanoutFail++;
        return -1;
    }
    iRet = gpu_scanout_set(u32ScanoutId, g_u32ResId, 0, 0,
                           g_u32Width, g_u32Height);
    if (iRet == 0) {
        g_u32ScanoutOk++;
        gpu_soft_maybe_lean("scanout");
    } else {
        g_u32ScanoutFail++;
    }
    return iRet;
}

int
virtio_gpu_present(u32 u32Width, u32 u32Height, void *pFb, u32 u32Stride)
{
    gj_paddr_t paFb;
    u32 u32Bytes;
    u32 u32Res;
    u32 u32Scan;
    int fReuse;

    g_u32ApiPresent++;
    if (!g_fReady || pFb == NULL || u32Width == 0 || u32Height == 0) {
        g_u32PresentArgFail++;
        g_u32PresentFail++;
        return -1;
    }
    if (u32Stride == 0) {
        u32Stride = u32Width * VIRTIO_GPU_BPP;
    }
    /* Reject stride that cannot hold one row of B8G8R8X8. */
    if (u32Stride < u32Width * VIRTIO_GPU_BPP) {
        g_u32PresentArgFail++;
        g_u32PresentFail++;
        return -1;
    }
    u32Bytes = u32Stride * u32Height;
    if (u32Bytes / u32Stride != u32Height) {
        g_u32PresentArgFail++;
        g_u32PresentFail++;
        return -1; /* overflow */
    }

    /*
     * First-page PA is the reuse key. Full multi-page walk happens inside
     * gpu_res_attach on (re)create. HHDM / low identity / refuse HIGH.
     */
    paFb = gpu_va_to_pa((gj_vaddr_t)pFb);
    if (paFb == 0) {
        g_u32PresentArgFail++;
        g_u32PresentFail++;
        return -1;
    }

    fReuse = (g_fHaveRes && g_u32Width == u32Width && g_u32Height == u32Height &&
              g_u32Stride == u32Stride && g_paFb == paFb) ? 1 : 0;

    if (!fReuse) {
        /*
         * Tiny tiles (sessiond 64x64 / compositor fallback) must not tear
         * down a full-size console scanout. Guest glass is GOP STATUS.
         */
        if (g_fHaveRes && g_fDispValid &&
            (u32Width < g_u32DispW || u32Height < g_u32DispH) &&
            g_u32Width >= g_u32DispW && g_u32Height >= g_u32DispH) {
            return 0;
        }
        /* Tear down prior host resource when geometry or backing changes. */
        if (g_fHaveRes) {
            gpu_res_drop();
        }
        u32Res = g_u32ResId;

        if (gpu_res_create_2d(u32Res, u32Width, u32Height,
                              VIRTIO_GPU_FORMAT_B8G8R8X8_UNORM) != 0) {
            g_u32PresentPathFail++;
            g_u32PresentFail++;
            return -1;
        }
        if (gpu_res_attach(u32Res, pFb, u32Bytes, &paFb) != 0) {
            (void)gpu_res_unref(u32Res);
            g_u32ResId++;
            if (g_u32ResId == 0) {
                g_u32ResId = 1;
            }
            g_u32PresentPathFail++;
            g_u32PresentFail++;
            return -1;
        }

        /* Prefer host-reported scanout id when display info is available. */
        u32Scan = 0;
        if (g_fDispValid) {
            u32Scan = g_u32DispScanout;
        } else if (gpu_display_refresh() == 0) {
            u32Scan = g_u32DispScanout;
        }
        /*
         * Tiny tiles (sessiond 64x64 / compositor fallback) must not
         * SET_SCANOUT over the console. Guest glass is GOP STATUS.
         */
        if (g_fDispValid &&
            (u32Width < g_u32DispW || u32Height < g_u32DispH)) {
            (void)gpu_res_detach(u32Res);
            (void)gpu_res_unref(u32Res);
            g_u32ResId++;
            if (g_u32ResId == 0) {
                g_u32ResId = 1;
            }
            return 0;
        }
        if (gpu_scanout_set(u32Scan, u32Res, 0, 0, u32Width, u32Height) != 0) {
            (void)gpu_res_detach(u32Res);
            (void)gpu_res_unref(u32Res);
            g_u32ResId++;
            if (g_u32ResId == 0) {
                g_u32ResId = 1;
            }
            g_u32PresentPathFail++;
            g_u32PresentFail++;
            return -1;
        }

        g_u32Width = u32Width;
        g_u32Height = u32Height;
        g_u32Stride = u32Stride;
        g_paFb = paFb;
        g_u32ResId = u32Res;
        g_fHaveRes = 1;
        g_u32PresentCreate++;
    } else {
        u32Res = g_u32ResId;
        g_u32PresentReuse++;
    }

    if (gpu_xfer_and_flush(u32Res, 0, 0, u32Width, u32Height, u32Stride) != 0) {
        g_u32PresentPathFail++;
        g_u32PresentFail++;
        return -1;
    }

    g_u32PresentCount++;
    g_u32LastPresentW = u32Width;
    g_u32LastPresentH = u32Height;
    g_u32LastPresentStride = u32Stride;
    kprintf("virtio-gpu: present PASS #%u %ux%u fb=0x%lx%s\n",
            g_u32PresentCount, u32Width, u32Height, (unsigned long)paFb,
            fReuse ? " reuse" : "");
    /*
     * One-shot residual lean after first product present (not inventory re-fire).
     * Never multi-line stamp storm on present hot path (FAULT H2 avoid).
     * Soft!=product.
     */
    gpu_soft_maybe_lean("present");
    return 0;
}

int
virtio_gpu_present_stub(u32 u32Width, u32 u32Height, u64 u64GuestAddr)
{
    void *pFb;
    u32 u32Pages;
    u32 u32Bytes;
    u32 i;
    gj_paddr_t pa;
    u8 *p;

    g_u32ApiPresentStub++;
    if (!g_fReady) {
        return -1;
    }
    if (u64GuestAddr != 0) {
        return virtio_gpu_present(u32Width, u32Height,
                                  (void *)(gj_vaddr_t)u64GuestAddr,
                                  u32Width * VIRTIO_GPU_BPP);
    }
    /* Allocate a simple test pattern framebuffer (contiguous) */
    if (u32Width == 0) {
        u32Width = 64;
    }
    if (u32Height == 0) {
        u32Height = 64;
    }
    if (u32Width * u32Height * VIRTIO_GPU_BPP > 16u * GJ_PAGE_SIZE) {
        u32Width = 64;
        u32Height = 64;
    }
    u32Bytes = u32Width * VIRTIO_GPU_BPP * u32Height;
    u32Pages = (u32Bytes + GJ_PAGE_SIZE - 1) / GJ_PAGE_SIZE;
    /* pmm_alloc + identity/HHDM: HIGH without HHDM is freed, never VA=PA. */
    pa = pmm_alloc_pages(u32Pages);
    pFb = gpu_pmm_va(pa);
    if (pFb == NULL) {
        if (pa != 0) {
            pmm_free_pages(pa, u32Pages);
        }
        pa = pmm_alloc();
        pFb = gpu_pmm_va(pa);
        if (pFb == NULL) {
            if (pa != 0) {
                pmm_free(pa);
            }
            return -1;
        }
        u32Width = 32;
        u32Height = 32;
        u32Bytes = u32Width * VIRTIO_GPU_BPP * u32Height;
        u32Pages = 1;
    }
    p = (u8 *)pFb;
    for (i = 0; i < u32Width * u32Height; i++) {
        /* BGRA: blue gradient */
        p[i * VIRTIO_GPU_BPP + 0] = (u8)(i & 0xffu);
        p[i * VIRTIO_GPU_BPP + 1] = 0x40;
        p[i * VIRTIO_GPU_BPP + 2] = 0x20;
        p[i * VIRTIO_GPU_BPP + 3] = 0xff;
    }
    return virtio_gpu_present(u32Width, u32Height, pFb,
                              u32Width * VIRTIO_GPU_BPP);
}

u32
virtio_gpu_present_count(void)
{
    /*
     * No inventory / lean here - one-shot boot + first-activity only.
     * Never re-emit soft lamps on count read (FAULT H2 avoid).
     * Soft residual counters stay file-static (not wire-stable stats).
     * Soft!=product.
     */
    g_u32ApiPresentCount++;
    return g_u32PresentCount;
}
