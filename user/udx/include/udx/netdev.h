/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * libudx wrap of GJ_SYS_NET (480) ops 28–31 (INJECT / TX_PULL / UDX_READY /
 * SET_MAC) so a future user-disk NIC ELF can use the net door without
 * editing rtl8168_udx.c.
 *
 * Library wrap only — not inject enforcement (KD-15). Does not program
 * 8168 BAR. In-tree rtl8168_udx is unlaunched. Dual DoD B OPEN.
 * Soft!=product. G-AC-1.
 */
#pragma once

#include <udx/types.h>

/** ETH_INJECT (28): linear frame into net_eth demux. Host libc: -1. */
long udx_netdev_inject(const void *pFrame, size_t cb);

/** ETH_TX_PULL (29): copy one queued TX frame. Host libc: 0. */
long udx_netdev_tx_pull(void *pBuf, size_t cbMax);

/** ETH_UDX_READY (30): fArm=1 arm / 0 drop. Host libc: -1. */
long udx_netdev_ready(int fArm);

/** ETH_SET_MAC (31): 6-byte station MAC. Host libc: -1. */
long udx_netdev_set_mac(const u8 *pMac6);

/* Hold 4: count a received frame. No-op on host libc. */
void udx_linux_rx_note(const void *pFrame, unsigned cb);

/* void *: the NAPI object type lives in linux/netdevice.h, which includes this. */
void udx_linux_napi_note(void *pNapi);
void udx_linux_napi_poll(void);
