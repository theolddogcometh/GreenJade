/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Compile-time Linux netdev names over UDX NET 480 ops 28–31.
 * Not a .ko loader (G-AC-1). register_netdev sets the MAC and does not
 * arm ETH_UDX_READY. Dual DoD B OPEN.
 */
#pragma once

#include <linux/delay.h>
#include <linux/device.h>
#include <linux/etherdevice.h>
#include <linux/ethtool.h>
#include <linux/skbuff.h>
#include <linux/spinlock.h>
#include <linux/types.h>
#include <linux/workqueue.h>
#include <stdlib.h>
#include <udx/netdev.h>

#define NETDEV_ALIGN 32
#define NETIF_F_SG              (1ULL << 0)
#define NETIF_F_IP_CSUM         (1ULL << 1)
#define NETIF_F_IPV6_CSUM       (1ULL << 2)
#define NETIF_F_RXCSUM          (1ULL << 3)
#define NETIF_F_TSO             (1ULL << 4)
#define NETIF_F_TSO6            (1ULL << 5)
#define NETIF_F_HIGHDMA         (1ULL << 6)
#define NETIF_F_HW_VLAN_CTAG_RX (1ULL << 7)
#define NETIF_F_HW_VLAN_CTAG_TX (1ULL << 8)
#define NETIF_F_RXALL           (1ULL << 9)
#define NETIF_F_RXFCS           (1ULL << 10)
#define NETIF_F_HW_CSUM         (NETIF_F_IP_CSUM | NETIF_F_IPV6_CSUM)
#define NETIF_F_ALL_TSO         (NETIF_F_TSO | NETIF_F_TSO6)
#define NETIF_F_GSO_SOFTWARE    NETIF_F_ALL_TSO
#define NETIF_F_CSUM_MASK       (NETIF_F_IP_CSUM | NETIF_F_IPV6_CSUM | NETIF_F_HW_CSUM)

#define IFF_UP        (1u << 0)
#define IFF_BROADCAST (1u << 1)
#define IFF_PROMISC   (1u << 8)
#define IFF_ALLMULTI  (1u << 9)
#define IFF_MULTICAST (1u << 12)
#define IFF_LIVE_ADDR_CHANGE (1u << 28)

enum netdev_tx {
    NETDEV_TX_OK = 0,
    NETDEV_TX_BUSY = 16
};
typedef enum netdev_tx netdev_tx_t;

struct rtnl_link_stats64 {
    u64 rx_packets;
    u64 tx_packets;
    u64 rx_bytes;
    u64 tx_bytes;
    u64 rx_errors;
    u64 tx_errors;
    u64 rx_dropped;
    u64 tx_dropped;
    u64 multicast;
    u64 collisions;
    u64 rx_length_errors;
    u64 rx_crc_errors;
    u64 rx_frame_errors;
    u64 rx_fifo_errors;
    u64 rx_missed_errors;
    u64 tx_aborted_errors;
    u64 tx_carrier_errors;
    u64 tx_fifo_errors;
    u64 tx_heartbeat_errors;
    u64 tx_window_errors;
};

struct net_device_stats {
    unsigned long rx_packets;
    unsigned long tx_packets;
    unsigned long rx_bytes;
    unsigned long tx_bytes;
    unsigned long rx_errors;
    unsigned long tx_errors;
    unsigned long rx_dropped;
    unsigned long tx_dropped;
    unsigned long multicast;
    unsigned long collisions;
    unsigned long rx_length_errors;
    unsigned long rx_crc_errors;
    unsigned long rx_frame_errors;
    unsigned long rx_fifo_errors;
    unsigned long rx_missed_errors;
    unsigned long tx_aborted_errors;
    unsigned long tx_carrier_errors;
    unsigned long tx_fifo_errors;
    unsigned long tx_heartbeat_errors;
    unsigned long tx_window_errors;
};

