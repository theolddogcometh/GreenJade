/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
/*
 * Phylib over the driver's mii_bus read/write. Link, speed, and
 * duplex come from BMSR/BMCR/LPA. Page register is 0x1f. Dual DoD B
 * OPEN. Not a .ko.
 */
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/ethtool.h>
#include <linux/netdevice.h>
#include <linux/types.h>
#include <stdlib.h>

struct ifreq;

struct net_device;
struct device;
struct mii_bus;

#define PHY_POLL 0
#define SPEED_10 10
#define SPEED_100 100
#define SPEED_1000 1000
#define SPEED_2500 2500
#define SPEED_UNKNOWN (-1)
#define DUPLEX_HALF 0
#define DUPLEX_FULL 1
#define DUPLEX_UNKNOWN (-1)
#define AUTONEG_DISABLE 0
#define AUTONEG_ENABLE 1

#define MDIO_MMD_PMAPMD 1
#define MDIO_MMD_PCS    3
#define MDIO_MMD_AN     7
#define MDIO_PCS_EEE_ABLE 20
#define MDIO_AN_EEE_ADV   60
#define MDIO_AN_EEE_LPABLE 61
#define MII_BMCR 0x00
#define MII_BMSR 0x01
#define MII_PHYSID1 0x02
#define MII_PHYSID2 0x03
#define BMCR_RESET 0x8000
#define BMCR_PDOWN 0x0800
#define BMCR_ANENABLE 0x1000
#define BMCR_ANRESTART 0x0200
#define BMCR_FULLDPLX 0x0100
#define BMCR_SPEED100 0x2000
#define BMCR_SPEED1000 0x0040
#define BMSR_LSTATUS 0x0004
#define BMSR_ANEGCOMPLETE 0x0020
#define MII_ADVERTISE 0x04
#define MII_LPA 0x05
#define MII_CTRL1000 0x09
#define MII_STAT1000 0x0a
#define MII_MMD_CTRL 0x0d
#define MII_MMD_DATA 0x0e
#define MII_MMD_CTRL_NOINCR 0x4000
#define ADVERTISE_10HALF 0x0020
#define ADVERTISE_10FULL 0x0040
#define ADVERTISE_100HALF 0x0080
#define ADVERTISE_100FULL 0x0100
#define ADVERTISE_PAUSE_CAP 0x0400
#define ADVERTISE_PAUSE_ASYM 0x0800
#define LPA_1000HALF 0x0400
#define LPA_1000FULL 0x0800
#define RTL_PHY_PAGE 0x1f
#define MII_BUS_ID_SIZE 61
#define PHY_MAX_ADDR 32
#define PHY_MAC_INTERRUPT (-1)
typedef int phy_interface_t;
#define PHY_INTERFACE_MODE_MII 0
#define PHY_INTERFACE_MODE_GMII 1
#define PHY_INTERFACE_MODE_RGMII 2

struct phy_driver {
    const char *name;
    u32 phy_id;
    u32 phy_id_mask;
};

struct phy_device {
    int speed;
    int duplex;
    int autoneg;
    int phy_id;
    int addr;
    int link;
    int mac_managed_pm;
    int irq;
    struct phy_driver *drv;
    struct mii_bus *bus;
    struct net_device *attached_dev;
    void (*adjust_link)(struct net_device *dev);
    __ETHTOOL_DECLARE_LINK_MODE_MASK(advertising);
    __ETHTOOL_DECLARE_LINK_MODE_MASK(supported);
    __ETHTOOL_DECLARE_LINK_MODE_MASK(lp_advertising);
};

struct mii_bus {
    struct device *parent;
    char id[MII_BUS_ID_SIZE];
    int irq[PHY_MAX_ADDR];
    const char *name;
    void *priv;
    int (*read)(struct mii_bus *bus, int addr, int regnum);
    int (*write)(struct mii_bus *bus, int addr, int regnum, u16 val);
    int (*read_c45)(struct mii_bus *bus, int addr, int devad, int regnum);
    int (*write_c45)(struct mii_bus *bus, int addr, int devad, int regnum, u16 val);
};

