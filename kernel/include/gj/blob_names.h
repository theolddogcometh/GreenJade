/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * The spawn paths' historical symbol names, resolved at run time through
 * blob_store. Both ends are NULL when this boot does not carry the image.
 */
#ifndef GJ_BLOB_NAMES_H
#define GJ_BLOB_NAMES_H

#include <gj/blob_store.h>

#define GJ_BLOB_PTR(id)     ((const char *)gj_blob_data(id))
#define GJ_BLOB_PTR_END(id) ((const char *)gj_blob_data_end(id))

#define gj_init_elf_blob                  GJ_BLOB_PTR(GJ_BLOB_INIT)
#define gj_init_elf_blob_end              GJ_BLOB_PTR_END(GJ_BLOB_INIT)
#define gj_shell_elf_blob                 GJ_BLOB_PTR(GJ_BLOB_SHELL)
#define gj_shell_elf_blob_end             GJ_BLOB_PTR_END(GJ_BLOB_SHELL)
#define gj_ls_elf_blob                    GJ_BLOB_PTR(GJ_BLOB_LS)
#define gj_ls_elf_blob_end                GJ_BLOB_PTR_END(GJ_BLOB_LS)
#define gj_less_elf_blob                  GJ_BLOB_PTR(GJ_BLOB_LESS)
#define gj_less_elf_blob_end              GJ_BLOB_PTR_END(GJ_BLOB_LESS)
#define gj_ld_gj_elf_blob                 GJ_BLOB_PTR(GJ_BLOB_LD_GJ)
#define gj_ld_gj_elf_blob_end             GJ_BLOB_PTR_END(GJ_BLOB_LD_GJ)
#define gj_sessiond_elf_blob              GJ_BLOB_PTR(GJ_BLOB_SESSIOND)
#define gj_sessiond_elf_blob_end          GJ_BLOB_PTR_END(GJ_BLOB_SESSIOND)
#define gj_netstackd_elf_blob             GJ_BLOB_PTR(GJ_BLOB_NETSTACKD)
#define gj_netstackd_elf_blob_end         GJ_BLOB_PTR_END(GJ_BLOB_NETSTACKD)
#define gj_storaged_elf_blob              GJ_BLOB_PTR(GJ_BLOB_STORAGED)
#define gj_storaged_elf_blob_end          GJ_BLOB_PTR_END(GJ_BLOB_STORAGED)
#define gj_scsi_mid_elf_blob              GJ_BLOB_PTR(GJ_BLOB_SCSI_MID)
#define gj_scsi_mid_elf_blob_end          GJ_BLOB_PTR_END(GJ_BLOB_SCSI_MID)
#define gj_hda_client_elf_blob            GJ_BLOB_PTR(GJ_BLOB_HDA_CLIENT)
#define gj_hda_client_elf_blob_end        GJ_BLOB_PTR_END(GJ_BLOB_HDA_CLIENT)
#define gj_vfsd_elf_blob                  GJ_BLOB_PTR(GJ_BLOB_VFSD)
#define gj_vfsd_elf_blob_end              GJ_BLOB_PTR_END(GJ_BLOB_VFSD)
#define gj_ddi_host_elf_blob              GJ_BLOB_PTR(GJ_BLOB_DDI_HOST)
#define gj_ddi_host_elf_blob_end          GJ_BLOB_PTR_END(GJ_BLOB_DDI_HOST)
#define gj_xhci_udx_elf_blob              GJ_BLOB_PTR(GJ_BLOB_XHCI_UDX)
#define gj_xhci_udx_elf_blob_end          GJ_BLOB_PTR_END(GJ_BLOB_XHCI_UDX)
#define gj_rtl8168_udx_elf_blob           GJ_BLOB_PTR(GJ_BLOB_R8169_UDX)
#define gj_rtl8168_udx_elf_blob_end       GJ_BLOB_PTR_END(GJ_BLOB_R8169_UDX)
#define gj_openssh_sshd_elf_blob          GJ_BLOB_PTR(GJ_BLOB_SSHD)
#define gj_openssh_sshd_elf_blob_end      GJ_BLOB_PTR_END(GJ_BLOB_SSHD)

#endif /* GJ_BLOB_NAMES_H */
