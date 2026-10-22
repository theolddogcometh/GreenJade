/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
#include <linux/types.h>

#define ETH_GSTRING_LEN 32
#define ETH_SS_STATS    1
#define ETHTOOL_COALESCE_USECS      (1u << 0)
#define ETHTOOL_COALESCE_MAX_FRAMES (1u << 1)
#define WAKE_PHY   (1u << 0)
#define WAKE_UCAST (1u << 1)
#define WAKE_MCAST (1u << 2)
#define WAKE_BCAST (1u << 3)
#define WAKE_ARP   (1u << 4)
#define WAKE_MAGIC (1u << 5)
#define WAKE_MAGICSECURE (1u << 6)

struct net_device;
struct ethtool_drvinfo {
    char driver[32];
    char version[32];
    char fw_version[32];
    char bus_info[32];
    char erom_version[32];
};
struct ethtool_regs {
    u32 version;
    u32 len;
};
struct ethtool_wolinfo {
    u32 supported;
    u32 wolopts;
    u8 sopass[6];
};
struct ethtool_coalesce {
    u32 rx_coalesce_usecs;
    u32 rx_max_coalesced_frames;
    u32 tx_coalesce_usecs;
    u32 tx_max_coalesced_frames;
    u32 use_adaptive_rx_coalesce;
    u32 use_adaptive_tx_coalesce;
};
struct kernel_ethtool_coalesce {
    int unused;
};
struct kernel_ethtool_ringparam {
    int unused;
};
struct netlink_ext_ack {
    const char *msg;
};
struct ethtool_stats {
    u32 n_stats;
};
struct ethtool_ringparam {
    u32 rx_max_pending;
    u32 rx_pending;
    u32 tx_max_pending;
    u32 tx_pending;
};
struct ethtool_pauseparam {
    u32 autoneg;
    u32 rx_pause;
    u32 tx_pause;
};
struct ethtool_eee {
    u32 supported;
    u32 advertised;
    u32 lp_advertised;
    u32 eee_active;
    u32 eee_enabled;
    u32 tx_lpi_enabled;
    u32 tx_lpi_timer;
};
struct ethtool_link_ksettings {
    int unused;
};
struct ethtool_ts_info {
    int unused;
};

struct ethtool_ops {
    u32 supported_coalesce_params;
    void (*get_drvinfo)(struct net_device *, struct ethtool_drvinfo *);
    int (*get_regs_len)(struct net_device *);
    u32 (*get_link)(struct net_device *);
    int (*get_coalesce)(struct net_device *, struct ethtool_coalesce *,
                        struct kernel_ethtool_coalesce *, struct netlink_ext_ack *);
    int (*set_coalesce)(struct net_device *, struct ethtool_coalesce *,
                        struct kernel_ethtool_coalesce *, struct netlink_ext_ack *);
    void (*get_regs)(struct net_device *, struct ethtool_regs *, void *);
    void (*get_wol)(struct net_device *, struct ethtool_wolinfo *);
    int (*set_wol)(struct net_device *, struct ethtool_wolinfo *);
    void (*get_strings)(struct net_device *, u32, u8 *);
    int (*get_sset_count)(struct net_device *, int);
    void (*get_ethtool_stats)(struct net_device *, struct ethtool_stats *, u64 *);
    int (*get_ts_info)(struct net_device *, struct ethtool_ts_info *);
    int (*nway_reset)(struct net_device *);
    int (*get_eee)(struct net_device *, struct ethtool_eee *);
    int (*set_eee)(struct net_device *, struct ethtool_eee *);
    int (*get_link_ksettings)(struct net_device *, struct ethtool_link_ksettings *);
    int (*set_link_ksettings)(struct net_device *, const struct ethtool_link_ksettings *);
    void (*get_ringparam)(struct net_device *, struct ethtool_ringparam *,
                          struct kernel_ethtool_ringparam *, struct netlink_ext_ack *);
    void (*get_pauseparam)(struct net_device *, struct ethtool_pauseparam *);
    int (*set_pauseparam)(struct net_device *, struct ethtool_pauseparam *);
};

static inline u32 ethtool_op_get_link(struct net_device *dev)
{
    (void)dev;
    return 0;
}
static inline int ethtool_op_get_ts_info(struct net_device *dev, struct ethtool_ts_info *info)
{
    (void)dev;
    (void)info;
    return 0;
}