static inline struct mii_bus *mdiobus_alloc(void)
{
    struct mii_bus *bus;

    bus = (struct mii_bus *)calloc(1, sizeof(*bus));
    return bus;
}
static inline void mdiobus_free(struct mii_bus *bus) { free(bus); }
static inline struct mii_bus *devm_mdiobus_alloc(struct device *dev)
{
    struct mii_bus *bus;

    bus = mdiobus_alloc();
    if (bus != NULL && dev != NULL) {
        dev->managed = bus;
    }
    return bus;
}
static inline int mdiobus_register(struct mii_bus *bus)
{
    return (bus != NULL) ? 0 : -EINVAL;
}
static inline int devm_mdiobus_register(struct device *dev, struct mii_bus *bus)
{
    (void)dev;
    return mdiobus_register(bus);
}
static inline void mdiobus_unregister(struct mii_bus *bus) { (void)bus; }

static struct phy_driver gj_phy_genphy = {
    .name = "genphy",
    .phy_id = 0,
    .phy_id_mask = 0
};

static inline struct phy_device *mdiobus_get_phy(struct mii_bus *bus, int addr)
{
    struct phy_device *phy;

    (void)addr;
    phy = (struct phy_device *)calloc(1, sizeof(*phy));
    if (phy == NULL) {
        return NULL;
    }
    phy->bus = bus;
    phy->addr = addr;
    phy->speed = SPEED_UNKNOWN;
    phy->duplex = DUPLEX_UNKNOWN;
    phy->autoneg = AUTONEG_DISABLE;
    phy->link = 0;
    phy->drv = &gj_phy_genphy;
    if (bus != NULL && bus->read != NULL) {
        int id1;
        int id2;

        id1 = bus->read(bus, addr, MII_PHYSID1);
        id2 = bus->read(bus, addr, MII_PHYSID2);
        if (id1 >= 0 && id2 >= 0) {
            phy->phy_id = ((id1 & 0xffff) << 16) | (id2 & 0xffff);
        }
    }
    return phy;
}
static inline struct phy_device *
phy_connect(struct net_device *dev, const char *bus_id,
            void (*handler)(struct net_device *), int interface)
{
    struct phy_device *phy;

    (void)bus_id;
    (void)handler;
    (void)interface;
    phy = mdiobus_get_phy(NULL, 0);
    if (phy != NULL) {
        phy->attached_dev = dev;
        phy->adjust_link = handler;
    }
    return phy;
}
static inline void phy_disconnect(struct phy_device *phy) { free(phy); }

static inline int phy_read(struct phy_device *phy, int reg)
{
    if (phy == NULL || phy->bus == NULL || phy->bus->read == NULL) {
        return -ENODEV;
    }
    return phy->bus->read(phy->bus, phy->addr, reg);
}
static inline int phy_write(struct phy_device *phy, int reg, u16 val)
{
    if (phy == NULL || phy->bus == NULL || phy->bus->write == NULL) {
        return -ENODEV;
    }
    return phy->bus->write(phy->bus, phy->addr, reg, val);
}
static inline int phy_modify(struct phy_device *phy, u32 reg, u16 mask, u16 set)
{
    int val;

    val = phy_read(phy, (int)reg);
    if (val < 0) {
        return val;
    }
    val = (val & ~mask) | (set & mask);
    return phy_write(phy, (int)reg, (u16)val);
}
static inline int phy_read_mmd(struct phy_device *phy, int devad, u32 reg)
{
    if (phy == NULL) {
        return -ENODEV;
    }
    if (phy->bus != NULL && phy->bus->read_c45 != NULL) {
        return phy->bus->read_c45(phy->bus, phy->addr, devad, (int)reg);
    }
    if (phy_write(phy, MII_MMD_CTRL, (u16)devad) < 0) {
        return -EIO;
    }
    if (phy_write(phy, MII_MMD_DATA, (u16)reg) < 0) {
        return -EIO;
    }
    if (phy_write(phy, MII_MMD_CTRL, (u16)(devad | MII_MMD_CTRL_NOINCR)) < 0) {
        return -EIO;
    }
    return phy_read(phy, MII_MMD_DATA);
}
static inline int phy_write_mmd(struct phy_device *phy, int devad, u32 reg, u16 val)
{
    if (phy == NULL) {
        return -ENODEV;
    }
    if (phy->bus != NULL && phy->bus->write_c45 != NULL) {
        return phy->bus->write_c45(phy->bus, phy->addr, devad, (int)reg, val);
    }
    if (phy_write(phy, MII_MMD_CTRL, (u16)devad) < 0) {
        return -EIO;
    }
    if (phy_write(phy, MII_MMD_DATA, (u16)reg) < 0) {
        return -EIO;
    }
    if (phy_write(phy, MII_MMD_CTRL, (u16)(devad | MII_MMD_CTRL_NOINCR)) < 0) {
        return -EIO;
    }
    return phy_write(phy, MII_MMD_DATA, val);
}