struct net_device;
struct ifreq;
struct phy_device;
struct napi_struct {
    int (*poll)(struct napi_struct *napi, int budget);
    struct net_device *dev;
    int weight;
    int enabled;
    int scheduled;
    int running;
};

struct net_device_ops {
    int (*ndo_open)(struct net_device *dev);
    int (*ndo_stop)(struct net_device *dev);
    void (*ndo_get_stats64)(struct net_device *dev, struct rtnl_link_stats64 *stats);
    netdev_tx_t (*ndo_start_xmit)(struct sk_buff *skb, struct net_device *dev);
    netdev_features_t (*ndo_features_check)(struct sk_buff *skb, struct net_device *dev,
                                           netdev_features_t features);
    void (*ndo_tx_timeout)(struct net_device *dev, unsigned int txqueue);
    int (*ndo_validate_addr)(struct net_device *dev);
    int (*ndo_change_mtu)(struct net_device *dev, int new_mtu);
    netdev_features_t (*ndo_fix_features)(struct net_device *dev, netdev_features_t features);
    int (*ndo_set_features)(struct net_device *dev, netdev_features_t features);
    int (*ndo_set_mac_address)(struct net_device *dev, void *addr);
    int (*ndo_eth_ioctl)(struct net_device *dev, struct ifreq *ifr, int cmd);
    void (*ndo_set_rx_mode)(struct net_device *dev);
    void (*ndo_poll_controller)(struct net_device *dev);
};

struct net_device {
    char name[16];
    unsigned char dev_addr[ETH_ALEN];
    unsigned char perm_addr[ETH_ALEN];
    u8 mac[ETH_ALEN];
    int mtu;
    int max_mtu;
    int min_mtu;
    unsigned int flags;
    unsigned int priv_flags;
    unsigned char addr_assign_type;
    int wol_enabled;
    int watchdog_timeo;
    int carrier_on;
    int q_stopped;
    struct device dev;
    const struct net_device_ops *netdev_ops;
    const struct ethtool_ops *ethtool_ops;
    struct phy_device *phydev;
    netdev_features_t features;
    netdev_features_t hw_features;
    netdev_features_t vlan_features;
    netdev_features_t wanted_features;
    struct net_device_stats stats;
    void *tstats;
    void *priv;
};

#define SET_NETDEV_DEV(ndev, pParent) \
    do { if (ndev) (ndev)->dev.parent = (pParent); } while (0)

static inline unsigned long
gj_netdev_priv_off(void)
{
    return (sizeof(struct net_device) + (NETDEV_ALIGN - 1)) & ~(unsigned long)(NETDEV_ALIGN - 1);
}

static inline void *
netdev_priv(const struct net_device *pDev)
{
    if (pDev == NULL) {
        return NULL;
    }
    return (void *)((unsigned char *)pDev + gj_netdev_priv_off());
}

static inline struct net_device *
alloc_etherdev_mqs(int sizeof_priv, unsigned int txqs, unsigned int rxqs)
{
    struct net_device *dev;
    size_t cb;

    (void)txqs;
    (void)rxqs;
    cb = gj_netdev_priv_off() + (size_t)sizeof_priv;
    dev = (struct net_device *)calloc(1, cb);
    if (dev == NULL) {
        return NULL;
    }
    dev->mtu = ETH_DATA_LEN;
    dev->max_mtu = ETH_DATA_LEN;
    dev->min_mtu = ETH_ZLEN;
    dev->flags = IFF_BROADCAST | IFF_MULTICAST;
    return dev;
}

#define alloc_etherdev(sizeof_priv) alloc_etherdev_mqs((sizeof_priv), 1, 1)

static inline struct net_device *
devm_alloc_etherdev_mqs(struct device *parent, int sizeof_priv,
                        unsigned int txqs, unsigned int rxqs)
{
    struct net_device *dev;

    dev = alloc_etherdev_mqs(sizeof_priv, txqs, rxqs);
    if (dev != NULL && parent != NULL) {
        parent->managed = dev;
        dev->dev.parent = parent;
    }
    return dev;
}

