/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Thin wrap of gj_net_eth_* (GJ_SYS_NET ops 28–31). Host libc has no GJ
 * syscall: return -1 / 0. Not KD-15 enforcement. Dual DoD B OPEN.
 */
#include <udx/netdev.h>

#if !defined(UDX_HOST_LIBC) || defined(GJ_FREESTANDING)
#include <gj/syscalls.h>
#endif

long
udx_netdev_inject(const void *pFrame, size_t cb)
{
#if defined(UDX_HOST_LIBC) && !defined(GJ_FREESTANDING)
    (void)pFrame;
    (void)cb;
    return -1;
#else
    {
        long n;

        n = gj_net_eth_inject(pFrame, cb);
        if (n >= 0 && pFrame != NULL && cb >= 14u) {
            udx_linux_rx_note(pFrame, (unsigned)cb);
        }
        return n;
    }
#endif
}

long
udx_netdev_tx_pull(void *pBuf, size_t cbMax)
{
#if defined(UDX_HOST_LIBC) && !defined(GJ_FREESTANDING)
    (void)pBuf;
    (void)cbMax;
    return 0;
#else
    return gj_net_eth_tx_pull(pBuf, cbMax);
#endif
}

long
udx_netdev_ready(int fArm)
{
#if defined(UDX_HOST_LIBC) && !defined(GJ_FREESTANDING)
    (void)fArm;
    return -1;
#else
    return gj_net_eth_udx_ready(fArm);
#endif
}

long
udx_netdev_set_mac(const u8 *pMac6)
{
#if defined(UDX_HOST_LIBC) && !defined(GJ_FREESTANDING)
    (void)pMac6;
    return -1;
#else
    return gj_net_eth_set_mac((const unsigned char *)pMac6);
#endif
}
