/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Compile-time Ethernet address helpers. Not a .ko loader (G-AC-1).
 * Dual DoD A/B OPEN.
 */
#pragma once

#include <udx/types.h>

#define ETH_ALEN 6
#define ETH_HLEN 14
#define ETH_DATA_LEN 1500
/* Untagged frame, no FCS. This is what dev->mtu tells r8169. */
#define ETH_FRAME_LEN (ETH_HLEN + ETH_DATA_LEN)
#define ETH_ZLEN 60
#define ETH_FCS_LEN 4
#define VLAN_HLEN 4
#define VLAN_ETH_HLEN 18
#define ETH_P_IP    0x0800
#define ETH_P_IPV6  0x86DD
#define ETH_P_8021Q 0x8100
#define ETH_P_PAUSE 0x8808

#define NET_ADDR_PERM   0
#define NET_ADDR_RANDOM 1

static inline int
is_multicast_ether_addr(const u8 *pAddr)
{
    return pAddr != NULL && (pAddr[0] & 0x01) != 0;
}

static inline int
is_broadcast_ether_addr(const u8 *pAddr)
{
    u32 iByte;

    if (pAddr == NULL) {
        return 0;
    }
    for (iByte = 0; iByte < ETH_ALEN; iByte++) {
        if (pAddr[iByte] != 0xff) {
            return 0;
        }
    }
    return 1;
}

/* Locally administered, not a hardware RNG. */
static inline void
eth_random_addr(u8 *pAddr)
{
    static u8 s_u8N = 1;

    if (pAddr == NULL) {
        return;
    }
    pAddr[0] = 0x02;
    pAddr[1] = 0x00;
    pAddr[2] = 0x00;
    pAddr[3] = 0x81;
    pAddr[4] = 0x69;
    pAddr[5] = s_u8N++;
}

static inline void
eth_zero_addr(u8 *pAddr)
{
    u32 iByte;

    if (pAddr == NULL) {
        return;
    }
    for (iByte = 0; iByte < ETH_ALEN; iByte++) {
        pAddr[iByte] = 0;
    }
}

static inline int
is_zero_ether_addr(const u8 *pAddr)
{
    u32 iByte;

    if (pAddr == NULL) {
        return 1;
    }
    for (iByte = 0; iByte < ETH_ALEN; iByte++) {
        if (pAddr[iByte] != 0) {
            return 0;
        }
    }
    return 1;
}

static inline int
is_valid_ether_addr(const u8 *pAddr)
{
    return !is_multicast_ether_addr(pAddr) && !is_zero_ether_addr(pAddr);
}

static inline void
ether_addr_copy(u8 *pDst, const u8 *pSrc)
{
    u32 iByte;

    if (pDst == NULL || pSrc == NULL) {
        return;
    }
    for (iByte = 0; iByte < ETH_ALEN; iByte++) {
        pDst[iByte] = pSrc[iByte];
    }
}
