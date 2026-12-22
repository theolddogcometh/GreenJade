/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Userspace ELF images: linked-in (GJ_EMBED_USERSPACE=1) or boot modules.
 */
#include <gj/blob_store.h>
#include <gj/boot_info.h>
#include <gj/config.h>
#include <gj/klog.h>
#include <gj/vmm.h>

#define BLOB_ARCHIVE_MODULE "gjblobs"
#define BLOB_NAME_MAX       32u
#define BLOB_ENTRY_MAX      32u

/* Layout written by scripts/make-blob-archive.py. */
struct blob_ar_hdr {
    u8  aMagic[8]; /* "GJBLOB1\0" */
    u32 cEntries;
    u32 u32Pad;
};

struct blob_ar_ent {
    char szName[BLOB_NAME_MAX];
    u64  u64Off;
    u64  cbData;
};

#define BLOB_WEAK(sym)                                 \
    extern const u8 sym[] __attribute__((weak));       \
    extern const u8 sym##_end[] __attribute__((weak))

BLOB_WEAK(gj_init_elf_blob);
BLOB_WEAK(gj_shell_elf_blob);
BLOB_WEAK(gj_ls_elf_blob);
BLOB_WEAK(gj_less_elf_blob);
BLOB_WEAK(gj_ld_gj_elf_blob);
BLOB_WEAK(gj_sessiond_elf_blob);
BLOB_WEAK(gj_netstackd_elf_blob);
BLOB_WEAK(gj_storaged_elf_blob);
BLOB_WEAK(gj_scsi_mid_elf_blob);
BLOB_WEAK(gj_hda_client_elf_blob);
BLOB_WEAK(gj_vfsd_elf_blob);
BLOB_WEAK(gj_ddi_host_elf_blob);
BLOB_WEAK(gj_xhci_udx_elf_blob);
BLOB_WEAK(gj_rtl8168_udx_elf_blob);
BLOB_WEAK(gj_openssh_sshd_elf_blob);
BLOB_WEAK(gj_openssh_sshd_session_elf_blob);
BLOB_WEAK(gj_openssh_sshd_auth_elf_blob);

struct blob_src {
    const char *szName;
    const u8   *pEmbed;
    const u8   *pEmbedEnd;
};

#define BLOB_SRC(name, sym) { name, sym, sym##_end }

static const struct blob_src s_aSrc[GJ_BLOB_COUNT] = {
    [GJ_BLOB_INIT] = BLOB_SRC("init", gj_init_elf_blob),
    [GJ_BLOB_SHELL] = BLOB_SRC("shell", gj_shell_elf_blob),
    [GJ_BLOB_LS] = BLOB_SRC("ls", gj_ls_elf_blob),
    [GJ_BLOB_LESS] = BLOB_SRC("less", gj_less_elf_blob),
    [GJ_BLOB_LD_GJ] = BLOB_SRC("ld_gj", gj_ld_gj_elf_blob),
    [GJ_BLOB_SESSIOND] = BLOB_SRC("sessiond", gj_sessiond_elf_blob),
    [GJ_BLOB_NETSTACKD] = BLOB_SRC("netstackd", gj_netstackd_elf_blob),
    [GJ_BLOB_STORAGED] = BLOB_SRC("storaged", gj_storaged_elf_blob),
    [GJ_BLOB_SCSI_MID] = BLOB_SRC("scsi_mid", gj_scsi_mid_elf_blob),
    [GJ_BLOB_HDA_CLIENT] = BLOB_SRC("hda_client", gj_hda_client_elf_blob),
    [GJ_BLOB_VFSD] = BLOB_SRC("vfsd", gj_vfsd_elf_blob),
    [GJ_BLOB_DDI_HOST] = BLOB_SRC("ddi_host", gj_ddi_host_elf_blob),
    [GJ_BLOB_XHCI_UDX] = BLOB_SRC("xhci_udx", gj_xhci_udx_elf_blob),
    [GJ_BLOB_R8169_UDX] = BLOB_SRC("r8169_udx", gj_rtl8168_udx_elf_blob),
    [GJ_BLOB_SSHD] = BLOB_SRC("sshd", gj_openssh_sshd_elf_blob),
    [GJ_BLOB_SSHD_SESSION] =
        BLOB_SRC("sshd_session", gj_openssh_sshd_session_elf_blob),
    [GJ_BLOB_SSHD_AUTH] =
        BLOB_SRC("sshd_auth", gj_openssh_sshd_auth_elf_blob),
};

static const u8 *s_apData[GJ_BLOB_COUNT];
static const u8 *s_apEnd[GJ_BLOB_COUNT];

/* Module bytes through HHDM, which every address space carries. */
static const u8 *
blob_module_va(const struct gj_boot_module *pMod)
{
    if (hhdm_ready() != 0) {
        return (const u8 *)(gj_vaddr_t)GJ_HHDM_VA(pMod->u64Phys);
    }
    return (const u8 *)(gj_vaddr_t)pMod->u64Phys;
}

