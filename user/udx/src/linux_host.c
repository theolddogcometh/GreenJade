/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Delay and firmware file load for the userspace Linux driver host.
 * Not a .ko. Dual DoD A/B OPEN.
 */
#if defined(UDX_HOST_LIBC)
#define _POSIX_C_SOURCE 200809L
#endif
#include <linux/firmware.h>
#include <linux/netdevice.h>
#include <linux/types.h>
#if defined(UDX_HOST_LIBC)
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#else
#include <gj/syscalls.h>
#endif

#define UDX_FW_MAX (64u * 1024u)

static u8 g_aFw[UDX_FW_MAX];
static struct firmware g_Fw;
static int g_fFwLive;
/* One process-wide NAPI. A header static would be a separate copy per .c. */
static struct napi_struct *g_pNapi;

void
udx_linux_usleep(unsigned long uSec)
{
    if (uSec == 0) {
        return;
    }
#if defined(UDX_HOST_LIBC)
    {
        struct timespec ts;

        ts.tv_sec = (time_t)(uSec / 1000000ul);
        ts.tv_nsec = (long)((uSec % 1000000ul) * 1000ul);
        (void)nanosleep(&ts, NULL);
    }
#else
    {
        struct {
            long long tv_sec;
            long long tv_nsec;
        } ts;

        ts.tv_sec = (long long)(uSec / 1000000ul);
        ts.tv_nsec = (long long)(uSec % 1000000ul) * 1000ll;
        (void)linux_nanosleep(&ts, NULL);
    }
#endif
}

static int
gj_fw_copy(char *pDst, unsigned int cbDst, const char *szA, const char *szB)
{
    unsigned int i;
    unsigned int j;

    if (pDst == NULL || cbDst == 0) {
        return -1;
    }
    i = 0;
    if (szA != NULL) {
        for (; szA[i] != 0; i++) {
            if (i + 1u >= cbDst) {
                return -1;
            }
            pDst[i] = szA[i];
        }
    }
    if (szB != NULL) {
        for (j = 0; szB[j] != 0; j++) {
            if (i + 1u >= cbDst) {
                return -1;
            }
            pDst[i] = szB[j];
            i++;
        }
    }
    pDst[i] = 0;
    return 0;
}

static long
gj_fw_read(const char *szPath, u8 *pBuf, unsigned int cbMax)
{
    long nFd;
    unsigned int nGot;
    long nRd;

    if (szPath == NULL || pBuf == NULL || cbMax == 0) {
        return -1;
    }
#if defined(UDX_HOST_LIBC)
    nFd = (long)open(szPath, O_RDONLY);
#else
    nFd = linux_open(szPath, GJ_O_RDONLY, 0);
#endif
    if (nFd < 0) {
        return -1;
    }
    nGot = 0;
    for (;;) {
        if (nGot >= cbMax) {
#if defined(UDX_HOST_LIBC)
            (void)close((int)nFd);
#else
            (void)linux_close((int)nFd);
#endif
            return -2;
        }
#if defined(UDX_HOST_LIBC)
        nRd = (long)read((int)nFd, pBuf + nGot, (size_t)(cbMax - nGot));
#else
        nRd = linux_read((int)nFd, pBuf + nGot, (size_t)(cbMax - nGot));
#endif
        if (nRd < 0) {
#if defined(UDX_HOST_LIBC)
            (void)close((int)nFd);
#else
            (void)linux_close((int)nFd);
#endif
            return -1;
        }
        if (nRd == 0) {
            break;
        }
        nGot += (unsigned int)nRd;
    }
#if defined(UDX_HOST_LIBC)
    (void)close((int)nFd);
#else
    (void)linux_close((int)nFd);
#endif
    return (long)nGot;
}

int
udx_linux_request_firmware(const struct firmware **ppFw, const char *szName)
{
    char aPath[256];
    const char *aPre[3];
    unsigned int i;
    long nGot;

    if (ppFw == NULL || szName == NULL || szName[0] == 0) {
        return -EINVAL;
    }
    *ppFw = NULL;
    if (g_fFwLive) {
        return -EBUSY;
    }
    aPre[0] = "";
    aPre[1] = "/lib/firmware/";
    aPre[2] = "/linux-drivers/firmware/";
    nGot = -1;
    for (i = 0; i < 3u; i++) {
        if (gj_fw_copy(aPath, (unsigned int)sizeof aPath, aPre[i], szName) != 0) {
            continue;
        }
        nGot = gj_fw_read(aPath, g_aFw, UDX_FW_MAX);
        if (nGot > 0) {
            break;
        }
        if (nGot == -2) {
            return -E2BIG;
        }
    }
    if (nGot <= 0) {
        return -ENOENT;
    }
    g_Fw.data = g_aFw;
    g_Fw.size = (unsigned long)nGot;
    g_fFwLive = 1;
    *ppFw = &g_Fw;
    return 0;
}

void
udx_linux_release_firmware(const struct firmware *pFw)
{
    if (pFw == NULL) {
        return;
    }
    g_Fw.data = NULL;
    g_Fw.size = 0;
    g_fFwLive = 0;
}

void
udx_linux_napi_note(void *pNapi)
{
    g_pNapi = (struct napi_struct *)pNapi;
}

void
udx_linux_napi_poll(void)
{
    if (g_pNapi == NULL || g_pNapi->enabled == 0 || g_pNapi->poll == NULL ||
        g_pNapi->running != 0) {
        return;
    }
    __napi_schedule(g_pNapi);
}

/*
 * One pull, then that frame's start_xmit. Log both lengths.
 * Prefix linux: r8169: so udx_printk emits it. Cap 512.
 * Log only. Dual DoD B OPEN.
 */
void
udx_linux_tx_service(struct net_device *dev)
{
    u8 aFrame[ETH_FRAME_LEN];
    static unsigned s_uN;

    if (dev == NULL || dev->netdev_ops == NULL ||
        dev->netdev_ops->ndo_start_xmit == NULL) {
        return;
    }
    while (!netif_queue_stopped(dev)) {
        struct sk_buff *skb;
        netdev_tx_t tx;
        long nLen;

        nLen = udx_netdev_tx_pull(aFrame, sizeof aFrame);
        if (nLen <= 0) {
            break;
        }
        if (s_uN < 512u) {
            s_uN++;
            udx_printk("linux: r8169: tx pull len=%ld\n", nLen);
        }
        skb = napi_alloc_skb(NULL, (unsigned int)nLen);
        if (skb == NULL) {
            if (s_uN < 512u) {
                s_uN++;
                udx_printk("linux: r8169: tx xmit noskb len=%ld\n", nLen);
            }
            break;
        }
        memcpy(skb->data, aFrame, (size_t)nLen);
        skb->len = (unsigned int)nLen;
        skb->tail = skb->data + nLen;
        skb->dev = dev;
        (void)eth_type_trans(skb, dev);
        /*
         * Do not set CHECKSUM_PARTIAL. r8169 then sets
         * TD1_IPv4_CS and TD1_TCP_CS, and the banner
         * never left the chip. Software checksum stays
         * in the frame. Dual DoD B OPEN.
         */
        tx = dev->netdev_ops->ndo_start_xmit(skb, dev);
        if (s_uN < 512u) {
            s_uN++;
            udx_printk("linux: r8169: tx xmit len=%ld st=%d\n", nLen,
                       (int)tx);
        }
        if (tx != NETDEV_TX_OK) {
            udx_skb_free(skb);
            break;
        }
    }
}
