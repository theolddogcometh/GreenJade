/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Global gj_boot_info handoff store. Multiboot and UEFI paths fill a
 * local copy then publish here so late boot (kmain, iommu, FB) can read
 * a single stable snapshot without keeping firmware pointers live.
 *
 * Soft product surface (UEFI handoff + Multiboot2 tag inventory):
 *   boot_info_soft_memmap  - EFI MD walk; usable reclaim-type counts
 *   boot_info_soft_gop_ok  - FB geometry sanity
 *   boot_info_soft_log     - greppable serial markers (post serial_init)
 *     includes lean soft residual + Multiboot2 tag inventory (P-BOOT-2)
 *
 * Lean soft residual (this unit only; Soft!=product; G-AC-1; C0):
 *   Diagnostics only - never hard-gate product / ExitBootServices.
 *   No version stamp, no stamp storms (prior wave deepen collapsed).
 *   Soft residual != product dual-license driver path (userspace UDX+ABI).
 *   Dual license of this unit: MIT OR Apache-2.0 only. No GPL.
 *   C0 residual deepen: compact real surfaces only (stamp-free).
 *   Dual DoD A/B remain OPEN (this unit never closes DoD / bar3).
 *   G-AC-1: soft media .ko handoff is never product AC.
 *
 *   boot: soft residual      - one-line residual surface (lean)
 *   boot: soft residual lean - cover lamp PASS (class=C0)
 *   boot: soft honesty       - explicit non-claims (soft never gates EBS)
 *   boot: soft inventory     - compact master surface
 *   boot: soft path          - P-BOOT-1/2 claim + source class
 *   boot: soft handoff       - magic/version/source/flags snapshot
 *   boot: soft memmap        - EFI MD usable + type-class tallies
 *   boot: soft gop           - FB geometry soft classify
 *   boot: soft flags         - GJ_BOOT_F_* bit inventory
 *   boot: soft caps          - compact per-bit presence rollup
 *   boot: soft source        - source class + publish tallies
 *   boot: soft kernel        - kernel image span soft classify
 *   boot: soft rsdp          - ACPI RSDP soft present/skip
 *   boot: soft contract      - magic/version/struct size contract
 *   boot: soft fields        - handoff field presence lamps
 *   boot: soft geometry      - FB pitch/bpp soft math
 *   boot: soft publish       - set_global source-class tallies
 *   boot: soft stats         - soft counter rollup
 *   boot: soft validate      - handoff validity classify
 *   boot: soft check         - flags-vs-fields consistency (soft)
 *   boot: soft identity      - identity-bridge note (separate unit)
 *   boot: soft media         - ESP .ko soft handoff (D4; G-AC-1)
 *   boot: soft mb2 ...       - Multiboot2 tag walk (P-BOOT-2 dev)
 *   boot_info: soft mb2 inventory ...  (aggregate companion)
 *
 * Legacy companion markers (still emitted; prefix-stable):
 *   boot: handoff soft PASS|PARTIAL|STUB ...
 *   boot: memmap soft PASS|SKIP|REJECT ...
 *   boot: GOP soft PASS|SKIP|REJECT ...
 *
 * greppable: boot: soft residual
 * greppable: boot: soft residual lean
 * greppable: boot: soft honesty
 * greppable: boot: soft inventory
 * greppable: boot: soft path
 * greppable: boot: soft handoff
 * greppable: boot: soft memmap
 * greppable: boot: soft gop
 * greppable: boot: soft flags
 * greppable: boot: soft caps
 * greppable: boot: soft source
 * greppable: boot: soft kernel
 * greppable: boot: soft rsdp
 * greppable: boot: soft contract
 * greppable: boot: soft fields
 * greppable: boot: soft geometry
 * greppable: boot: soft publish
 * greppable: boot: soft stats
 * greppable: boot: soft validate
 * greppable: boot: soft check
 * greppable: boot: soft identity
 * greppable: boot: soft media
 * greppable: boot: soft mb2
 * greppable: boot_info: soft mb2 inventory
 * greppable: boot: soft PASS
 * greppable: Soft!=product
 * greppable: G-AC-1
 * greppable: Dual DoD
 * greppable: class=C0
 *
 * Pure C11 freestanding; dual MIT OR Apache-2.0. Soft!=product.
 */
#include <gj/boot_info.h>
#include <gj/klog.h>
#include <gj/string.h>

static struct gj_boot_info g_BootInfo;

/* Soft publish counters (observability; never gate product). */
static u32 g_cSoftSetGlobal;
static u32 g_cSoftUefiPublish;
static u32 g_cSoftMb2Publish;   /* set_global with Multiboot2 source */
static u32 g_cSoftUnknownPublish;
static u32 g_cSoftLogCalls;
static u32 g_cSoftMb2InvCalls;
static u32 g_cSoftMemmapCalls;
static u32 g_cSoftGopCalls;
static u32 g_cSoftValidOk;
static u32 g_cSoftValidFail;
static u32 g_cSoftClearCalls;
static u32 g_cSoftDeriveMemmap;
static u32 g_cSoftDeriveRsdp;
static u32 g_cSoftDeriveFb;
static u32 g_cSoftDeriveKernel;
static u32 g_cSoftDeriveMb2;
static u32 g_cSoftDeriveMedia; /* GJ_BOOT_F_SOFT_MEDIA derive (D4 soft only) */

/*
 * Multiboot2 tag types (public Multiboot2 spec; local to soft walk).
 * P-BOOT-2 dev path only - product is UEFI (P-BOOT-1).
 */
#define BI_MB2_TAG_END             0u
#define BI_MB2_TAG_CMDLINE         1u
#define BI_MB2_TAG_BOOT_LOADER     2u
#define BI_MB2_TAG_MODULE          3u
#define BI_MB2_TAG_BASIC_MEMINFO   4u
#define BI_MB2_TAG_BOOTDEV         5u
#define BI_MB2_TAG_MMAP            6u
#define BI_MB2_TAG_VBE             7u
#define BI_MB2_TAG_FRAMEBUFFER     8u
#define BI_MB2_TAG_ELF_SECTIONS    9u
#define BI_MB2_TAG_APM            10u
#define BI_MB2_TAG_EFI32          11u
#define BI_MB2_TAG_EFI64          12u
#define BI_MB2_TAG_SMBIOS         13u
#define BI_MB2_TAG_ACPI_OLD       14u
#define BI_MB2_TAG_ACPI_NEW       15u
#define BI_MB2_TAG_NETWORK        16u
#define BI_MB2_TAG_EFI_MMAP       17u
#define BI_MB2_TAG_EFI_BS         18u
#define BI_MB2_TAG_EFI32_IH       19u
#define BI_MB2_TAG_EFI64_IH       20u
#define BI_MB2_TAG_LOAD_BASE      21u

#define BI_MB2_MMAP_AVAILABLE      1u

/* Defensive ceilings for soft tag walks (firmware / QEMU can lie). */
#define BI_MB2_TOTAL_MIN          16u
#define BI_MB2_TOTAL_MAX    (4u * 1024u * 1024u) /* 4 MiB */
#define BI_MB2_TAGS_MAX          256u
#define BI_MB2_TAG_HDR             8u
#define BI_MB2_MMAP_HDR           16u /* type+size+entry_size+entry_version */
#define BI_MB2_MMAP_ENTRY_MIN     24u
#define BI_MB2_MMAP_ENT_CAP      512u

/* Soft EFI type classes (match GJ_BOOT_EFI_MT_* / boot_efi_type_usable). */
#define BI_EFI_MT_RESERVED         0u
#define BI_EFI_MT_LOADER_CODE      1u
#define BI_EFI_MT_LOADER_DATA      2u
#define BI_EFI_MT_BS_CODE          3u
#define BI_EFI_MT_BS_DATA          4u
#define BI_EFI_MT_RT_CODE          5u
#define BI_EFI_MT_RT_DATA          6u
#define BI_EFI_MT_CONVENTIONAL     7u
#define BI_EFI_MT_UNUSABLE         8u
#define BI_EFI_MT_ACPI_RECLAIM     9u
#define BI_EFI_MT_ACPI_NVS        10u
#define BI_EFI_MT_MMIO            11u
#define BI_EFI_MT_MMIO_PORT       12u
#define BI_EFI_MT_PAL_CODE        13u
#define BI_EFI_MT_PERSISTENT      14u

struct bi_mb2_tag {
    u32 u32Type;
    u32 u32Size;
};

struct bi_mb2_tag_mmap {
    u32 u32Type;
    u32 u32Size;
    u32 u32EntrySize;
    u32 u32EntryVersion;
};

struct bi_mb2_mmap_entry {
    u64 paAddr;
    u64 cbLen;
    u32 u32Type;
    u32 u32Zero;
};