#define devm_alloc_etherdev(parent, sizeof_priv) \
    devm_alloc_etherdev_mqs((parent), (sizeof_priv), 1, 1)

static inline void eth_hw_addr_set(struct net_device *dev, const u8 *addr)
{
    u32 i;
    int fPerm;

    if (dev == NULL || addr == NULL) {
        return;
    }
    fPerm = is_zero_ether_addr(dev->perm_addr);
    for (i = 0; i < ETH_ALEN; i++) {
        dev->dev_addr[i] = addr[i];
        dev->mac[i] = addr[i];
        if (fPerm) {
            dev->perm_addr[i] = addr[i];
        }
    }
}

static inline int eth_validate_addr(struct net_device *dev)
{
    if (dev == NULL) {
        return -EINVAL;
    }
    return is_valid_ether_addr(dev->dev_addr) ? 0 : -EINVAL;
}

static inline int
eth_platform_get_mac_address(struct device *dev, u8 *mac)
{
    (void)dev;
    (void)mac;
    return -ENODEV;
}

static inline __be16 eth_type_trans(struct sk_buff *skb, struct net_device *dev)
{
    const u8 *p;
    u16 be;

    if (skb == NULL || skb->data == NULL) {
        return 0;
    }
    skb->dev = dev;
    p = skb->data;
    if (is_broadcast_ether_addr(p)) {
        skb->pkt_type = PACKET_BROADCAST;
    } else if (is_multicast_ether_addr(p)) {
        skb->pkt_type = PACKET_MULTICAST;
    } else {
        skb->pkt_type = PACKET_HOST;
    }
    be = (u16)p[12] | ((u16)p[13] << 8);
    skb->protocol = (__be16)be;
    return skb->protocol;
}

/*
 * SET_MAC only. ETH_UDX_READY is process-global; the class-owner ELF
 * calls udx_netdev_ready itself. register must not steal the wire.
 */
static inline int
register_netdev(struct net_device *pDev)
{
    void udx_printk(const char *szFmt, ...);
    u8 aMac[ETH_ALEN];
    u32 i;

    if (pDev == NULL) {
        return -EINVAL;
    }
    /*
     * r8169 reads dev->mtu. It may store a jumbo ceiling in
     * max_mtu. The active size stays the shim value. Jumbo
     * hardware enables only when mtu is above ETH_DATA_LEN.
     * Dual DoD B OPEN.
     */
    pDev->mtu = ETH_DATA_LEN;
    pDev->max_mtu = ETH_DATA_LEN;
    pDev->min_mtu = ETH_ZLEN;
    for (i = 0; i < ETH_ALEN; i++) {
        aMac[i] = pDev->dev_addr[i];
        pDev->mac[i] = aMac[i];
    }
    if (udx_netdev_set_mac(aMac) < 0) {
        return -EIO;
    }
    udx_printk("linux: register_netdev ready=0 Dual_DoD_B=OPEN\n");
    if (pDev->netdev_ops != NULL && pDev->netdev_ops->ndo_open != NULL) {
        int nOpen;

        nOpen = pDev->netdev_ops->ndo_open(pDev);
        udx_printk("linux: register_netdev open st=%d\n", nOpen);
        if (nOpen != 0) {
            return nOpen;
        }
    }
    return 0;
}

static inline void
unregister_netdev(struct net_device *pDev)
{
    (void)pDev;
}

static inline void free_netdev(struct net_device *pDev) { free(pDev); }

/* Copy linear bytes into ETH_INJECT, then drop the skb. */
static inline int
netif_rx(struct sk_buff *skb)
{
    long nSt;

    if (skb == NULL || skb->data == NULL || skb->len == 0) {
        udx_skb_free(skb);
        return -EINVAL;
    }
    nSt = udx_netdev_inject(skb->data, skb->len);
    udx_skb_free(skb);
    return (nSt < 0) ? (int)nSt : 0;
}