static inline void gj_phy_read_status(struct phy_device *phy)
{
    int bmsr;
    int bmcr;
    int lpa;
    int adv;
    int st1000;
    int common;

    if (phy == NULL) {
        return;
    }
    (void)phy_read(phy, MII_BMSR);
    bmsr = phy_read(phy, MII_BMSR);
    if (bmsr < 0) {
        phy->link = 0;
        phy->speed = SPEED_UNKNOWN;
        return;
    }
    phy->link = (bmsr & BMSR_LSTATUS) ? 1 : 0;
    bmcr = phy_read(phy, MII_BMCR);
    if (bmcr < 0) {
        phy->speed = SPEED_UNKNOWN;
        return;
    }
    phy->autoneg = (bmcr & BMCR_ANENABLE) ? AUTONEG_ENABLE : AUTONEG_DISABLE;
    if (!phy->link) {
        phy->speed = SPEED_UNKNOWN;
        phy->duplex = DUPLEX_UNKNOWN;
        return;
    }
    if (phy->autoneg == AUTONEG_ENABLE && (bmsr & BMSR_ANEGCOMPLETE)) {
        st1000 = phy_read(phy, MII_STAT1000);
        if (st1000 >= 0 && (st1000 & LPA_1000FULL)) {
            phy->speed = SPEED_1000;
            phy->duplex = DUPLEX_FULL;
            return;
        }
        if (st1000 >= 0 && (st1000 & LPA_1000HALF)) {
            phy->speed = SPEED_1000;
            phy->duplex = DUPLEX_HALF;
            return;
        }
        lpa = phy_read(phy, MII_LPA);
        adv = phy_read(phy, MII_ADVERTISE);
        common = (lpa >= 0 && adv >= 0) ? (lpa & adv) : 0;
        if (common & ADVERTISE_100FULL) {
            phy->speed = SPEED_100;
            phy->duplex = DUPLEX_FULL;
        } else if (common & ADVERTISE_100HALF) {
            phy->speed = SPEED_100;
            phy->duplex = DUPLEX_HALF;
        } else if (common & ADVERTISE_10FULL) {
            phy->speed = SPEED_10;
            phy->duplex = DUPLEX_FULL;
        } else if (common & ADVERTISE_10HALF) {
            phy->speed = SPEED_10;
            phy->duplex = DUPLEX_HALF;
        } else {
            phy->speed = SPEED_UNKNOWN;
            phy->duplex = DUPLEX_UNKNOWN;
        }
        return;
    }
    phy->duplex = (bmcr & BMCR_FULLDPLX) ? DUPLEX_FULL : DUPLEX_HALF;
    if (bmcr & BMCR_SPEED1000) {
        phy->speed = SPEED_1000;
    } else if (bmcr & BMCR_SPEED100) {
        phy->speed = SPEED_100;
    } else {
        phy->speed = SPEED_10;
    }
}

