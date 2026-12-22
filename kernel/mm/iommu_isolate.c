/* SPDX-License-Identifier: MIT OR Apache-2.0 */
/*
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Per-device DMA domains (G-DMA).
 *
 * A device claimed by a userspace driver gets its own second-level table. It
 * starts empty. Only frames the owning driver proves are its own are mapped,
 * 4 KiB at a time with IOVA == PA, so drivers keep using physical bus
 * addresses. Unclaimed and kernel-driven devices stay on the shared identity
 * table. An isolated device never returns to identity: after its driver dies
 * the table is empty and stray DMA faults.
 *
 * A mapped frame that its owner frees is not returned to the allocator until
 * no domain maps it (SL_SW_FREE), so a device cannot write into a recycled
 * frame.
 *
 * Translation is enforced only when a DRHD is programmed (TE mode HW).
 *
 * Lock order: vmm lock -> g_IsoLock -> pmm lock. pmm_free() is never called
 * with g_IsoLock held.
 */
#include <gj/config.h>
#include <gj/iommu.h>
#include <gj/klog.h>
#include <gj/pmm.h>
#include <gj/spinlock.h>
#include <gj/types.h>

#define ISO_SL_R       (1ull << 0)
#define ISO_SL_W       (1ull << 1)
#define ISO_SL_SW_FREE (1ull << 9) /* ignored by hardware */
#define ISO_SL_ADDR    0x000ffffffffff000ull
#define ISO_DID_BASE   16u         /* the software domain pool uses 0..7 */
#define ISO_PA_LIMIT   (1ull << 39)
#define ISO_BATCH      32u

struct iso_dom {
    u8          u8Used;
    u8          u8Bus;
    u8          u8Slot;
    u8          u8Func;
    const void *pOwner;
    gj_paddr_t  paPdpt;
};

static struct iso_dom    g_aIso[GJ_IOMMU_ISO_MAX];
static u32               g_cIso;
/* Leaf count over all domains; pmm_free reads it without the lock. */
static u32               g_cIsoLeaves;
static struct gj_spinlock g_IsoLock = GJ_SPINLOCK_INIT;

static struct iso_dom *
iso_find(u8 u8Bus, u8 u8Slot, u8 u8Func)
{
    u32 i;

    for (i = 0u; i < GJ_IOMMU_ISO_MAX; i++) {
        if (g_aIso[i].u8Used != 0u && g_aIso[i].u8Bus == u8Bus &&
            g_aIso[i].u8Slot == u8Slot && g_aIso[i].u8Func == u8Func) {
            return &g_aIso[i];
        }
    }
    return NULL;
}

/* Leaf entry for pa. With fCreate, missing tables are allocated. */
static u64 *
iso_leaf(const struct iso_dom *pDom, u64 u64Pa, int fCreate,
         gj_paddr_t *pPaTable)
{
    u32        aIdx[3];
    gj_paddr_t paTab = pDom->paPdpt;
    u64       *pTab;
    u32        iLevel;

    aIdx[0] = (u32)((u64Pa >> 30) & 0x1ffu);
    aIdx[1] = (u32)((u64Pa >> 21) & 0x1ffu);
    aIdx[2] = (u32)((u64Pa >> 12) & 0x1ffu);
    for (iLevel = 0u; iLevel < 2u; iLevel++) {
        pTab = (u64 *)iommu_vtd_table_va(paTab);
        if (pTab == NULL) {
            return NULL;
        }
        if ((pTab[aIdx[iLevel]] & ISO_SL_R) == 0u) {
            gj_paddr_t paNew;

            if (fCreate == 0) {
                return NULL;
            }
            paNew = iommu_vtd_table_alloc();
            if (paNew == 0) {
                return NULL;
            }
            iommu_vtd_table_flush(paNew);
            pTab[aIdx[iLevel]] = (u64)paNew | ISO_SL_R | ISO_SL_W;
            iommu_vtd_table_flush(paTab);
        }
        paTab = (gj_paddr_t)(pTab[aIdx[iLevel]] & ISO_SL_ADDR);
    }
    pTab = (u64 *)iommu_vtd_table_va(paTab);
    if (pTab == NULL) {
        return NULL;
    }
    if (pPaTable != NULL) {
        *pPaTable = paTab;
    }
    return &pTab[aIdx[2]];
}

static int
iso_mapped_anywhere(u64 u64Pa)
{
    u32 i;

    for (i = 0u; i < GJ_IOMMU_ISO_MAX; i++) {
        const u64 *pLeaf;

        if (g_aIso[i].u8Used == 0u) {
            continue;
        }
        pLeaf = iso_leaf(&g_aIso[i], u64Pa, 0, NULL);
        if (pLeaf != NULL && (*pLeaf & ISO_SL_R) != 0u) {
            return 1;
        }
    }
    return 0;
}

/*
 * Clear one leaf (lock held). Returns 1 when the frame was freed by its
 * owner while mapped and this was the last mapping.
 */