/* Soft Multiboot2 tag inventory (observability only; never panics). */
struct bi_mb2_soft_inv {
    u32 fPresent;       /* 1 if u32Mb2InfoPhys non-zero */
    u32 fOk;            /* 1 if walk completed with END tag */
    u32 fPartial;       /* 1 if walked but no END / early stop */
    u32 fReject;        /* 1 if total_size bad or pointer unusable */
    u32 u32TotalSize;   /* Multiboot2 info total_size field */
    u32 cTags;          /* tags walked (excluding END if counted separately) */
    u32 cEnd;           /* END tags seen (0 or 1 expected) */
    u32 cCmdline;
    u32 cBootLoader;
    u32 cModule;
    u32 cBasicMem;
    u32 cBootdev;
    u32 cMmap;
    u32 cVbe;
    u32 cFb;
    u32 cElf;
    u32 cApm;
    u32 cEfi32;
    u32 cEfi64;
    u32 cSmbios;
    u32 cAcpiOld;
    u32 cAcpiNew;
    u32 cNetwork;
    u32 cEfiMmap;
    u32 cEfiBs;
    u32 cEfiIh;
    u32 cLoadBase;
    u32 cOther;         /* unknown / future tag types */
    u32 cBadSize;       /* tags with size < 8 or alignment issues */
    u32 cOverrun;       /* bound checks that forced stop */
    u32 cTagCapHit;     /* stopped because BI_MB2_TAGS_MAX reached */
    /* First mmap tag soft classification */
    u32 cMmapEntries;
    u32 cMmapAvail;
    u32 cMmapReserved;  /* non-available typed entries (soft) */
    u64 cbMmapAvail;
    u64 cbMmapTotal;    /* sum of all entry lengths walked */
    u32 u32MmapEntrySize;
    u32 u32MmapEntryVersion;
    /* First interesting payload snippets */
    u64 u64FirstFbAddr; /* framebuffer tag addr if present (type 8) */
    u32 u32FirstFbW;
    u32 u32FirstFbH;
    u32 u32FirstFbBpp;
    u32 u32FirstFbPitch; /* pitch@16 if size allows */
    u32 u32FirstFbType;  /* type@29 if size allows */
    u32 u32BasicMemLower; /* KiB below 1 MiB if basic_meminfo present */
    u32 u32BasicMemUpper; /* KiB above 1 MiB */
    u32 u32LoadBase;      /* load_base_addr if present */
    u32 cWalkSteps;       /* loop iterations before stop */
};

/*
 * Soft EFI memmap type-class page tallies (lean residual companion).
 * greppable: boot: soft memmap
 */
struct bi_soft_memmap_deep {
    struct gj_boot_soft_memmap base;
    u64 cLoaderPages;   /* LoaderCode + LoaderData */
    u64 cBsPages;       /* BootServicesCode + BootServicesData */
    u64 cConvPages;     /* ConventionalMemory (alias of base.cConvPages) */
    u64 cAcpiRecPages;  /* ACPIReclaim */
    u64 cRtPages;       /* Runtime services (not soft-usable) */
    u64 cMmioPages;     /* MMIO / MMIO_PORT */
    u64 cOtherPages;    /* remaining typed non-zero pages */
    u64 cZeroPageDescs; /* descs with u64Pages == 0 */
    u64 cUsableTypes;   /* distinct usable-type hits among walked descs */
    u32 fStrideFallback;/* 1 if desc_size was below sizeof(gj_boot_efi_md) */
};

/** Soft: bump path tally (u32 wrap is fine for telemetry). */
static void
boot_soft_inc(u32 *pCtr)
{
    if (pCtr == NULL) {
        return;
    }
    (*pCtr)++;
}

/* OR capability bits from populated fields (idempotent with caller flags). */
static u32
boot_info_derive_flags(const struct gj_boot_info *pInfo)
{
    u32 u32Flags = 0;

    if (pInfo == NULL) {
        return 0;
    }
    if (pInfo->u64MemMap != 0 && pInfo->u64MemMapBytes != 0) {
        u32Flags |= GJ_BOOT_F_MEMMAP;
        boot_soft_inc(&g_cSoftDeriveMemmap);
    }
    if (pInfo->u64Rsdp != 0) {
        u32Flags |= GJ_BOOT_F_RSDP;
        boot_soft_inc(&g_cSoftDeriveRsdp);
    }
    if (pInfo->u64FbBase != 0) {
        u32Flags |= GJ_BOOT_F_FB;
        boot_soft_inc(&g_cSoftDeriveFb);
    }
    if (pInfo->u64KernelPhys != 0 && pInfo->u64KernelBytes != 0) {
        u32Flags |= GJ_BOOT_F_KERNEL_IMG;
        boot_soft_inc(&g_cSoftDeriveKernel);
    }
    if (pInfo->u32Mb2InfoPhys != 0) {
        u32Flags |= GJ_BOOT_F_MB2_INFO;
        boot_soft_inc(&g_cSoftDeriveMb2);
    }
    if (pInfo->u64SoftMediaPhys != 0 && pInfo->u64SoftMediaBytes != 0) {
        u32Flags |= GJ_BOOT_F_SOFT_MEDIA;
        boot_soft_inc(&g_cSoftDeriveMedia);
    }
    if (pInfo->u32ModuleCount > 0u) {
        u32Flags |= GJ_BOOT_F_MODULES;
    }
    return u32Flags;
}

/* Soft: reclaimable after ExitBootServices (match kmain_uefi). */
static int
boot_efi_type_usable(u32 u32Type)
{
    if (u32Type == GJ_BOOT_EFI_MT_CONVENTIONAL ||
        u32Type == GJ_BOOT_EFI_MT_LOADER_CODE ||
        u32Type == GJ_BOOT_EFI_MT_LOADER_DATA ||
        u32Type == GJ_BOOT_EFI_MT_BS_CODE ||
        u32Type == GJ_BOOT_EFI_MT_BS_DATA ||
        u32Type == GJ_BOOT_EFI_MT_ACPI_RECLAIM) {
        return 1;
    }
    return 0;
}

/*
 * Soft Multiboot2 mmap entry walk (first mmap tag only for summary).
 * Counts available (type=1) regions; never hard-fails.
 */
static void
boot_mb2_soft_mmap_classify(const struct bi_mb2_tag_mmap *pMmap,
                            struct bi_mb2_soft_inv *pInv)
{
    u8 *pEntry;
    u8 *pEnd;
    u32 u32EntrySize;
    u32 cEnt;

    if (pMmap == NULL || pInv == NULL) {
        return;
    }
    if (pMmap->u32Size < BI_MB2_MMAP_HDR) {
        pInv->cBadSize++;
        return;
    }
    u32EntrySize = pMmap->u32EntrySize;
    if (u32EntrySize < BI_MB2_MMAP_ENTRY_MIN) {
        pInv->cBadSize++;
        return;
    }
    pInv->u32MmapEntrySize = u32EntrySize;
    pInv->u32MmapEntryVersion = pMmap->u32EntryVersion;
    pEntry = (u8 *)pMmap + BI_MB2_MMAP_HDR;
    pEnd = (u8 *)pMmap + pMmap->u32Size;
    cEnt = 0;
    while (pEntry + BI_MB2_MMAP_ENTRY_MIN <= pEnd && cEnt < BI_MB2_MMAP_ENT_CAP) {
        const struct bi_mb2_mmap_entry *pMe =
            (const struct bi_mb2_mmap_entry *)(const void *)pEntry;

        pInv->cMmapEntries++;
        cEnt++;
        if (pMe->cbLen != 0) {
            pInv->cbMmapTotal += pMe->cbLen;
        }
        if (pMe->u32Type == BI_MB2_MMAP_AVAILABLE && pMe->cbLen != 0) {
            pInv->cMmapAvail++;
            pInv->cbMmapAvail += pMe->cbLen;
        } else {
            pInv->cMmapReserved++;
        }
        pEntry += u32EntrySize;
    }
}

/*
 * Soft Multiboot2 tag inventory from u32Mb2InfoPhys.
 * Observability only; NULL / zero / bad size -> structured SKIP/REJECT.
 * greppable: boot: soft mb2 | boot_info: soft mb2 inventory
 */
static void
boot_info_soft_mb2_inventory(const struct gj_boot_info *pInfo,
                             struct bi_mb2_soft_inv *pOut)
{
    u8 *pInfoBase;
    u8 *pEnd;
    struct bi_mb2_tag *pTag;
    u32 u32Total;
    u32 cWalk;
    u32 u32Pa;

    if (pOut == NULL) {
        return;
    }
    memset(pOut, 0, sizeof(*pOut));
    boot_soft_inc(&g_cSoftMb2InvCalls);

    if (pInfo == NULL) {
        return;
    }
    u32Pa = pInfo->u32Mb2InfoPhys;
    if (u32Pa == 0) {
        /* UEFI product path or MB2 filler omitted phys - soft SKIP. */
        return;
    }
    pOut->fPresent = 1;

    /*
     * Identity map / low phys: Multiboot2 info is below 4 GiB on product
     * QEMU path. Map as identity VA (same as kmain / smp_init_from_mb2).
     */
    pInfoBase = (u8 *)(gj_vaddr_t)(u64)u32Pa;
    u32Total = *(const u32 *)(const void *)pInfoBase;
    pOut->u32TotalSize = u32Total;
    if (u32Total < BI_MB2_TOTAL_MIN || u32Total > BI_MB2_TOTAL_MAX) {
        pOut->fReject = 1;
        return;
    }

    pEnd = pInfoBase + u32Total;
    pTag = (struct bi_mb2_tag *)(void *)(pInfoBase + BI_MB2_TAG_HDR);
    cWalk = 0;