static inline void gj_phy_notify(struct phy_device *phy)
{
    if (phy != NULL && phy->adjust_link != NULL && phy->attached_dev != NULL) {
        phy->adjust_link(phy->attached_dev);
    }
}

static inline int phy_start_aneg(struct phy_device *phy);

static inline void phy_start(struct phy_device *phy)
{
    int i;
    int prev_link;
    int prev_speed;
    int prev_duplex;
    int bmsr;
    int bmcr;
    int last;

    if (phy == NULL) {
        return;
    }
    (void)phy_start_aneg(phy);
    prev_link = phy->link;
    prev_speed = phy->speed;
    prev_duplex = phy->duplex;
    for (i = 0; i < 30; i++) {
        if (i > 0) {
            msleep(100);
        }
        gj_phy_read_status(phy);
        last = (i == 29) || (phy->link != 0);
        if (i == 0 || last ||
            phy->link != prev_link ||
            phy->speed != prev_speed ||
            phy->duplex != prev_duplex) {
            gj_phy_notify(phy);
        }
        prev_link = phy->link;
        prev_speed = phy->speed;
        prev_duplex = phy->duplex;
        if (phy->link != 0) {
            break;
        }
    }
    if (phy->link == 0) {
        void udx_printk(const char *szFmt, ...);

        bmsr = phy_read(phy, MII_BMSR);
        bmcr = phy_read(phy, MII_BMCR);
        if (bmsr < 0) {
            bmsr = 0;
        }
        if (bmcr < 0) {
            bmcr = 0;
        }
        udx_printk("linux: r8169: phy bmsr=0x%04x bmcr=0x%04x link=0\n",
                   bmsr, bmcr);
    }
}
static inline void phy_stop(struct phy_device *phy) { (void)phy; }
static inline int phy_init_hw(struct phy_device *phy)
{
    gj_phy_read_status(phy);
    return 0;
}
static inline int phy_resume(struct phy_device *phy)
{
    int bmcr;

    bmcr = phy_read(phy, MII_BMCR);
    if (bmcr < 0) {
        return bmcr;
    }
    if (bmcr & BMCR_PDOWN) {
        return phy_write(phy, MII_BMCR, (u16)(bmcr & ~BMCR_PDOWN));
    }
    return 0;
}
static inline int phy_suspend(struct phy_device *phy)
{
    int bmcr;

    bmcr = phy_read(phy, MII_BMCR);
    if (bmcr < 0) {
        return bmcr;
    }
    return phy_write(phy, MII_BMCR, (u16)(bmcr | BMCR_PDOWN));
}
static inline int phy_start_aneg(struct phy_device *phy)
{
    int bmcr;

    bmcr = phy_read(phy, MII_BMCR);
    if (bmcr < 0) {
        return bmcr;
    }
    bmcr |= BMCR_ANENABLE | BMCR_ANRESTART;
    return phy_write(phy, MII_BMCR, (u16)bmcr);
}
static inline void phy_get_pause(struct phy_device *phy, bool *tx, bool *rx)
{
    int adv;

    adv = phy_read(phy, MII_ADVERTISE);
    if (tx) {
        *tx = adv >= 0 && (adv & ADVERTISE_PAUSE_CAP) != 0;
    }
    if (rx) {
        *rx = adv >= 0 && ((adv & ADVERTISE_PAUSE_CAP) != 0 ||
                           (adv & ADVERTISE_PAUSE_ASYM) != 0);
    }
}
static inline void phy_set_asym_pause(struct phy_device *phy, bool rx, bool tx)
{
    int adv;
    u16 bits;

    adv = phy_read(phy, MII_ADVERTISE);
    if (adv < 0) {
        return;
    }
    bits = 0;
    if (tx || rx) {
        bits = (u16)(bits | ADVERTISE_PAUSE_CAP);
    }
    if (rx != tx) {
        bits = (u16)(bits | ADVERTISE_PAUSE_ASYM);
    }
    (void)phy_modify(phy, MII_ADVERTISE,
                     (u16)(ADVERTISE_PAUSE_CAP | ADVERTISE_PAUSE_ASYM), bits);
}
static inline int phy_ethtool_nway_reset(struct net_device *dev)
{
    if (dev == NULL || dev->phydev == NULL) {
        return -ENODEV;
    }
    return phy_start_aneg(dev->phydev);
}
static inline int
phy_ethtool_get_link_ksettings(struct net_device *dev, struct ethtool_link_ksettings *cmd)
{
    (void)dev;
    (void)cmd;
    return 0;
}
static inline int
phy_ethtool_set_link_ksettings(struct net_device *dev, const struct ethtool_link_ksettings *cmd)
{
    (void)dev;
    (void)cmd;
    return 0;
}
static inline int phy_ethtool_get_eee(struct phy_device *phy, struct ethtool_eee *data)
{
    (void)phy;
    (void)data;
    return -EOPNOTSUPP;
}
static inline int phy_ethtool_set_eee(struct phy_device *phy, struct ethtool_eee *data)
{
    (void)phy;
    (void)data;
    return -EOPNOTSUPP;
}
static inline int phy_do_ioctl_running(struct net_device *dev, struct ifreq *ifr, int cmd)
{
    (void)dev;
    (void)ifr;
    (void)cmd;
    return -EOPNOTSUPP;
}