static int
iso_unmap_page_locked(const struct iso_dom *pDom, u64 u64Pa)
{
    gj_paddr_t paTab = 0;
    u64       *pLeaf = iso_leaf(pDom, u64Pa, 0, &paTab);
    u64        u64Old;

    if (pLeaf == NULL || (*pLeaf & ISO_SL_R) == 0u) {
        return 0;
    }
    u64Old = *pLeaf;
    *pLeaf = 0;
    iommu_vtd_table_flush(paTab);
    g_cIsoLeaves--;
    return ((u64Old & ISO_SL_SW_FREE) != 0u &&
            iso_mapped_anywhere(u64Pa) == 0) ? 1 : 0;
}

/* Lowest mapped address at or above u64From, or ISO_PA_LIMIT. */
static u64
iso_next_mapped(const struct iso_dom *pDom, u64 u64From)
{
    const u64 *pPdpt = (const u64 *)iommu_vtd_table_va(pDom->paPdpt);
    u64        u64Pa = u64From;

    if (pPdpt == NULL) {
        return ISO_PA_LIMIT;
    }
    while (u64Pa < ISO_PA_LIMIT) {
        const u64 *pPd;
        const u64 *pPt;
        u64        u64E = pPdpt[(u64Pa >> 30) & 0x1ffu];

        if ((u64E & ISO_SL_R) == 0u) {
            u64Pa = (u64Pa | ((1ull << 30) - 1u)) + 1u;
            continue;
        }
        pPd = (const u64 *)iommu_vtd_table_va((gj_paddr_t)(u64E & ISO_SL_ADDR));
        u64E = (pPd != NULL) ? pPd[(u64Pa >> 21) & 0x1ffu] : 0u;
        if ((u64E & ISO_SL_R) == 0u) {
            u64Pa = (u64Pa | ((1ull << 21) - 1u)) + 1u;
            continue;
        }
        pPt = (const u64 *)iommu_vtd_table_va((gj_paddr_t)(u64E & ISO_SL_ADDR));
        if (pPt != NULL && (pPt[(u64Pa >> 12) & 0x1ffu] & ISO_SL_R) != 0u) {
            return u64Pa;
        }
        u64Pa += GJ_PAGE_SIZE;
    }
    return ISO_PA_LIMIT;
}

/*
 * Unmap [u64Pa, u64End) from one domain. Invalidation completes before any
 * frame goes back to the allocator.
 */
static void
iso_unmap_span(struct iso_dom *pDom, u64 u64Pa, u64 u64End)
{
    while (u64Pa < u64End) {
        u64 aFree[ISO_BATCH];
        u32 cFree = 0u;
        u32 cDone = 0u;
        u32 i;
        u64 u64Flags = gj_spin_lock_irqsave(&g_IsoLock);

        while (cDone < ISO_BATCH) {
            u64Pa = iso_next_mapped(pDom, u64Pa);
            if (u64Pa >= u64End) {
                break;
            }
            if (iso_unmap_page_locked(pDom, u64Pa) != 0) {
                aFree[cFree++] = u64Pa;
            }
            cDone++;
            u64Pa += GJ_PAGE_SIZE;
        }
        gj_spin_unlock_irqrestore(&g_IsoLock, u64Flags);
        if (cDone == 0u) {
            break;
        }
        iommu_vtd_flush_all();
        for (i = 0u; i < cFree; i++) {
            pmm_free((gj_paddr_t)aFree[i]);
        }
    }
}

int
iommu_iso_claim(u8 u8Bus, u8 u8Slot, u8 u8Func, const void *pOwner)
{
    struct iso_dom *pDom;
    u8              u8Devfn = (u8)((u8Slot << 3) | (u8Func & 7u));
    u32             i;

    if (GJ_DMA_ISOLATE == 0) {
        return 0;
    }
    if (u8Slot > 31u || u8Func > 7u || pOwner == NULL) {
        return -1;
    }
    pDom = iso_find(u8Bus, u8Slot, u8Func);
    if (pDom != NULL) {
        if (pDom->pOwner != pOwner) {
            iso_unmap_span(pDom, 0u, ISO_PA_LIMIT);
            pDom->pOwner = pOwner;
        }
        return 0;
    }
    for (i = 0u; i < GJ_IOMMU_ISO_MAX; i++) {
        if (g_aIso[i].u8Used == 0u) {
            break;
        }
    }
    if (i >= GJ_IOMMU_ISO_MAX) {
        kprintf("iommu: iso full bdf=%02x:%02x.%u\n", u8Bus, u8Slot, u8Func);
        return -1;
    }
    pDom = &g_aIso[i];
    pDom->paPdpt = iommu_vtd_table_alloc();
    if (pDom->paPdpt == 0) {
        return -1;
    }
    iommu_vtd_table_flush(pDom->paPdpt);
    if (iommu_vtd_ctx_isolate(u8Bus, u8Devfn, (u16)(ISO_DID_BASE + i),
                              pDom->paPdpt) != 0) {
        return -1;
    }
    pDom->u8Bus = u8Bus;
    pDom->u8Slot = u8Slot;
    pDom->u8Func = u8Func;
    pDom->pOwner = pOwner;
    pDom->u8Used = 1u;
    g_cIso++;
    kprintf("iommu: iso bdf=%02x:%02x.%u did=%u enforced=%d\n",
            u8Bus, u8Slot, u8Func, (unsigned)(ISO_DID_BASE + i),
            iommu_vtd_hw_live());
    return 0;
}