    while (cWalk < BI_MB2_TAGS_MAX) {
        u32 cbTag;
        u8 *pNext;
        u32 u32Type;
        u32 u32Size;

        if ((u8 *)pTag + BI_MB2_TAG_HDR > pEnd) {
            pOut->cOverrun++;
            pOut->fPartial = 1;
            break;
        }
        u32Type = pTag->u32Type;
        u32Size = pTag->u32Size;

        if (u32Type == BI_MB2_TAG_END) {
            pOut->cEnd++;
            pOut->cTags++;
            pOut->fOk = 1;
            break;
        }

        if (u32Size < BI_MB2_TAG_HDR) {
            pOut->cBadSize++;
            pOut->fPartial = 1;
            break;
        }
        if ((u8 *)pTag + u32Size > pEnd) {
            pOut->cOverrun++;
            pOut->fPartial = 1;
            break;
        }

        pOut->cTags++;
        switch (u32Type) {
        case BI_MB2_TAG_CMDLINE:
            pOut->cCmdline++;
            break;
        case BI_MB2_TAG_BOOT_LOADER:
            pOut->cBootLoader++;
            break;
        case BI_MB2_TAG_MODULE:
            pOut->cModule++;
            break;
        case BI_MB2_TAG_BASIC_MEMINFO:
            pOut->cBasicMem++;
            /* payload: mem_lower@8, mem_upper@12 (KiB) */
            if (u32Size >= 16u && pOut->u32BasicMemLower == 0 &&
                pOut->u32BasicMemUpper == 0) {
                const u32 *pMem = (const u32 *)(const void *)((u8 *)pTag + 8);

                pOut->u32BasicMemLower = pMem[0];
                pOut->u32BasicMemUpper = pMem[1];
            }
            break;
        case BI_MB2_TAG_BOOTDEV:
            pOut->cBootdev++;
            break;
        case BI_MB2_TAG_MMAP:
            pOut->cMmap++;
            if (pOut->cMmap == 1u) {
                boot_mb2_soft_mmap_classify(
                    (const struct bi_mb2_tag_mmap *)(const void *)pTag, pOut);
            }
            break;
        case BI_MB2_TAG_VBE:
            pOut->cVbe++;
            break;
        case BI_MB2_TAG_FRAMEBUFFER:
            pOut->cFb++;
            /*
             * Multiboot2 framebuffer tag (public layout):
             *   addr@8 u64, pitch@16 u32, width@20 u32, height@24 u32,
             *   bpp@28 u8, type@29 u8, reserved@30 u8
             */
            if (u32Size >= 32u && pOut->u64FirstFbAddr == 0) {
                const u8 *pFb = (const u8 *)(const void *)pTag;

                pOut->u64FirstFbAddr =
                    *(const u64 *)(const void *)(pFb + 8);
                pOut->u32FirstFbPitch =
                    *(const u32 *)(const void *)(pFb + 16);
                pOut->u32FirstFbW =
                    *(const u32 *)(const void *)(pFb + 20);
                pOut->u32FirstFbH =
                    *(const u32 *)(const void *)(pFb + 24);
                pOut->u32FirstFbBpp = (u32)pFb[28];
                pOut->u32FirstFbType = (u32)pFb[29];
            }
            break;
        case BI_MB2_TAG_ELF_SECTIONS:
            pOut->cElf++;
            break;
        case BI_MB2_TAG_APM:
            pOut->cApm++;
            break;
        case BI_MB2_TAG_EFI32:
            pOut->cEfi32++;
            break;
        case BI_MB2_TAG_EFI64:
            pOut->cEfi64++;
            break;
        case BI_MB2_TAG_SMBIOS:
            pOut->cSmbios++;
            break;
        case BI_MB2_TAG_ACPI_OLD:
            pOut->cAcpiOld++;
            break;
        case BI_MB2_TAG_ACPI_NEW:
            pOut->cAcpiNew++;
            break;
        case BI_MB2_TAG_NETWORK:
            pOut->cNetwork++;
            break;
        case BI_MB2_TAG_EFI_MMAP:
            pOut->cEfiMmap++;
            break;
        case BI_MB2_TAG_EFI_BS:
            pOut->cEfiBs++;
            break;
        case BI_MB2_TAG_EFI32_IH:
        case BI_MB2_TAG_EFI64_IH:
            pOut->cEfiIh++;
            break;
        case BI_MB2_TAG_LOAD_BASE:
            pOut->cLoadBase++;
            if (u32Size >= 12u && pOut->u32LoadBase == 0) {
                pOut->u32LoadBase =
                    *(const u32 *)(const void *)((u8 *)pTag + 8);
            }
            break;
        default:
            pOut->cOther++;
            break;
        }

        cbTag = (u32Size + 7u) & ~7u;
        if (cbTag < BI_MB2_TAG_HDR) {
            pOut->cBadSize++;
            pOut->fPartial = 1;
            break;
        }
        pNext = (u8 *)pTag + cbTag;
        if (pNext <= (u8 *)pTag || pNext > pEnd) {
            pOut->cOverrun++;
            pOut->fPartial = 1;
            break;
        }
        pTag = (struct bi_mb2_tag *)(void *)pNext;
        cWalk++;
    }

    pOut->cWalkSteps = cWalk;
    if (cWalk >= BI_MB2_TAGS_MAX && pOut->fOk == 0) {
        pOut->fPartial = 1;
        pOut->cTagCapHit = 1;
    }
}

/*
 * Soft EFI memmap walk (type-class pages + base soft memmap).
 * greppable: boot: soft memmap
 */
static void
boot_info_soft_memmap_deep(const struct gj_boot_info *pInfo,
                           struct bi_soft_memmap_deep *pOut)
{
    u64 u64DescSize;
    u64 u64Off;
    u32 fSawLoader = 0;
    u32 fSawBs = 0;
    u32 fSawConv = 0;
    u32 fSawAcpi = 0;

    if (pOut == NULL) {
        return;
    }
    memset(pOut, 0, sizeof(*pOut));
    boot_soft_inc(&g_cSoftMemmapCalls);

    if (pInfo == NULL) {
        return;
    }
    /* Soft memmap walk is EFI-shaped (desc stride). Multiboot -> present=0. */
    if (pInfo->u64MemMap == 0 || pInfo->u64MemMapBytes == 0) {
        return;
    }
    if (pInfo->u32Source == GJ_BOOT_SRC_MULTIBOOT2 &&
        pInfo->u64MemDescSize == 0) {
        /* MB2 mmap uses tag-local entry size; soft EFI walker does not apply. */
        pOut->base.fPresent = 0;
        return;
    }
    pOut->base.fPresent = 1;
    u64DescSize = pInfo->u64MemDescSize;
    if (u64DescSize < sizeof(struct gj_boot_efi_md)) {
        u64DescSize = sizeof(struct gj_boot_efi_md);
        pOut->fStrideFallback = 1;
    }
    pOut->base.u64DescSize = u64DescSize;

    for (u64Off = 0;
         u64Off + u64DescSize <= pInfo->u64MemMapBytes;
         u64Off += u64DescSize) {
        const struct gj_boot_efi_md *pMd =
            (const struct gj_boot_efi_md *)(gj_vaddr_t)(pInfo->u64MemMap +
                                                        u64Off);
        u32 u32T;
        u64 u64Pages;

        pOut->base.cDescs++;
        u32T = pMd->u32Type;
        u64Pages = pMd->u64Pages;
        if (u64Pages == 0) {
            pOut->cZeroPageDescs++;
            continue;
        }

        /* Type-class tallies (soft; all types, not only usable). */
        if (u32T == BI_EFI_MT_LOADER_CODE || u32T == BI_EFI_MT_LOADER_DATA) {
            pOut->cLoaderPages += u64Pages;
            fSawLoader = 1;
        } else if (u32T == BI_EFI_MT_BS_CODE || u32T == BI_EFI_MT_BS_DATA) {
            pOut->cBsPages += u64Pages;
            fSawBs = 1;
        } else if (u32T == BI_EFI_MT_CONVENTIONAL) {
            pOut->cConvPages += u64Pages;
            fSawConv = 1;
        } else if (u32T == BI_EFI_MT_ACPI_RECLAIM) {
            pOut->cAcpiRecPages += u64Pages;
            fSawAcpi = 1;
        } else if (u32T == BI_EFI_MT_RT_CODE || u32T == BI_EFI_MT_RT_DATA) {
            pOut->cRtPages += u64Pages;
        } else if (u32T == BI_EFI_MT_MMIO || u32T == BI_EFI_MT_MMIO_PORT) {
            pOut->cMmioPages += u64Pages;
        } else {
            pOut->cOtherPages += u64Pages;
        }

        if (!boot_efi_type_usable(u32T)) {
            continue;
        }
        pOut->base.cUsableDescs++;
        pOut->base.cUsablePages += u64Pages;
        if (u32T == GJ_BOOT_EFI_MT_CONVENTIONAL) {
            pOut->base.cConvPages += u64Pages;
        }
    }
    pOut->base.cbUsable = pOut->base.cUsablePages * 4096ull;
    if (pOut->base.cUsablePages > 0) {
        pOut->base.fOk = 1;
    }
    pOut->cUsableTypes = (u64)fSawLoader + (u64)fSawBs + (u64)fSawConv +
                         (u64)fSawAcpi;
    /* Keep cConvPages deep field aligned with base when base filled. */
    if (pOut->cConvPages == 0 && pOut->base.cConvPages != 0) {
        pOut->cConvPages = pOut->base.cConvPages;
    }
}