static int
blob_name_eq(const char *szEnt, const char *szName)
{
    u32 i;

    for (i = 0u; i < BLOB_NAME_MAX; i++) {
        if (szEnt[i] != szName[i]) {
            return 0;
        }
        if (szName[i] == '\0') {
            return 1;
        }
    }
    return 0;
}

static void
blob_archive_resolve(void)
{
    const struct gj_boot_module *pMod =
        boot_info_find_module(boot_info_get(), BLOB_ARCHIVE_MODULE);
    const struct blob_ar_hdr *pHdr;
    const struct blob_ar_ent *pEnt;
    const u8 *pBase;
    u64 cbMod;
    u64 cbHead;
    u32 iEnt;
    u32 iId;

    if (pMod == NULL || pMod->u64Phys == 0ull ||
        pMod->u64Bytes < sizeof(*pHdr)) {
        return;
    }
    pBase = blob_module_va(pMod);
    cbMod = pMod->u64Bytes;
    pHdr = (const struct blob_ar_hdr *)(const void *)pBase;
    if (__builtin_memcmp(pHdr->aMagic, "GJBLOB1", 8) != 0 ||
        pHdr->cEntries > BLOB_ENTRY_MAX) {
        kprintf("blob: archive FAIL bad header\n");
        return;
    }
    cbHead = sizeof(*pHdr) + (u64)pHdr->cEntries * sizeof(*pEnt);
    if (cbHead > cbMod) {
        kprintf("blob: archive FAIL truncated table\n");
        return;
    }
    pEnt = (const struct blob_ar_ent *)(const void *)(pBase + sizeof(*pHdr));
    for (iEnt = 0u; iEnt < pHdr->cEntries; iEnt++) {
        u64 u64Off = pEnt[iEnt].u64Off;
        u64 cbData = pEnt[iEnt].cbData;

        if (u64Off < cbHead || u64Off > cbMod || cbData == 0ull ||
            cbData > cbMod - u64Off) {
            kprintf("blob: archive FAIL entry %u out of bounds\n",
                    (unsigned)iEnt);
            continue;
        }
        for (iId = 0u; iId < GJ_BLOB_COUNT; iId++) {
            if (s_apData[iId] == NULL &&
                blob_name_eq(pEnt[iEnt].szName, s_aSrc[iId].szName)) {
                s_apData[iId] = pBase + u64Off;
                s_apEnd[iId] = pBase + u64Off + cbData;
                break;
            }
        }
    }
}

void
gj_blob_store_init(void)
{
    const struct gj_boot_module *pNic;
    u32 cEmbed = 0u;
    u32 cModule = 0u;
    u32 cMissing = 0u;
    u32 iId;

    for (iId = 0u; iId < GJ_BLOB_COUNT; iId++) {
        if ((uintptr_t)s_aSrc[iId].pEmbed != 0u &&
            (uintptr_t)s_aSrc[iId].pEmbedEnd >
                (uintptr_t)s_aSrc[iId].pEmbed) {
            s_apData[iId] = s_aSrc[iId].pEmbed;
            s_apEnd[iId] = s_aSrc[iId].pEmbedEnd;
            cEmbed++;
        }
    }
    /* A NIC module overrides a linked-in copy (operator swaps the ESP file). */
    pNic = boot_info_find_module(boot_info_get(), "r8169_udx");
    if (pNic != NULL && pNic->u64Phys != 0ull && pNic->u64Bytes >= 64ull) {
        s_apData[GJ_BLOB_R8169_UDX] = blob_module_va(pNic);
        s_apEnd[GJ_BLOB_R8169_UDX] =
            s_apData[GJ_BLOB_R8169_UDX] + pNic->u64Bytes;
    }
    blob_archive_resolve();
    for (iId = 0u; iId < GJ_BLOB_COUNT; iId++) {
        if (s_apData[iId] == NULL) {
            cMissing++;
        } else if (s_apData[iId] != s_aSrc[iId].pEmbed) {
            cModule++;
        }
    }
    kprintf("blob: userspace images embed=%u module=%u missing=%u\n",
            (unsigned)cEmbed, (unsigned)cModule, (unsigned)cMissing);
    if (s_apData[GJ_BLOB_SSHD] == NULL) {
        kprintf("blob: no sshd; boot loader did not pass the gjblobs module\n");
    }
}

const u8 *
gj_blob_data(u32 u32Id)
{
    return u32Id < GJ_BLOB_COUNT ? s_apData[u32Id] : NULL;
}

const u8 *
gj_blob_data_end(u32 u32Id)
{
    return u32Id < GJ_BLOB_COUNT ? s_apEnd[u32Id] : NULL;
}
