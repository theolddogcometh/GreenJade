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
#include <linux/phy.h>
#include <linux/types.h>
#include <udx/dma.h>
#include <udx/mmio.h>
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
static struct net_device *g_pLinuxDev;
static unsigned g_uTxN;
static unsigned g_uRxN;
static unsigned g_uEt = 0xffffu;
static int g_fArp;
static int g_nLinkShown = -1;
static int g_nTxSt;

static char
gj_hold_hex(unsigned uNibble)
{
    uNibble &= 0xfu;
    if (uNibble < 10u) {
        return (char)('0' + uNibble);
    }
    return (char)('a' + (uNibble - 10u));
}

static void
gj_hold4_paint(int nLink)
{
    char aPin[48];
    unsigned uTx;
    unsigned uRx;
    unsigned uEt;
    unsigned i;

    uTx = g_uTxN;
    uRx = g_uRxN;
    if (uTx > 99u) {
        uTx = 99u;
    }
    if (uRx > 99u) {
        uRx = 99u;
    }
    uEt = g_uEt;
    i = 0;
    aPin[i++] = 'L';
    aPin[i++] = 'N';
    aPin[i++] = 'K';
    aPin[i++] = '=';
    aPin[i++] = (nLink != 0) ? '1' : '0';
    aPin[i++] = ' ';
    aPin[i++] = 'T';
    aPin[i++] = 'X';
    aPin[i++] = '=';
    aPin[i++] = (char)('0' + (uTx / 10u));
    aPin[i++] = (char)('0' + (uTx % 10u));
    aPin[i++] = ' ';
    aPin[i++] = 'E';
    aPin[i++] = 'T';
    aPin[i++] = '=';
    if (uEt == 0xffffu) {
        aPin[i++] = '-';
        aPin[i++] = '-';
        aPin[i++] = '-';
        aPin[i++] = '-';
    } else {
        aPin[i++] = gj_hold_hex(uEt >> 12);
        aPin[i++] = gj_hold_hex(uEt >> 8);
        aPin[i++] = gj_hold_hex(uEt >> 4);
        aPin[i++] = gj_hold_hex(uEt);
    }
    aPin[i++] = ' ';
    aPin[i++] = 'R';
    aPin[i++] = 'X';
    aPin[i++] = '=';
    aPin[i++] = (char)('0' + (uRx / 10u));
    aPin[i++] = (char)('0' + (uRx % 10u));
    aPin[i++] = ' ';
    aPin[i++] = 'A';
    aPin[i++] = 'R';
    aPin[i++] = 'P';
    aPin[i++] = '=';
    aPin[i++] = (g_fArp != 0) ? '1' : '0';
    aPin[i++] = ' ';
    aPin[i++] = 'S';
    aPin[i++] = 'T';
    aPin[i++] = '=';
    aPin[i++] = (char)('0' + (g_nTxSt < 0 ? 0 : (g_nTxSt % 10)));
    aPin[i] = '\0';
    (void)udx_dma_panel_hold(4u, aPin);
}

void
udx_linux_rx_note(const void *pFrame, unsigned cb)
{
    const unsigned char *p = (const unsigned char *)pFrame;
    unsigned uEt;

    if (p == NULL || cb < 14u) {
        return;
    }
    if (g_uRxN < 99u) {
        g_uRxN++;
    }
    uEt = ((unsigned)p[12] << 8) | (unsigned)p[13];
    g_uEt = uEt;
    if (uEt == 0x0806u) {
        g_fArp = 1;
    }
    gj_hold4_paint(g_nLinkShown < 0 ? 0 : g_nLinkShown);
}

void
udx_linux_netdev_note(struct net_device *dev)
{
    g_pLinuxDev = dev;
}