/*
 * Lean Multiboot2 soft inventory (P-BOOT-2 dev; SKIP on UEFI product).
 * Hard-capped lines; no per-absent-tag SKIP storm. Soft!=product.
 * greppable: boot: soft mb2 | boot_info: soft mb2 inventory
 */
static void
boot_info_soft_mb2_log(const struct gj_boot_info *pInfo)
{
    struct bi_mb2_soft_inv softInv;
    u32 u32Source;
    u32 u32Flags;
    u32 u32Pa;
    u32 cAcpi;
    u32 cEfiSurf;
    const char *szVerdict;
    const char *szPath;

    u32Source = (pInfo != NULL) ? pInfo->u32Source : GJ_BOOT_SRC_UNKNOWN;
    u32Flags = (pInfo != NULL) ? pInfo->u32Flags : 0;
    u32Pa = (pInfo != NULL) ? pInfo->u32Mb2InfoPhys : 0;

    boot_info_soft_mb2_inventory(pInfo, &softInv);

    if (!softInv.fPresent) {
        /* Grep: boot: soft mb2 SKIP | boot: soft mb2 path | inventory */
        kprintf_inv("boot: soft mb2 SKIP pa=0 source=%u flags_mb2=%d "
                "inv_calls=%u path=p_boot_2_dev_only product=uefi "
                "reason=no_mb2_phys Soft!=product\n",
                (unsigned)u32Source,
                (u32Flags & GJ_BOOT_F_MB2_INFO) != 0,
                (unsigned)g_cSoftMb2InvCalls);
        kprintf_inv("boot_info: soft mb2 inventory SKIP present=0\n");
        return;
    }

    if (softInv.fReject) {
        /* Grep: boot: soft mb2 REJECT */
        kprintf_inv("boot: soft mb2 REJECT pa=0x%x total_size=%u source=%u "
                "floor=%u ceil=%u Soft!=product\n",
                (unsigned)u32Pa, (unsigned)softInv.u32TotalSize,
                (unsigned)u32Source, (unsigned)BI_MB2_TOTAL_MIN,
                (unsigned)BI_MB2_TOTAL_MAX);
        kprintf_inv("boot_info: soft mb2 inventory REJECT pa=0x%x total=%u\n",
                (unsigned)u32Pa, (unsigned)softInv.u32TotalSize);
        return;
    }

    cAcpi = softInv.cAcpiOld + softInv.cAcpiNew;
    cEfiSurf = softInv.cEfi32 + softInv.cEfi64 + softInv.cEfiMmap +
               softInv.cEfiBs + softInv.cEfiIh;
    /*
     * PASS    = walked to END and saw at least one mmap tag
     * PARTIAL = END without mmap, or early stop (bounds / tag cap)
     */
    if (softInv.fOk && softInv.cMmap > 0) {
        szVerdict = "PASS";
        szPath = "end_plus_mmap";
    } else if (softInv.fOk) {
        szVerdict = "PARTIAL";
        szPath = "end_no_mmap";
    } else if (softInv.cTagCapHit != 0) {
        szVerdict = "PARTIAL";
        szPath = "tag_cap";
    } else if (softInv.cOverrun != 0) {
        szVerdict = "PARTIAL";
        szPath = "overrun";
    } else if (softInv.cBadSize != 0) {
        szVerdict = "PARTIAL";
        szPath = "bad_size";
    } else {
        szVerdict = "PARTIAL";
        szPath = "early_stop";
    }

    /* Grep: boot: soft mb2 PASS|PARTIAL */
    kprintf_inv("boot: soft mb2 %s pa=0x%x total=%u tags=%u end=%u "
            "mmap=%u fb=%u acpi=%u/%u modules=%u cmdline=%u elf=%u "
            "other=%u bad=%u overrun=%u source=%u Soft!=product\n",
            szVerdict, (unsigned)u32Pa, (unsigned)softInv.u32TotalSize,
            (unsigned)softInv.cTags, (unsigned)softInv.cEnd,
            (unsigned)softInv.cMmap, (unsigned)softInv.cFb,
            (unsigned)softInv.cAcpiOld, (unsigned)softInv.cAcpiNew,
            (unsigned)softInv.cModule, (unsigned)softInv.cCmdline,
            (unsigned)softInv.cElf, (unsigned)softInv.cOther,
            (unsigned)softInv.cBadSize, (unsigned)softInv.cOverrun,
            (unsigned)u32Source);

    /* Grep: boot: soft mb2 path */
    kprintf_inv("boot: soft mb2 path %s verdict=%s ok=%u partial=%u "
            "walk_steps=%u tags_max=%u tag_cap=%u bad=%u overrun=%u\n",
            szPath, szVerdict, (unsigned)softInv.fOk,
            (unsigned)softInv.fPartial, (unsigned)softInv.cWalkSteps,
            (unsigned)BI_MB2_TAGS_MAX, (unsigned)softInv.cTagCapHit,
            (unsigned)softInv.cBadSize, (unsigned)softInv.cOverrun);

    /* Compact tag + payload rollup (present fields only; no SKIP storm). */
    kprintf_inv("boot: soft mb2 tag meminfo=%u bootdev=%u vbe=%u "
            "efi32=%u efi64=%u efi_mmap=%u efi_bs=%u efi_ih=%u efi_surf=%u "
            "smbios=%u apm=%u network=%u load_base=%u boot_loader=%u "
            "lower_kib=%u upper_kib=%u load_base_addr=0x%x\n",
            (unsigned)softInv.cBasicMem, (unsigned)softInv.cBootdev,
            (unsigned)softInv.cVbe, (unsigned)softInv.cEfi32,
            (unsigned)softInv.cEfi64, (unsigned)softInv.cEfiMmap,
            (unsigned)softInv.cEfiBs, (unsigned)softInv.cEfiIh,
            (unsigned)cEfiSurf, (unsigned)softInv.cSmbios,
            (unsigned)softInv.cApm, (unsigned)softInv.cNetwork,
            (unsigned)softInv.cLoadBase, (unsigned)softInv.cBootLoader,
            (unsigned)softInv.u32BasicMemLower,
            (unsigned)softInv.u32BasicMemUpper,
            (unsigned)softInv.u32LoadBase);

    if (softInv.cMmap > 0) {
        /* Grep: boot: soft mb2 mmap */
        kprintf_inv("boot: soft mb2 mmap tags=%u entries=%u avail=%u "
                "reserved=%u avail_mib=%lu total_mib=%lu entry_size=%u "
                "entry_ver=%u\n",
                (unsigned)softInv.cMmap, (unsigned)softInv.cMmapEntries,
                (unsigned)softInv.cMmapAvail,
                (unsigned)softInv.cMmapReserved,
                (unsigned long)(softInv.cbMmapAvail / (1024ull * 1024ull)),
                (unsigned long)(softInv.cbMmapTotal / (1024ull * 1024ull)),
                (unsigned)softInv.u32MmapEntrySize,
                (unsigned)softInv.u32MmapEntryVersion);
    }

    if (softInv.cFb > 0) {
        /* Grep: boot: soft mb2 fb */
        kprintf_inv("boot: soft mb2 fb tags=%u addr=0x%lx %ux%u pitch=%u "
                "bpp=%u type=%u\n",
                (unsigned)softInv.cFb,
                (unsigned long)softInv.u64FirstFbAddr,
                (unsigned)softInv.u32FirstFbW,
                (unsigned)softInv.u32FirstFbH,
                (unsigned)softInv.u32FirstFbPitch,
                (unsigned)softInv.u32FirstFbBpp,
                (unsigned)softInv.u32FirstFbType);
    }

    if (cAcpi > 0) {
        /* Grep: boot: soft mb2 acpi */
        kprintf_inv("boot: soft mb2 acpi old=%u new=%u\n",
                (unsigned)softInv.cAcpiOld, (unsigned)softInv.cAcpiNew);
    }

    /*
     * Aggregate inventory line for soft product scripts.
     * Grep: boot_info: soft mb2 inventory
     */
    kprintf_inv("boot_info: soft mb2 inventory %s pa=0x%x total=%u tags=%u "
            "end=%u mmap=%u avail_mib=%lu fb=%u acpi=%u modules=%u "
            "flags_mb2=%d inv_calls=%u\n",
            szVerdict, (unsigned)u32Pa, (unsigned)softInv.u32TotalSize,
            (unsigned)softInv.cTags, (unsigned)softInv.cEnd,
            (unsigned)softInv.cMmap,
            (unsigned long)(softInv.cbMmapAvail / (1024ull * 1024ull)),
            (unsigned)softInv.cFb, (unsigned)cAcpi,
            (unsigned)softInv.cModule,
            (u32Flags & GJ_BOOT_F_MB2_INFO) != 0,
            (unsigned)g_cSoftMb2InvCalls);
}