static inline int
phy_connect_direct(struct net_device *dev, struct phy_device *phy,
                   void (*handler)(struct net_device *), phy_interface_t mode)
{
    (void)handler;
    (void)mode;
    if (phy == NULL) {
        return -ENODEV;
    }
    phy->attached_dev = dev;
    phy->adjust_link = handler;
    (void)mode;
    if (dev != NULL) {
        dev->phydev = phy;
    }
    return 0;
}
static inline int phy_select_page(struct phy_device *phy, int page)
{
    int old;

    old = phy_read(phy, RTL_PHY_PAGE);
    if (old < 0) {
        return old;
    }
    if (phy_write(phy, RTL_PHY_PAGE, (u16)page) < 0) {
        return -EIO;
    }
    return old & 0xffff;
}
static inline int phy_restore_page(struct phy_device *phy, int oldpage, int ret)
{
    int st;

    st = phy_write(phy, RTL_PHY_PAGE, (u16)oldpage);
    if (ret < 0) {
        return ret;
    }
    return (st < 0) ? st : ret;
}
static inline int phy_read_paged(struct phy_device *phy, int page, u32 reg)
{
    int old;
    int val;

    old = phy_select_page(phy, page);
    if (old < 0) {
        return old;
    }
    val = phy_read(phy, (int)reg);
    return phy_restore_page(phy, old, val);
}
static inline int phy_write_paged(struct phy_device *phy, int page, u32 reg, u16 val)
{
    int old;
    int st;

    old = phy_select_page(phy, page);
    if (old < 0) {
        return old;
    }
    st = phy_write(phy, (int)reg, val);
    return phy_restore_page(phy, old, st);
}
static inline int phy_set_max_speed(struct phy_device *phy, int speed)
{
    if (phy == NULL) {
        return -ENODEV;
    }
    if (speed < SPEED_1000) {
        (void)phy_write(phy, MII_CTRL1000, 0);
    }
    phy->speed = speed;
    return 0;
}
static inline int phy_speed_down(struct phy_device *phy, bool sync)
{
    (void)sync;
    return phy_set_max_speed(phy, SPEED_100);
}
static inline int phy_speed_up(struct phy_device *phy)
{
    return phy_set_max_speed(phy, SPEED_1000);
}
static inline void phy_support_asym_pause(struct phy_device *phy)
{
    (void)phy_modify(phy, MII_ADVERTISE, 0,
                     (u16)(ADVERTISE_PAUSE_CAP | ADVERTISE_PAUSE_ASYM));
}
static inline void phy_mac_interrupt(struct phy_device *phy)
{
    gj_phy_read_status(phy);
    gj_phy_notify(phy);
}
static inline void phy_print_status(struct phy_device *phy)
{
    void udx_printk(const char *szFmt, ...);

    if (phy == NULL) {
        return;
    }
    udx_printk("linux: r8169: phy link=%d speed=%d duplex=%d\n",
               phy->link, phy->speed, phy->duplex);
}
static inline void phy_attached_info(struct phy_device *phy)
{
    void udx_printk(const char *szFmt, ...);

    if (phy == NULL) {
        return;
    }
    udx_printk("linux: r8169: phy id=0x%08x addr=%d\n", phy->phy_id, phy->addr);
}
static inline int genphy_soft_reset(struct phy_device *phy)
{
    int bmcr;
    int tries;
    int st;

    bmcr = phy_read(phy, MII_BMCR);
    if (bmcr < 0) {
        return bmcr;
    }
    st = phy_write(phy, MII_BMCR, (u16)(bmcr | BMCR_RESET));
    if (st < 0) {
        return st;
    }
    bmcr = BMCR_RESET;
    for (tries = 0; tries < 30; tries++) {
        msleep(20);
        bmcr = phy_read(phy, MII_BMCR);
        if (bmcr < 0) {
            return bmcr;
        }
        if ((bmcr & BMCR_RESET) == 0) {
            break;
        }
    }
    if ((bmcr & BMCR_RESET) != 0) {
        return -EIO;
    }
    bmcr = phy_read(phy, MII_BMCR);
    if (bmcr < 0) {
        return bmcr;
    }
    if ((bmcr & BMCR_ANENABLE) == 0) {
        st = phy_write(phy, MII_BMCR,
                       (u16)(bmcr | BMCR_ANENABLE | BMCR_ANRESTART));
        if (st < 0) {
            return st;
        }
    }
    return 0;
}
static inline int __phy_write(struct phy_device *phy, u32 reg, u16 val)
{
    return phy_write(phy, (int)reg, val);
}
static inline int __phy_modify(struct phy_device *phy, u32 reg, u16 mask, u16 set)
{
    return phy_modify(phy, reg, mask, set);
}
static inline void phy_lock_mdio_bus(struct phy_device *phy) { (void)phy; }
static inline void phy_unlock_mdio_bus(struct phy_device *phy) { (void)phy; }
static inline int phy_modify_paged(struct phy_device *phy, int page, u32 reg, u16 mask, u16 set)
{
    (void)page;
    return phy_modify(phy, reg, mask, set);
}
static inline int phy_set_bits(struct phy_device *phy, u32 reg, u16 bits)
{
    return phy_modify(phy, reg, 0, bits);
}
static inline int phy_clear_bits(struct phy_device *phy, u32 reg, u16 bits)
{
    return phy_modify(phy, reg, bits, 0);
}
#define phydev_warn(phy, fmt, ...) ((void)0)
#define phydev_info(phy, fmt, ...) ((void)0)
#define phydev_err(phy, fmt, ...) ((void)0)

#include <linux/delay.h>
#define phy_read_poll_timeout(phydev, regnum, val, cond, sleep_us, timeout_us, sleep_before_read) \
    ({ \
        int _gj_ret = 0; \
        unsigned long _gj_wait = 0; \
        unsigned long _gj_step = (unsigned long)(sleep_us); \
        if (_gj_step == 0) { \
            _gj_step = 1; \
        } \
        if (sleep_before_read) { \
            udelay(_gj_step); \
            _gj_wait += _gj_step; \
        } \
        for (;;) { \
            (val) = phy_read((phydev), (regnum)); \
            if ((val) < 0) { \
                _gj_ret = (val); \
                break; \
            } \
            if (cond) { \
                break; \
            } \
            if (_gj_wait >= (unsigned long)(timeout_us)) { \
                _gj_ret = -ETIMEDOUT; \
                break; \
            } \
            udelay(_gj_step); \
            _gj_wait += _gj_step; \
        } \
        _gj_ret; \
    })
