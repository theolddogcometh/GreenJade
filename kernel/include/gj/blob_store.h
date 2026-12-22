/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Userspace ELF images the kernel spawns or execs. The default build does not
 * link them into greenjade.elf: the boot loader hands over a "gjblobs" archive
 * module (built by scripts/make-blob-archive.py), and the NIC driver as its own
 * "r8169_udx" module. GJ_EMBED_USERSPACE=1 links them in instead.
 */
#ifndef GJ_BLOB_STORE_H
#define GJ_BLOB_STORE_H

#include <gj/types.h>

#define GJ_BLOB_INIT          0u
#define GJ_BLOB_SHELL         1u
#define GJ_BLOB_LS            2u
#define GJ_BLOB_LESS          3u
#define GJ_BLOB_LD_GJ         4u
#define GJ_BLOB_SESSIOND      5u
#define GJ_BLOB_NETSTACKD     6u
#define GJ_BLOB_STORAGED      7u
#define GJ_BLOB_SCSI_MID      8u
#define GJ_BLOB_HDA_CLIENT    9u
#define GJ_BLOB_VFSD          10u
#define GJ_BLOB_DDI_HOST      11u
#define GJ_BLOB_XHCI_UDX      12u
#define GJ_BLOB_R8169_UDX     13u
#define GJ_BLOB_SSHD          14u
#define GJ_BLOB_SSHD_SESSION  15u
#define GJ_BLOB_SSHD_AUTH     16u
#define GJ_BLOB_COUNT         17u

/** Resolve every image once. Call after boot info parse and HHDM init. */
void gj_blob_store_init(void);

/** First byte of the image, or NULL if this boot does not carry it. */
const u8 *gj_blob_data(u32 u32Id);

/** One past the last byte, or NULL with gj_blob_data(). */
const u8 *gj_blob_data_end(u32 u32Id);

#endif /* GJ_BLOB_STORE_H */