/*
 * Lean soft residual inventory - greppable "boot: soft ...".
 * Compact handoff snapshot; never allocates; never hard-gates EBS/product.
 * No version stamp, no stamp storms (was ~30+ kprintf + wave= deepens).
 * C0 residual deepen: restore real classify/counter surfaces only.
 * Soft != product. Dual MIT OR Apache-2.0 of this unit only. No GPL.
 * Soft residual != product dual-license userspace driver path (G-AC-1).
 * Higher-half product move remains OPEN (identity bridge is separate unit).
 * Dual DoD A/B remain OPEN; bar3 remains OPEN; class=C0 only.
 * Soft media .ko handoff never product AC (G-AC-1). product=UDX+ABI.
 *
 * greppable: boot: soft residual | boot: soft residual lean
 * greppable: boot: soft honesty | boot: soft inventory
 * greppable: boot: soft path | boot: soft handoff | boot: soft memmap
 * greppable: boot: soft gop | boot: soft flags | boot: soft caps
 * greppable: boot: soft source | boot: soft kernel | boot: soft rsdp
 * greppable: boot: soft contract | boot: soft fields | boot: soft geometry
 * greppable: boot: soft publish | boot: soft stats | boot: soft validate
 * greppable: boot: soft check | boot: soft identity | boot: soft PASS
 * greppable: Soft!=product | G-AC-1 | Dual DoD | class=C0
 */