static inline int netif_receive_skb(struct sk_buff *skb) { return netif_rx(skb); }
static inline int napi_gro_receive(struct napi_struct *napi, struct sk_buff *skb)
{
    (void)napi;
    return netif_rx(skb);
}

/* Lab helper kept for the PCI skeleton. Not the Linux netif_rx. */
static inline int
gj_netif_rx_frame(const void *pFrame, size_t cb)
{
    long nSt;

    nSt = udx_netdev_inject(pFrame, cb);
    return (nSt < 0) ? (int)nSt : 0;
}

static inline long
netdev_tx_pull(void *pBuf, size_t cbMax)
{
    return udx_netdev_tx_pull(pBuf, cbMax);
}

static inline void netif_wake_queue(struct net_device *pDev)
{
    if (pDev) {
        pDev->q_stopped = 0;
    }
}
static inline void netif_stop_queue(struct net_device *pDev)
{
    if (pDev) {
        pDev->q_stopped = 1;
    }
}
static inline void netif_start_queue(struct net_device *pDev)
{
    netif_wake_queue(pDev);
}
static inline int netif_queue_stopped(const struct net_device *pDev)
{
    return pDev != NULL && pDev->q_stopped != 0;
}
static inline void netif_carrier_on(struct net_device *pDev)
{
    if (pDev) {
        pDev->carrier_on = 1;
    }
}
static inline void netif_carrier_off(struct net_device *pDev)
{
    if (pDev) {
        pDev->carrier_on = 0;
    }
}
static inline int netif_carrier_ok(const struct net_device *pDev)
{
    return pDev != NULL && pDev->carrier_on != 0;
}