void
iommu_iso_release(u8 u8Bus, u8 u8Slot, u8 u8Func)
{
    struct iso_dom *pDom = iso_find(u8Bus, u8Slot, u8Func);

    if (pDom == NULL) {
        return;
    }
    iso_unmap_span(pDom, 0u, ISO_PA_LIMIT);
    pDom->pOwner = NULL;
}

const void *
iommu_iso_owner(u8 u8Bus, u8 u8Slot, u8 u8Func)
{
    const struct iso_dom *pDom = iso_find(u8Bus, u8Slot, u8Func);

    return (pDom != NULL) ? pDom->pOwner : NULL;
}

int
iommu_iso_map(u8 u8Bus, u8 u8Slot, u8 u8Func, u64 u64Pa, u64 u64Cb)
{
    struct iso_dom *pDom;
    u64             u64At;
    u64             u64End;
    u64             u64Flags;
    int             nSt = 0;
    int             fAdded = 0;

    if (u64Cb == 0u || u64Pa + u64Cb < u64Pa || u64Pa + u64Cb > ISO_PA_LIMIT) {
        return -1;
    }
    u64At = u64Pa & ~(u64)(GJ_PAGE_SIZE - 1u);
    u64End = (u64Pa + u64Cb + GJ_PAGE_SIZE - 1u) & ~(u64)(GJ_PAGE_SIZE - 1u);
    u64Flags = gj_spin_lock_irqsave(&g_IsoLock);
    pDom = iso_find(u8Bus, u8Slot, u8Func);
    if (pDom == NULL) {
        nSt = -1;
    }
    for (; nSt == 0 && u64At < u64End; u64At += GJ_PAGE_SIZE) {
        gj_paddr_t paTab = 0;
        u64       *pLeaf = iso_leaf(pDom, u64At, 1, &paTab);

        if (pLeaf == NULL) {
            nSt = -1;
        } else if ((*pLeaf & ISO_SL_R) == 0u) {
            *pLeaf = u64At | ISO_SL_R | ISO_SL_W;
            iommu_vtd_table_flush(paTab);
            g_cIsoLeaves++;
            fAdded = 1;
        }
    }
    gj_spin_unlock_irqrestore(&g_IsoLock, u64Flags);
    if (fAdded != 0) {
        iommu_vtd_flush_all();
    }
    return nSt;
}

void
iommu_iso_revoke_all(u64 u64Pa, u64 u64Cb)
{
    u32 i;

    if (g_cIsoLeaves == 0u || u64Cb == 0u) {
        return;
    }
    for (i = 0u; i < GJ_IOMMU_ISO_MAX; i++) {
        if (g_aIso[i].u8Used != 0u) {
            iso_unmap_span(&g_aIso[i], u64Pa & ~(u64)(GJ_PAGE_SIZE - 1u),
                           u64Pa + u64Cb);
        }
    }
}

int
iommu_iso_translates(u8 u8Bus, u8 u8Slot, u8 u8Func, u64 u64Pa)
{
    const struct iso_dom *pDom;
    const u64            *pLeaf;
    u64                   u64Flags = gj_spin_lock_irqsave(&g_IsoLock);
    int                   fHit = 0;

    pDom = iso_find(u8Bus, u8Slot, u8Func);
    if (pDom != NULL && u64Pa < ISO_PA_LIMIT) {
        pLeaf = iso_leaf(pDom, u64Pa, 0, NULL);
        fHit = (pLeaf != NULL && (*pLeaf & ISO_SL_R) != 0u) ? 1 : 0;
    }
    gj_spin_unlock_irqrestore(&g_IsoLock, u64Flags);
    return fHit;
}

u32
iommu_iso_count(void)
{
    return g_cIso;
}

int
iommu_iso_defer_free(gj_paddr_t paPage)
{
    u64 u64Flags;
    u32 i;
    int fHeld = 0;

    if (__atomic_load_n(&g_cIsoLeaves, __ATOMIC_ACQUIRE) == 0u ||
        (u64)paPage >= ISO_PA_LIMIT) {
        return 0;
    }
    u64Flags = gj_spin_lock_irqsave(&g_IsoLock);
    for (i = 0u; i < GJ_IOMMU_ISO_MAX; i++) {
        gj_paddr_t paTab = 0;
        u64       *pLeaf;

        if (g_aIso[i].u8Used == 0u) {
            continue;
        }
        pLeaf = iso_leaf(&g_aIso[i], (u64)paPage, 0, &paTab);
        if (pLeaf != NULL && (*pLeaf & ISO_SL_R) != 0u) {
            *pLeaf |= ISO_SL_SW_FREE;
            iommu_vtd_table_flush(paTab);
            fHeld = 1;
        }
    }
    gj_spin_unlock_irqrestore(&g_IsoLock, u64Flags);
    return fHeld;
}