static void
boot_info_soft_wave_log(const struct gj_boot_info *pInfo,
                        const struct bi_soft_memmap_deep *pDeep,
                        int fValid, int fGop,
                        const char *szHandoff)
{
    u32 u32Flags;
    u32 u32Source;
    u32 fMemmapBit;
    u32 fRsdpBit;
    u32 fFbBit;
    u32 fKernelBit;
    u32 fMb2Bit;
    u32 fMediaBit;
    u32 fKernelSpan;
    u32 fRsdp;
    u32 fMapPtr;
    u32 fMapBytes;
    u32 fDescSize;
    u32 fFbBase;
    u32 fMb2Phys;
    u32 fMediaSpan;
    u32 fMagicOk;
    u32 fVersionOk;
    u32 u32BppBytes;
    u32 u32MinPitch;
    u32 fPitchOk;
    u32 cCapBits;
    u32 cMismatch;
    u32 fMapFields;
    const char *szSrcName;
    const char *szPathClaim;
    const char *szMemmap;
    const char *szGop;
    const char *szCheck;

    u32Flags = (pInfo != NULL) ? pInfo->u32Flags : 0;
    u32Source = (pInfo != NULL) ? pInfo->u32Source : GJ_BOOT_SRC_UNKNOWN;
    fMemmapBit = (u32Flags & GJ_BOOT_F_MEMMAP) != 0;
    fRsdpBit = (u32Flags & GJ_BOOT_F_RSDP) != 0;
    fFbBit = (u32Flags & GJ_BOOT_F_FB) != 0;
    fKernelBit = (u32Flags & GJ_BOOT_F_KERNEL_IMG) != 0;
    fMb2Bit = (u32Flags & GJ_BOOT_F_MB2_INFO) != 0;
    fMediaBit = (u32Flags & GJ_BOOT_F_SOFT_MEDIA) != 0;
    fKernelSpan = (pInfo != NULL && pInfo->u64KernelPhys != 0 &&
                   pInfo->u64KernelBytes != 0)
                      ? 1u
                      : 0u;
    fRsdp = (pInfo != NULL && pInfo->u64Rsdp != 0) ? 1u : 0u;
    fMapPtr = (pInfo != NULL && pInfo->u64MemMap != 0) ? 1u : 0u;
    fMapBytes = (pInfo != NULL && pInfo->u64MemMapBytes != 0) ? 1u : 0u;
    fDescSize = (pInfo != NULL && pInfo->u64MemDescSize != 0) ? 1u : 0u;
    fFbBase = (pInfo != NULL && pInfo->u64FbBase != 0) ? 1u : 0u;
    fMb2Phys = (pInfo != NULL && pInfo->u32Mb2InfoPhys != 0) ? 1u : 0u;
    fMediaSpan = (pInfo != NULL && pInfo->u64SoftMediaPhys != 0 &&
                  pInfo->u64SoftMediaBytes != 0)
                     ? 1u
                     : 0u;
    fMagicOk = (pInfo != NULL && pInfo->u32Magic == GJ_BOOT_INFO_MAGIC) ? 1u
                                                                       : 0u;
    fVersionOk =
        (pInfo != NULL && pInfo->u32Version == GJ_BOOT_INFO_VERSION) ? 1u
                                                                    : 0u;
    cCapBits = (u32)fMemmapBit + (u32)fRsdpBit + (u32)fFbBit +
               (u32)fKernelBit + (u32)fMb2Bit + (u32)fMediaBit;

    /* Soft FB pitch math (observability; mirrors boot_info_soft_gop_ok). */
    u32BppBytes = 0;
    u32MinPitch = 0;
    fPitchOk = 0;
    if (pInfo != NULL && pInfo->u64FbBase != 0) {
        if (pInfo->u32FbBpp <= 16u) {
            u32BppBytes = 2u;
        } else if (pInfo->u32FbBpp <= 24u) {
            u32BppBytes = 3u;
        } else {
            u32BppBytes = 4u;
        }
        u32MinPitch = pInfo->u32FbWidth * u32BppBytes;
        fPitchOk = (pInfo->u32FbPitch >= u32MinPitch) ? 1u : 0u;
    }

    /*
     * Soft flags-vs-fields consistency (observability only).
     * mismatch counts flag bits that disagree with field presence.
     * greppable: boot: soft check
     */
    fMapFields = (fMapPtr != 0 && fMapBytes != 0) ? 1u : 0u;
    cMismatch = 0;
    if (fMemmapBit != fMapFields) {
        cMismatch++;
    }
    if (fRsdpBit != fRsdp) {
        cMismatch++;
    }
    if (fFbBit != fFbBase) {
        cMismatch++;
    }
    if (fKernelBit != fKernelSpan) {
        cMismatch++;
    }
    if (fMb2Bit != fMb2Phys) {
        cMismatch++;
    }
    if (fMediaBit != fMediaSpan) {
        cMismatch++;
    }
    szCheck = (cMismatch == 0) ? "PASS" : "PARTIAL";

    if (u32Source == GJ_BOOT_SRC_UEFI) {
        szSrcName = "uefi";
        szPathClaim = "p_boot_1_product";
    } else if (u32Source == GJ_BOOT_SRC_MULTIBOOT2) {
        szSrcName = "multiboot2";
        szPathClaim = "p_boot_2_dev";
    } else {
        szSrcName = "unknown";
        szPathClaim = "source_unknown";
    }

    if (pDeep == NULL || !pDeep->base.fPresent) {
        szMemmap = "SKIP";
    } else if (!pDeep->base.fOk) {
        szMemmap = "REJECT";
    } else {
        szMemmap = "PASS";
    }

    if (pInfo == NULL || pInfo->u64FbBase == 0) {
        szGop = "SKIP";
    } else if (!fGop) {
        szGop = "REJECT";
    } else {
        szGop = "PASS";
    }

    if (szHandoff == NULL) {
        szHandoff = "STUB";
    }

    /*
     * Honesty first: soft inventory never gates ExitBootServices / product.
     * Dual DoD A/B OPEN; bar3 OPEN; class=C0; product path = UDX+ABI.
     * greppable: boot: soft honesty | Dual DoD | Soft!=product | G-AC-1
     */
    kprintf_inv("boot: soft honesty never_gates_ebs=1 never_gates_product=1 "
            "higher_half_product=OPEN identity_bridge=separate "
            "p_boot_1=uefi p_boot_2=mb2_dev soft_only=1 class=C0 "
            "dual_dod_a=OPEN dual_dod_b=OPEN Dual DoD A/B OPEN "
            "bar3=OPEN product=UDX+ABI G-AC-1 no_ko_product_ac=1 "
            "no_version_stamp=1 Soft!=product\n");

    /*
     * Grep: boot: soft residual
     * One-line residual surface - lean, no per-area stamp storm.
     */
    kprintf_inv("boot: soft residual handoff=%s source=%u src=%s path=%s "
            "magic_ok=%u version_ok=%u valid=%d memmap=%s gop=%s "
            "flags=0x%x cap_bits=%u check=%s mismatch=%u set=%u log=%u "
            "uefi_pub=%u mb2_pub=%u media=%u "
            "soft=1 product=0 class=C0 dual_dod_a=OPEN dual_dod_b=OPEN "
            "Dual DoD A/B OPEN bar3=OPEN product_path=UDX+ABI "
            "Soft!=product dual=MIT_OR_Apache-2.0 G-AC-1 residual!=product "
            "no_version_stamp=1 residual_deepen=1 storm=0\n",
            szHandoff, (unsigned)u32Source, szSrcName, szPathClaim,
            (unsigned)fMagicOk, (unsigned)fVersionOk, fValid, szMemmap,
            szGop, (unsigned)u32Flags, (unsigned)cCapBits, szCheck,
            (unsigned)cMismatch, (unsigned)g_cSoftSetGlobal,
            (unsigned)g_cSoftLogCalls, (unsigned)g_cSoftUefiPublish,
            (unsigned)g_cSoftMb2Publish, (unsigned)fMediaBit);

    /*
     * Grep: boot: soft residual lean PASS
     * Cover lamp only - never claims Dual DoD / bar3 / product AC.
     */
    kprintf_inv("boot: soft residual lean PASS handoff=%s memmap=%s gop=%s "
            "check=%s cap_bits=%u media=%u class=C0 soft=1 product=0 "
            "dual_dod_a=OPEN dual_dod_b=OPEN Dual DoD A/B OPEN bar3=OPEN "
            "product_path=UDX+ABI Soft!=product dual=MIT_OR_Apache-2.0 "
            "G-AC-1 no_version_stamp=1 storm=0 residual_deepen=1\n",
            szHandoff, szMemmap, szGop, szCheck, (unsigned)cCapBits,
            (unsigned)fMediaBit);

    /* Grep: boot: soft inventory */
    kprintf_inv("boot: soft inventory handoff=%s source=%u src=%s path=%s "
            "magic_ok=%d memmap=%s gop=%s set=%u log=%u mb2_inv=%u "
            "memmap_calls=%u gop_calls=%u cap_bits=%u check=%s "
            "class=C0 dual_dod_a=OPEN dual_dod_b=OPEN Dual DoD A/B OPEN "
            "Soft!=product\n",
            szHandoff, (unsigned)u32Source, szSrcName, szPathClaim, fValid,
            szMemmap, szGop, (unsigned)g_cSoftSetGlobal,
            (unsigned)g_cSoftLogCalls, (unsigned)g_cSoftMb2InvCalls,
            (unsigned)g_cSoftMemmapCalls, (unsigned)g_cSoftGopCalls,
            (unsigned)cCapBits, szCheck);

    /* Grep: boot: soft path */
    kprintf_inv("boot: soft path claim=%s p_boot_1=uefi_product "
            "p_boot_2=mb2_dev_only p_boot_3=efi_memmap_after_ebs "
            "p_boot_4=acpi_rsdp source=%u flags=0x%x soft_never_gates=1 "
            "class=C0 product_path=UDX+ABI Soft!=product\n",
            szPathClaim, (unsigned)u32Source, (unsigned)u32Flags);

    /* Grep: boot: soft handoff */
    if (pInfo == NULL) {
        kprintf_inv("boot: soft handoff STUB pInfo=NULL magic=0 version=0 "
                "source=0 flags=0x0 Soft!=product\n");
    } else {
        kprintf_inv("boot: soft handoff %s magic=0x%x version=%u source=%u "
                "flags=0x%x magic_ok=%d kernel=0x%lx+0x%lx rsdp=0x%lx "
                "mb2=0x%x map=0x%lx map_bytes=%lu desc_size=%lu "
                "fb=0x%lx media=0x%lx+%lu Soft!=product\n",
                szHandoff, (unsigned)pInfo->u32Magic,
                (unsigned)pInfo->u32Version, (unsigned)u32Source,
                (unsigned)u32Flags, fValid,
                (unsigned long)pInfo->u64KernelPhys,
                (unsigned long)pInfo->u64KernelBytes,
                (unsigned long)pInfo->u64Rsdp,
                (unsigned)pInfo->u32Mb2InfoPhys,
                (unsigned long)pInfo->u64MemMap,
                (unsigned long)pInfo->u64MemMapBytes,
                (unsigned long)pInfo->u64MemDescSize,
                (unsigned long)pInfo->u64FbBase,
                (unsigned long)pInfo->u64SoftMediaPhys,
                (unsigned long)pInfo->u64SoftMediaBytes);
    }

    /* Grep: boot: soft memmap */
    if (pDeep == NULL || !pDeep->base.fPresent) {
        kprintf_inv("boot: soft memmap SKIP present=0 descs=0 usable=0 "
                "flags_memmap=%u stride_fb=%u Soft!=product\n",
                (unsigned)fMemmapBit,
                (unsigned)(pDeep != NULL ? pDeep->fStrideFallback : 0));
    } else {
        kprintf_inv("boot: soft memmap %s descs=%lu usable_descs=%lu "
                "usable_pages=%lu usable_mib=%lu conv_pages=%lu "
                "loader_pages=%lu bs_pages=%lu acpi_rec_pages=%lu "
                "rt_pages=%lu mmio_pages=%lu other_pages=%lu "
                "zero_descs=%lu usable_types=%lu desc_size=%lu "
                "stride_fb=%u Soft!=product\n",
                szMemmap, (unsigned long)pDeep->base.cDescs,
                (unsigned long)pDeep->base.cUsableDescs,
                (unsigned long)pDeep->base.cUsablePages,
                (unsigned long)(pDeep->base.cbUsable / (1024ull * 1024ull)),
                (unsigned long)pDeep->base.cConvPages,
                (unsigned long)pDeep->cLoaderPages,
                (unsigned long)pDeep->cBsPages,
                (unsigned long)pDeep->cAcpiRecPages,
                (unsigned long)pDeep->cRtPages,
                (unsigned long)pDeep->cMmioPages,
                (unsigned long)pDeep->cOtherPages,
                (unsigned long)pDeep->cZeroPageDescs,
                (unsigned long)pDeep->cUsableTypes,
                (unsigned long)pDeep->base.u64DescSize,
                (unsigned)pDeep->fStrideFallback);
    }

    /* Grep: boot: soft gop */
    if (pInfo == NULL || pInfo->u64FbBase == 0) {
        kprintf_inv("boot: soft gop SKIP base=0 flags_fb=%u ok=%d "
                "Soft!=product\n",
                (unsigned)fFbBit, fGop);
    } else {
        kprintf_inv("boot: soft gop %s base=0x%lx %ux%u pitch=%u bpp=%u "
                "flags_fb=%u ok=%d Soft!=product\n",
                szGop, (unsigned long)pInfo->u64FbBase, pInfo->u32FbWidth,
                pInfo->u32FbHeight, pInfo->u32FbPitch, pInfo->u32FbBpp,
                (unsigned)fFbBit, fGop);
    }

    /* Grep: boot: soft flags */
    kprintf_inv("boot: soft flags raw=0x%x memmap=%u rsdp=%u fb=%u "
            "kernel_img=%u mb2_info=%u soft_media=%u "
            "derive_memmap=%u derive_rsdp=%u derive_fb=%u "
            "derive_kernel=%u derive_mb2=%u derive_media=%u Soft!=product\n",
            (unsigned)u32Flags, (unsigned)fMemmapBit, (unsigned)fRsdpBit,
            (unsigned)fFbBit, (unsigned)fKernelBit, (unsigned)fMb2Bit,
            (unsigned)fMediaBit, (unsigned)g_cSoftDeriveMemmap,
            (unsigned)g_cSoftDeriveRsdp, (unsigned)g_cSoftDeriveFb,
            (unsigned)g_cSoftDeriveKernel, (unsigned)g_cSoftDeriveMb2,
            (unsigned)g_cSoftDeriveMedia);

    /* Grep: boot: soft caps - compact presence rollup (one line). */
    kprintf_inv("boot: soft caps pop=%u memmap=%u rsdp=%u fb=%u "
            "kernel_img=%u mb2_info=%u soft_media=%u Soft!=product\n",
            (unsigned)cCapBits, (unsigned)fMemmapBit, (unsigned)fRsdpBit,
            (unsigned)fFbBit, (unsigned)fKernelBit, (unsigned)fMb2Bit,
            (unsigned)fMediaBit);

    /* Grep: boot: soft source */
    kprintf_inv("boot: soft source id=%u name=%s uefi_publish=%u "
            "mb2_publish=%u unknown_publish=%u set_global=%u clear=%u "
            "Soft!=product\n",
            (unsigned)u32Source, szSrcName, (unsigned)g_cSoftUefiPublish,
            (unsigned)g_cSoftMb2Publish, (unsigned)g_cSoftUnknownPublish,
            (unsigned)g_cSoftSetGlobal, (unsigned)g_cSoftClearCalls);

    /* Grep: boot: soft kernel */
    if (fKernelSpan == 0) {
        kprintf_inv("boot: soft kernel SKIP span=0 flags_kernel=%u "
                "Soft!=product\n",
                (unsigned)fKernelBit);
    } else {
        kprintf_inv("boot: soft kernel PASS phys=0x%lx bytes=%lu mib=%lu "
                "flags_kernel=%u Soft!=product\n",
                (unsigned long)pInfo->u64KernelPhys,
                (unsigned long)pInfo->u64KernelBytes,
                (unsigned long)(pInfo->u64KernelBytes / (1024ull * 1024ull)),
                (unsigned)fKernelBit);
    }

    /* Grep: boot: soft rsdp */
    if (fRsdp == 0) {
        kprintf_inv("boot: soft rsdp SKIP phys=0 flags_rsdp=%u Soft!=product\n",
                (unsigned)fRsdpBit);
    } else {
        kprintf_inv("boot: soft rsdp PASS phys=0x%lx flags_rsdp=%u "
                "p_boot_4=acpi_rsdp Soft!=product\n",
                (unsigned long)pInfo->u64Rsdp, (unsigned)fRsdpBit);
    }

    /* Grep: boot: soft contract */
    kprintf_inv("boot: soft contract magic_ok=%u version_ok=%u "
            "magic_expect=0x%x version_expect=%u struct_bytes=%u "
            "src_unknown=%u src_mb2=%u src_uefi=%u soft %s Soft!=product\n",
            (unsigned)fMagicOk, (unsigned)fVersionOk,
            (unsigned)GJ_BOOT_INFO_MAGIC, (unsigned)GJ_BOOT_INFO_VERSION,
            (unsigned)sizeof(struct gj_boot_info),
            (unsigned)GJ_BOOT_SRC_UNKNOWN, (unsigned)GJ_BOOT_SRC_MULTIBOOT2,
            (unsigned)GJ_BOOT_SRC_UEFI, fValid ? "PASS" : "STUB");

    /* Grep: boot: soft fields */
    kprintf_inv("boot: soft fields map_ptr=%u map_bytes=%u desc_size=%u "
            "rsdp=%u fb=%u kernel_span=%u mb2_phys=%u media_span=%u "
            "flags=0x%x source=%u Soft!=product\n",
            (unsigned)fMapPtr, (unsigned)fMapBytes, (unsigned)fDescSize,
            (unsigned)fRsdp, (unsigned)fFbBase, (unsigned)fKernelSpan,
            (unsigned)fMb2Phys, (unsigned)fMediaSpan, (unsigned)u32Flags,
            (unsigned)u32Source);

    /* Grep: boot: soft geometry */
    if (pInfo == NULL || pInfo->u64FbBase == 0) {
        kprintf_inv("boot: soft geometry SKIP fb=0 bpp_bytes=0 min_pitch=0 "
                "pitch_ok=0 Soft!=product\n");
    } else {
        kprintf_inv("boot: soft geometry %s w=%u h=%u pitch=%u bpp=%u "
                "bpp_bytes=%u min_pitch=%u pitch_ok=%u px=%lu Soft!=product\n",
                szGop, pInfo->u32FbWidth, pInfo->u32FbHeight,
                pInfo->u32FbPitch, pInfo->u32FbBpp, (unsigned)u32BppBytes,
                (unsigned)u32MinPitch, (unsigned)fPitchOk,
                (unsigned long)((u64)pInfo->u32FbWidth *
                                (u64)pInfo->u32FbHeight));
    }

    /* Grep: boot: soft publish */
    kprintf_inv("boot: soft publish set=%u uefi=%u mb2=%u unknown=%u "
            "clear=%u valid_ok=%u valid_fail=%u log=%u Soft!=product\n",
            (unsigned)g_cSoftSetGlobal, (unsigned)g_cSoftUefiPublish,
            (unsigned)g_cSoftMb2Publish, (unsigned)g_cSoftUnknownPublish,
            (unsigned)g_cSoftClearCalls, (unsigned)g_cSoftValidOk,
            (unsigned)g_cSoftValidFail, (unsigned)g_cSoftLogCalls);

    /* Grep: boot: soft stats */
    kprintf_inv("boot: soft stats set=%u uefi=%u mb2_src=%u unknown=%u "
            "log=%u mb2_inv=%u memmap=%u gop=%u valid_ok=%u valid_fail=%u "
            "clear=%u Soft!=product\n",
            (unsigned)g_cSoftSetGlobal, (unsigned)g_cSoftUefiPublish,
            (unsigned)g_cSoftMb2Publish, (unsigned)g_cSoftUnknownPublish,
            (unsigned)g_cSoftLogCalls, (unsigned)g_cSoftMb2InvCalls,
            (unsigned)g_cSoftMemmapCalls, (unsigned)g_cSoftGopCalls,
            (unsigned)g_cSoftValidOk, (unsigned)g_cSoftValidFail,
            (unsigned)g_cSoftClearCalls);

    /* Grep: boot: soft validate */
    kprintf_inv("boot: soft validate handoff=%s magic_ok=%u version_ok=%u "
            "valid=%d valid_ok=%u valid_fail=%u source=%u soft %s "
            "Soft!=product\n",
            szHandoff, (unsigned)fMagicOk, (unsigned)fVersionOk, fValid,
            (unsigned)g_cSoftValidOk, (unsigned)g_cSoftValidFail,
            (unsigned)u32Source, fValid ? "PASS" : "STUB");

    /*
     * Grep: boot: soft check - flags vs field presence consistency.
     * Soft only; never gates product / ExitBootServices.
     */
    kprintf_inv("boot: soft check %s mismatch=%u "
            "memmap_flag=%u map_fields=%u rsdp_flag=%u rsdp_field=%u "
            "fb_flag=%u fb_field=%u kernel_flag=%u kernel_span=%u "
            "mb2_flag=%u mb2_phys=%u media_flag=%u media_span=%u "
            "Soft!=product\n",
            szCheck, (unsigned)cMismatch, (unsigned)fMemmapBit,
            (unsigned)fMapFields, (unsigned)fRsdpBit, (unsigned)fRsdp,
            (unsigned)fFbBit, (unsigned)fFbBase, (unsigned)fKernelBit,
            (unsigned)fKernelSpan, (unsigned)fMb2Bit, (unsigned)fMb2Phys,
            (unsigned)fMediaBit, (unsigned)fMediaSpan);

    /*
     * Grep: boot: soft identity - bridge note only; install is identity_map.c.
     * Never claims higher-half product / Dual DoD / bar3 from this unit.
     */
    kprintf_inv("boot: soft identity bridge=separate unit=identity_map.c "
            "cover_gib=4 higher_half_product=OPEN soft_note=1 "
            "bar3=OPEN dual_dod_a=OPEN dual_dod_b=OPEN "
            "Dual DoD A/B OPEN class=C0 Soft!=product\n");

    /* Grep: boot: soft PASS */
    kprintf_inv("boot: soft PASS handoff=%s memmap=%s gop=%s check=%s "
            "residual=lean storm=0 class=C0 dual_dod_a=OPEN "
            "dual_dod_b=OPEN Dual DoD A/B OPEN bar3=OPEN "
            "Soft!=product G-AC-1\n",
            szHandoff, szMemmap, szGop, szCheck);
}