void
udx_linux_link_poll(void)
{
    static u32 s_u32N;
    static int s_nLast = -1;
    static u32 s_u32Kick;
    static u8 s_u8LastPhyst;
    static int s_nPhystN;
    struct phy_device *pPhy;
    u8 u8Physt;
    int nLink;
    int nMac;

    if (g_pLinuxDev == NULL || g_pLinuxDev->phydev == NULL) {
        return;
    }
    s_u32N++;
    pPhy = g_pLinuxDev->phydev;
    gj_phy_read_status(pPhy);
    nLink = (pPhy->link != 0) ? 1 : 0;
    nMac = 0;
    if (nLink == 0) {
        extern int gj_mac_link_apply(struct phy_device *, struct net_device *)
            __attribute__((weak));

        /* Kick every 8th sample, at most 16, so autoneg is not
         * restarted four times in one burst. */
        if (gj_mac_link_apply != NULL) {
            nMac = gj_mac_link_apply(pPhy, g_pLinuxDev);
            if (nMac > 0) {
                nLink = 1;
            } else if (nMac == 0 && (s_u32N & 7u) == 1u && s_u32Kick < 16u) {
                s_u32Kick++;
                gj_phy_kick_link(pPhy);
            }
        } else if ((s_u32N & 7u) == 1u && s_u32Kick < 16u) {
            s_u32Kick++;
            gj_phy_kick_link(pPhy);
        }
    }
    /* PHYstatus 0x6c, link bit 0x2. */
    if (s_nPhystN < 8) {
        extern u8 udx_linux_physt_slot0(void);

        u8Physt = udx_linux_physt_slot0();
        if (s_nPhystN == 0 || u8Physt != s_u8LastPhyst) {
            s_u8LastPhyst = u8Physt;
            s_nPhystN++;
            udx_printk("linux: r8169: physt=0x%02x nMac=%d phy=%d\n",
                       (unsigned)u8Physt, nMac, nLink);
        }
    }
    g_nLinkShown = nLink;
    /* mac < 0: MAC link, no speed bit. Do not kick and do not notify. */
    if (nMac < 0) {
        s_nLast = nLink;
    } else if (nLink != s_nLast) {
        s_nLast = nLink;
        gj_phy_notify(pPhy);
        udx_printk("linux: r8169: phy link=%d\n", nLink);
    }
    /* Hold 4 is the live TX/RX/ethertype row. */
    gj_hold4_paint(nLink);
}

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
    static int s_nLast = -2;
    static unsigned s_uN;
    int nBudget;
    int nWork;

    if (g_pNapi == NULL || g_pNapi->enabled == 0 || g_pNapi->poll == NULL ||
        g_pNapi->running != 0) {
        return;
    }
    nBudget = (g_pNapi->weight > 0) ? g_pNapi->weight : 64;
    if (s_uN == 0u) {
        udx_printk("linux: r8169: napi enter Dual_DoD_B=OPEN\n");
    }
    g_pNapi->running = 1;
    g_pNapi->scheduled = 1;
    nWork = g_pNapi->poll(g_pNapi, nBudget);
    g_pNapi->running = 0;
    if (nWork < nBudget) {
        g_pNapi->scheduled = 0;
    }
    if (s_uN < 4u || nWork != s_nLast) {
        udx_printk("linux: r8169: napi work=%d Dual_DoD_B=OPEN\n", nWork);
    }
    s_nLast = nWork;
    if (s_uN < 4u) {
        s_uN++;
    }
    udx_linux_tx_service(g_pNapi->dev);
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
        if (nLen >= 14) {
            unsigned uEt;

            uEt = ((unsigned)aFrame[12] << 8) | (unsigned)aFrame[13];
            g_uEt = uEt;
            if (uEt == 0x0806u) {
                g_fArp = 1;
            }
        }
        if (g_uTxN < 99u) {
            g_uTxN++;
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
        g_nTxSt = (int)tx;
        gj_hold4_paint(g_nLinkShown < 0 ? 0 : g_nLinkShown);
        if (tx != NETDEV_TX_OK) {
            udx_skb_free(skb);
            break;
        }
    }
}