/* Frames the stack queued are pulled and handed to ndo_start_xmit. */
static inline void gj_linux_tx_service(struct net_device *dev)
{
    u8 aFrame[ETH_FRAME_LEN];
    long nLen;

    if (dev == NULL || dev->netdev_ops == NULL ||
        dev->netdev_ops->ndo_start_xmit == NULL) {
        return;
    }
    while (!netif_queue_stopped(dev)) {
        struct sk_buff *skb;
        netdev_tx_t tx;
        static unsigned s_uXmitN;

        nLen = udx_netdev_tx_pull(aFrame, sizeof aFrame);
        if (nLen <= 0) {
            break;
        }
        /*
         * Every start_xmit. Prefix is linux: r8169: so
         * udx_printk emits it. Cap 512. Log only.
         * Dual DoD B OPEN.
         */
        skb = napi_alloc_skb(NULL, (unsigned int)nLen);
        if (skb == NULL) {
            if (s_uXmitN < 512u) {
                s_uXmitN++;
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
        if (s_uXmitN < 512u) {
            s_uXmitN++;
            udx_printk("linux: r8169: tx xmit len=%ld st=%d\n", nLen, (int)tx);
        }
        if (tx != NETDEV_TX_OK) {
            udx_skb_free(skb);
            break;
        }
    }
}
static inline void netif_napi_add(struct net_device *dev, struct napi_struct *napi,
                                  int (*poll)(struct napi_struct *, int))
{
    if (napi == NULL) {
        return;
    }
    napi->dev = dev;
    napi->poll = poll;
    napi->weight = 64;
    udx_linux_napi_note(napi);
}
static inline void napi_enable(struct napi_struct *napi)
{
    if (napi) {
        napi->enabled = 1;
    }
}
static inline void napi_disable(struct napi_struct *napi)
{
    if (napi) {
        napi->enabled = 0;
    }
}
static inline int napi_schedule_prep(struct napi_struct *napi)
{
    if (napi == NULL || !napi->enabled || napi->scheduled || napi->running) {
        return 0;
    }
    napi->scheduled = 1;
    return 1;
}
static inline void __napi_schedule(struct napi_struct *napi)
{
    int nBudget;

    if (napi == NULL || napi->poll == NULL || napi->running) {
        return;
    }
    napi->running = 1;
    napi->scheduled = 1;
    /* Reap TX descriptors before pulling the next frame. A BUSY
     * start_xmit drops the skb the door already gave up. */
    nBudget = (napi->weight > 0) ? napi->weight : 64;
    (void)napi->poll(napi, nBudget);
    gj_linux_tx_service(napi->dev);
    napi->running = 0;
}
static inline int napi_complete_done(struct napi_struct *napi, int work)
{
    (void)work;
    if (napi) {
        napi->scheduled = 0;
    }
    return 1;
}
static inline void napi_schedule(struct napi_struct *napi) { __napi_schedule(napi); }

static inline bool netdev_xmit_more(void) { return false; }
static inline bool __netdev_sent_queue(struct net_device *dev, unsigned int bytes, bool xmit_more)
{
    (void)dev;
    (void)bytes;
    return !xmit_more;
}
static inline void netdev_completed_queue(struct net_device *dev, unsigned int pkts, unsigned int bytes)
{
    (void)dev;
    (void)pkts;
    (void)bytes;
}
static inline void netdev_reset_queue(struct net_device *dev) { (void)dev; }
static inline void netif_set_tso_max_size(struct net_device *dev, unsigned int size)
{
    (void)dev;
    (void)size;
}
static inline void netif_set_tso_max_segs(struct net_device *dev, unsigned int segs)
{
    (void)dev;
    (void)segs;
}
static inline void netdev_sw_irq_coalesce_default_on(struct net_device *dev) { (void)dev; }

static inline void netdev_stats_to_stats64(struct rtnl_link_stats64 *stats64,
                                          const struct net_device_stats *stats)
{
    if (stats64 == NULL || stats == NULL) {
        return;
    }
    stats64->rx_packets = stats->rx_packets;
    stats64->tx_packets = stats->tx_packets;
    stats64->rx_bytes = stats->rx_bytes;
    stats64->tx_bytes = stats->tx_bytes;
    stats64->rx_errors = stats->rx_errors;
    stats64->tx_errors = stats->tx_errors;
    stats64->rx_dropped = stats->rx_dropped;
    stats64->tx_dropped = stats->tx_dropped;
    stats64->multicast = stats->multicast;
}

struct pcpu_sw_netstats {
    u64 rx_packets;
    u64 rx_bytes;
    u64 tx_packets;
    u64 tx_bytes;
};
static inline void *gj_pcpu_stats_alloc(struct device *dev, size_t sz)
{
    (void)dev;
    return calloc(1, sz);
}
#define devm_netdev_alloc_pcpu_stats(dev, type) \
    ((type *)gj_pcpu_stats_alloc((dev), sizeof(type)))

static inline void dev_fetch_sw_netstats(struct rtnl_link_stats64 *s, const void *tstats)
{
    const struct pcpu_sw_netstats *sw = (const struct pcpu_sw_netstats *)tstats;

    if (s == NULL || sw == NULL) {
        return;
    }
    s->rx_packets += sw->rx_packets;
    s->rx_bytes += sw->rx_bytes;
    s->tx_packets += sw->tx_packets;
    s->tx_bytes += sw->tx_bytes;
}

void udx_printk(const char *szFmt, ...);

#define netdev_info(dev, fmt, ...) udx_printk("linux: r8169: " fmt, ##__VA_ARGS__)
#define netdev_err(dev, fmt, ...)  udx_printk("linux: r8169: " fmt, ##__VA_ARGS__)
#define netdev_warn(dev, fmt, ...) udx_printk("linux: r8169: " fmt, ##__VA_ARGS__)
#define netdev_dbg(dev, fmt, ...)  ((void)0)
#define netdev_notice(dev, fmt, ...) udx_printk("linux: r8169: " fmt, ##__VA_ARGS__)
#define netdev_notice_once(dev, fmt, ...) udx_printk("linux: r8169: " fmt, ##__VA_ARGS__)

struct netdev_hw_addr {
    unsigned char addr[ETH_ALEN];
};
/* No multicast list is published on this host yet. The loop body is empty. */
#define netdev_for_each_mc_addr(ha, ndev) \
    for ((ha) = (struct netdev_hw_addr *)0; (ha) != 0; (ha) = 0)
static inline int netdev_mc_empty(const struct net_device *dev)
{
    (void)dev;
    return 1;
}
static inline u32 eth_hw_addr_crc(const struct netdev_hw_addr *ha)
{
    (void)ha;
    return 0;
}
static inline int eth_mac_addr(struct net_device *dev, void *p)
{
    const u8 *sa;

    sa = (const u8 *)p;
    if (dev == NULL || sa == NULL) {
        return -EINVAL;
    }
    eth_hw_addr_set(dev, sa + 2);
    return 0;
}
static inline int netif_running(const struct net_device *dev)
{
    return dev != NULL && (dev->flags & IFF_UP) != 0;
}
static inline void netif_device_attach(struct net_device *dev) { (void)dev; }
static inline void netif_device_detach(struct net_device *dev) { (void)dev; }
static inline void netdev_update_features(struct net_device *dev) { (void)dev; }
static inline void synchronize_net(void) {}
static inline int net_ratelimit(void) { return 1; }
#define netdev_warn_once netdev_warn

static inline bool
netif_subqueue_maybe_stop(struct net_device *dev, unsigned int queue,
                          unsigned int avail, unsigned int stop_thrs,
                          unsigned int start_thrs)
{
    (void)queue;
    if (dev == NULL || avail >= stop_thrs) {
        return true;
    }
    /*
     * Ring full. A stub that always returned true left
     * q_stopped set by the BUSY path and never cleared,
     * so later :22 frames sat until the client FIN.
     * Dual DoD B OPEN.
     */
    netif_stop_queue(dev);
    if (avail >= start_thrs) {
        netif_wake_queue(dev);
        return true;
    }
    return false;
}
static inline void
netif_subqueue_completed_wake(struct net_device *dev, unsigned int queue,
                              unsigned int pkts, unsigned int bytes,
                              unsigned int avail, unsigned int start_thrs)
{
    (void)queue;
    (void)pkts;
    (void)bytes;
    if (dev != NULL && avail >= start_thrs) {
        netif_wake_queue(dev);
    }
}
static inline void dev_sw_netstats_rx_add(struct net_device *dev, unsigned int len)
{
    struct pcpu_sw_netstats *sw;

    if (dev == NULL) {
        return;
    }
    dev->stats.rx_packets++;
    dev->stats.rx_bytes += len;
    sw = (struct pcpu_sw_netstats *)dev->tstats;
    if (sw != NULL) {
        sw->rx_packets++;
        sw->rx_bytes += len;
    }
}
static inline void
dev_sw_netstats_tx_add(struct net_device *dev, unsigned int pkts, unsigned int bytes)
{
    struct pcpu_sw_netstats *sw;

    if (dev == NULL) {
        return;
    }
    dev->stats.tx_packets += pkts;
    dev->stats.tx_bytes += bytes;
    sw = (struct pcpu_sw_netstats *)dev->tstats;
    if (sw != NULL) {
        sw->tx_packets += pkts;
        sw->tx_bytes += bytes;
    }
}
static inline netdev_features_t
vlan_features_check(struct sk_buff *skb, netdev_features_t features)
{
    (void)skb;
    return features;
}
static inline void rtnl_lock(void) {}
static inline void rtnl_unlock(void) {}

static inline void bitmap_zero(unsigned long *dst, unsigned int nbits)
{
    unsigned int i;
    unsigned int n;

    n = (nbits + 63u) / 64u;
    if (dst == NULL) {
        return;
    }
    for (i = 0; i < n; i++) {
        dst[i] = 0;
    }
}

void udx_printk(const char *szFmt, ...);