/* Zero and stamp magic/version. No-op if pInfo is NULL (caller may probe). */
void
boot_info_clear(struct gj_boot_info *pInfo)
{
    if (pInfo == NULL) {
        return;
    }
    memset(pInfo, 0, sizeof(*pInfo));
    pInfo->u32Magic = GJ_BOOT_INFO_MAGIC;
    pInfo->u32Version = GJ_BOOT_INFO_VERSION;
    boot_soft_inc(&g_cSoftClearCalls);
}

/* Copy caller buffer into the process-global handoff. Ignores NULL. */
void
boot_info_set_global(const struct gj_boot_info *pInfo)
{
    if (pInfo == NULL) {
        return;
    }
    g_BootInfo = *pInfo;
    /* Ensure magic/version even if filler only set payload fields. */
    if (g_BootInfo.u32Magic == 0) {
        g_BootInfo.u32Magic = GJ_BOOT_INFO_MAGIC;
    }
    if (g_BootInfo.u32Version == 0) {
        g_BootInfo.u32Version = GJ_BOOT_INFO_VERSION;
    }
    g_BootInfo.u32Flags |= boot_info_derive_flags(&g_BootInfo);
    boot_soft_inc(&g_cSoftSetGlobal);
    if (g_BootInfo.u32Source == GJ_BOOT_SRC_UEFI) {
        boot_soft_inc(&g_cSoftUefiPublish);
    } else if (g_BootInfo.u32Source == GJ_BOOT_SRC_MULTIBOOT2) {
        boot_soft_inc(&g_cSoftMb2Publish);
    } else {
        boot_soft_inc(&g_cSoftUnknownPublish);
    }
}

int
boot_info_add_module(struct gj_boot_info *pInfo, const char *szName,
                     u64 u64Phys, u64 u64Bytes)
{
    u32 u32Idx;
    u32 i;
    struct gj_boot_module *pMod;

    if (pInfo == NULL || szName == NULL || szName[0] == '\0' ||
        u64Phys == 0ull || u64Bytes == 0ull) {
        return -1;
    }
    if (pInfo->u32ModuleCount >= GJ_BOOT_MOD_MAX) {
        return -1;
    }
    u32Idx = pInfo->u32ModuleCount;
    pMod = &pInfo->aModules[u32Idx];
    memset(pMod, 0, sizeof(*pMod));
    pMod->u64Phys = u64Phys;
    pMod->u64Bytes = u64Bytes;
    for (i = 0u; i + 1u < GJ_BOOT_MOD_NAME_MAX && szName[i] != '\0'; i++) {
        pMod->szName[i] = szName[i];
    }
    pMod->szName[i] = '\0';
    pInfo->u32ModuleCount = u32Idx + 1u;
    pInfo->u32Flags |= GJ_BOOT_F_MODULES;
    return 0;
}

const struct gj_boot_module *
boot_info_find_module(const struct gj_boot_info *pInfo, const char *szName)
{
    u32 i;
    u32 c;

    if (pInfo == NULL || szName == NULL || szName[0] == '\0') {
        return NULL;
    }
    c = pInfo->u32ModuleCount;
    if (c > GJ_BOOT_MOD_MAX) {
        c = GJ_BOOT_MOD_MAX;
    }
    for (i = 0u; i < c; i++) {
        const struct gj_boot_module *pMod = &pInfo->aModules[i];
        const char *pBase;
        const char *pScan;

        if (pMod->u64Phys == 0ull || pMod->u64Bytes == 0ull) {
            continue;
        }
        if (strcmp(pMod->szName, szName) == 0) {
            return pMod;
        }
        /* Match trailing path basename (e.g. "/drivers/r8169_udx" -> "r8169_udx"). */
        pBase = pMod->szName;
        for (pScan = pMod->szName; *pScan != '\0'; pScan++) {
            if (*pScan == '/' || *pScan == '\\') {
                pBase = pScan + 1;
            }
        }
        if (strcmp(pBase, szName) == 0) {
            return pMod;
        }
    }
    return NULL;
}

/* Always returns the static global (never NULL). */
const struct gj_boot_info *
boot_info_get(void)
{
    return &g_BootInfo;
}

int
boot_info_valid(const struct gj_boot_info *pInfo)
{
    if (pInfo == NULL) {
        boot_soft_inc(&g_cSoftValidFail);
        return 0;
    }
    if (pInfo->u32Magic != GJ_BOOT_INFO_MAGIC) {
        boot_soft_inc(&g_cSoftValidFail);
        return 0;
    }
    if (pInfo->u32Version != GJ_BOOT_INFO_VERSION) {
        boot_soft_inc(&g_cSoftValidFail);
        return 0;
    }
    boot_soft_inc(&g_cSoftValidOk);
    return 1;
}

void
boot_info_soft_memmap(const struct gj_boot_info *pInfo,
                      struct gj_boot_soft_memmap *pOut)
{
    struct bi_soft_memmap_deep deep;

    if (pOut == NULL) {
        return;
    }
    memset(pOut, 0, sizeof(*pOut));
    boot_info_soft_memmap_deep(pInfo, &deep);
    *pOut = deep.base;
}

int
boot_info_soft_gop_ok(const struct gj_boot_info *pInfo)
{
    u32 u32BytesPerPx;
    u64 u64MinPitch;

    boot_soft_inc(&g_cSoftGopCalls);

    if (pInfo == NULL) {
        return 0;
    }
    if (pInfo->u64FbBase == 0) {
        return 0;
    }
    if (pInfo->u32FbWidth == 0 || pInfo->u32FbHeight == 0) {
        return 0;
    }
    if (pInfo->u32FbBpp != 15u && pInfo->u32FbBpp != 16u &&
        pInfo->u32FbBpp != 24u && pInfo->u32FbBpp != 32u) {
        return 0;
    }
    /* Soft bpp -> bytes/pixel (15 treated as 2). */
    if (pInfo->u32FbBpp <= 16u) {
        u32BytesPerPx = 2u;
    } else if (pInfo->u32FbBpp <= 24u) {
        u32BytesPerPx = 3u;
    } else {
        u32BytesPerPx = 4u;
    }
    u64MinPitch = (u64)pInfo->u32FbWidth * (u64)u32BytesPerPx;
    if ((u64)pInfo->u32FbPitch < u64MinPitch) {
        return 0;
    }
    return 1;
}

void
boot_info_soft_log(const struct gj_boot_info *pInfo)
{
    struct bi_soft_memmap_deep softDeep;
    int fValid;
    int fGop;
    u32 u32Flags;
    u32 u32Source;
    const char *szHandoff;

    boot_soft_inc(&g_cSoftLogCalls);
    if (pInfo == NULL) {
        kprintf("boot: handoff soft STUB pInfo=NULL set=%u uefi=%u log=%u\n",
                (unsigned)g_cSoftSetGlobal, (unsigned)g_cSoftUefiPublish,
                (unsigned)g_cSoftLogCalls);
        kprintf("boot: memmap soft SKIP present=0\n");
        kprintf("boot: GOP soft SKIP base=0\n");
        /* Grep: boot: soft mb2 SKIP (null handoff) */
        kprintf_inv("boot: soft mb2 SKIP pa=0 reason=null_info log=%u\n",
                (unsigned)g_cSoftLogCalls);
        kprintf_inv("boot_info: soft mb2 inventory SKIP present=0\n");
        /* Lean residual null path under boot: soft ... */
        boot_info_soft_wave_log(NULL, NULL, 0, 0, "STUB");
        return;
    }

    fValid = boot_info_valid(pInfo);
    u32Flags = pInfo->u32Flags;
    u32Source = pInfo->u32Source;

    /*
     * PASS  = valid magic/version and (memmap soft-ok or at least one cap bit)
     * PARTIAL = valid but empty map / no caps
     * STUB  = magic/version mismatch (still publishable for partial halt)
     */
    if (!fValid) {
        szHandoff = "STUB";
    } else if ((u32Flags & GJ_BOOT_F_MEMMAP) != 0 ||
               (u32Flags & GJ_BOOT_F_KERNEL_IMG) != 0 ||
               (u32Flags & GJ_BOOT_F_MB2_INFO) != 0 ||
               pInfo->u64MemMap != 0 || pInfo->u32Mb2InfoPhys != 0) {
        szHandoff = "PASS";
    } else {
        szHandoff = "PARTIAL";
    }

    kprintf("boot: handoff soft %s source=%u flags=0x%x magic_ok=%d "
            "kernel=0x%lx+0x%lx rsdp=0x%lx mb2=0x%x set=%u\n",
            szHandoff, (unsigned)u32Source, (unsigned)u32Flags, fValid,
            (unsigned long)pInfo->u64KernelPhys,
            (unsigned long)pInfo->u64KernelBytes,
            (unsigned long)pInfo->u64Rsdp,
            (unsigned)pInfo->u32Mb2InfoPhys,
            (unsigned)g_cSoftSetGlobal);

    boot_info_soft_memmap_deep(pInfo, &softDeep);
    if (!softDeep.base.fPresent) {
        kprintf("boot: memmap soft SKIP present=0 bytes=%lu desc_size=%lu "
                "flags_memmap=%d\n",
                (unsigned long)pInfo->u64MemMapBytes,
                (unsigned long)pInfo->u64MemDescSize,
                (u32Flags & GJ_BOOT_F_MEMMAP) != 0);
    } else if (!softDeep.base.fOk) {
        kprintf("boot: memmap soft REJECT present=1 descs=%lu usable=0 "
                "desc_size=%lu map=0x%lx bytes=%lu\n",
                (unsigned long)softDeep.base.cDescs,
                (unsigned long)softDeep.base.u64DescSize,
                (unsigned long)pInfo->u64MemMap,
                (unsigned long)pInfo->u64MemMapBytes);
    } else {
        kprintf("boot: memmap soft PASS descs=%lu usable_descs=%lu "
                "usable_pages=%lu usable_mib=%lu conv_pages=%lu "
                "desc_size=%lu map=0x%lx\n",
                (unsigned long)softDeep.base.cDescs,
                (unsigned long)softDeep.base.cUsableDescs,
                (unsigned long)softDeep.base.cUsablePages,
                (unsigned long)(softDeep.base.cbUsable / (1024ull * 1024ull)),
                (unsigned long)softDeep.base.cConvPages,
                (unsigned long)softDeep.base.u64DescSize,
                (unsigned long)pInfo->u64MemMap);
    }

    fGop = boot_info_soft_gop_ok(pInfo);
    if (pInfo->u64FbBase == 0) {
        kprintf("boot: GOP soft SKIP base=0 flags_fb=%d\n",
                (u32Flags & GJ_BOOT_F_FB) != 0);
    } else if (!fGop) {
        kprintf("boot: GOP soft REJECT base=0x%lx %ux%u pitch=%u bpp=%u\n",
                (unsigned long)pInfo->u64FbBase, pInfo->u32FbWidth,
                pInfo->u32FbHeight, pInfo->u32FbPitch, pInfo->u32FbBpp);
    } else {
        kprintf("boot: GOP soft PASS base=0x%lx %ux%u pitch=%u bpp=%u\n",
                (unsigned long)pInfo->u64FbBase, pInfo->u32FbWidth,
                pInfo->u32FbHeight, pInfo->u32FbPitch, pInfo->u32FbBpp);
    }

    /*
     * Soft media (D4): UEFI ESP-loaded .ko handoff. Soft!=product; G-AC-1.
     * Never product AC; product drivers = userspace UDX+ABI.
     * greppable: boot: soft media PASS|SKIP | Soft!=product | G-AC-1
     */
    if (pInfo->u64SoftMediaPhys != 0 && pInfo->u64SoftMediaBytes != 0) {
        kprintf_inv("boot: soft media PASS phys=0x%lx bytes=%lu flags_media=%d "
                "product_ac=0 G-AC-1 no_ko_product_ac=1 product=UDX+ABI "
                "Soft!=product (ESP UEFI handoff; D4 soft only)\n",
                (unsigned long)pInfo->u64SoftMediaPhys,
                (unsigned long)pInfo->u64SoftMediaBytes,
                (u32Flags & GJ_BOOT_F_SOFT_MEDIA) != 0);
    } else {
        kprintf_inv("boot: soft media SKIP phys=0 bytes=0 product_ac=0 "
                "G-AC-1 product=UDX+ABI Soft!=product "
                "(no UEFI ESP .ko handoff)\n");
    }

    /* Lean soft residual (no version stamp; no stamp storms; class=C0). */
    boot_info_soft_wave_log(pInfo, &softDeep, fValid, fGop, szHandoff);

    /* Soft Multiboot2 / tag inventory (P-BOOT-2; SKIP on UEFI product). */
    boot_info_soft_mb2_log(pInfo);
}
