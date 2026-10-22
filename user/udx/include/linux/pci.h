/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Compile-time Linux PCI names over UDX. Not a .ko loader (G-AC-1).
 * Dual DoD A/B OPEN.
 *
 * Unmodified drivers say `struct pci_dev` and also `tp->pci_dev`.
 * A macro named pci_dev would rewrite the member. The struct tag is
 * renamed only while udx/pci.h is parsed, then the macro is dropped.
 * Translation units that already included udx/pci.h keep the udx tag
 * and alias the Linux names (they have no member named pci_dev).
 */
#pragma once

#if !defined(UDX_PCI_STRUCTS_PARSED)
#define udx_pci_dev pci_dev
#define udx_pci_driver pci_driver
#define udx_pci_device_id pci_device_id
#define UDX_PCI_RENAME_TAGS 1
#endif

#include <udx/mmio.h>
#include <udx/pci.h>
#include <linux/module.h>
#include <linux/types.h>

#ifdef UDX_PCI_RENAME_TAGS
#undef udx_pci_dev
#undef udx_pci_driver
#undef udx_pci_device_id
#undef UDX_PCI_RENAME_TAGS
#else
#define pci_dev udx_pci_dev
#define pci_driver udx_pci_driver
#define pci_device_id udx_pci_device_id
#endif

#define PCI_DEVICE              UDX_PCI_DEVICE
#define PCI_ANY_ID              UDX_PCI_ANY_ID

#define pci_unregister_driver   udx_pci_unregister_driver
#define pci_enable_device       udx_pci_enable
#define pci_enable_device_mem   udx_pci_enable_mem
#define pci_disable_device      udx_pci_disable
#define pci_set_master          udx_pci_set_master
#define pci_clear_master        udx_pci_clear_master
#define pci_request_regions     udx_pci_request_regions
#define pci_release_regions     udx_pci_release_regions
#define pci_request_region      udx_pci_request_region
#define pci_release_region      udx_pci_release_region

#define PCI_COMMAND_IO          UDX_PCI_COMMAND_IO
#define PCI_COMMAND_MEMORY      UDX_PCI_COMMAND_MEMORY
#define PCI_COMMAND_MASTER      UDX_PCI_COMMAND_MASTER
#define PCI_COMMAND_INTX_DISABLE UDX_PCI_COMMAND_INTX_DISABLE

#define PCI_COMMAND             UDX_PCI_CFG_COMMAND
#define PCI_CACHE_LINE_SIZE     UDX_PCI_CFG_CACHE_LINE
#define PCI_LATENCY_TIMER       UDX_PCI_CFG_LATENCY
#define PCI_INTERRUPT_LINE      UDX_PCI_CFG_IRQ_LINE

#define PCIBIOS_SUCCESSFUL      0

#define PCI_DEVFN(slot, func) ((((slot) & 0x1f) << 3) | ((func) & 0x07))
#define PCI_SLOT(devfn)       (((devfn) >> 3) & 0x1f)
#define PCI_FUNC(devfn)       ((devfn) & 0x07)

#define PCI_IRQ_LEGACY        1u
#define PCI_IRQ_MSI           2u
#define PCI_IRQ_MSIX          4u
#define PCI_IRQ_ALL_TYPES     (PCI_IRQ_LEGACY | PCI_IRQ_MSI | PCI_IRQ_MSIX)

#define PCI_VENDOR_ID_REALTEK    0x10ecu
#define PCI_VENDOR_ID_DLINK      0x1186u
#define PCI_VENDOR_ID_LINKSYS    0x1737u
#define PCI_VENDOR_ID_USR        0x16ecu
#define PCI_VENDOR_ID_AT         0x1259u
#define PCI_VENDOR_ID_NCUBE      0x10ffu
#define PCI_VENDOR_ID_GIGABYTE   0x1458u

/* Positional, no braces: { PCI_VDEVICE(REALTEK, 0x8168), driver_data }. */
#define PCI_VDEVICE(vend, dev) \
    PCI_VENDOR_ID_##vend, (dev), PCI_ANY_ID, PCI_ANY_ID, 0, 0

/* Linux PCI_DEVICE has no braces. Do not alias UDX_PCI_DEVICE (it has them). */
#undef PCI_DEVICE
#define PCI_DEVICE(vend, dev) \
    .vendor = (vend), .device = (dev), \
    .subvendor = PCI_ANY_ID, .subdevice = PCI_ANY_ID

#define module_driver(drv, reg, unreg) \
    static int udx_mod_init_##drv(void) { return reg(&(drv)); } \
    static void udx_mod_exit_##drv(void) { unreg(&(drv)); } \
    module_init(udx_mod_init_##drv); \
    module_exit(udx_mod_exit_##drv)

#define module_pci_driver(drv) \
    module_driver(drv, pci_register_driver, pci_unregister_driver)

#define pci_resource_start(pdev, bar) udx_pci_resource_start((pdev), (bar))
#define pci_resource_len(pdev, bar)   udx_pci_resource_len((pdev), (bar))
#define pci_resource_end(pdev, bar)   udx_pci_resource_end((pdev), (bar))

static inline struct udx_iomem *
pci_ioremap_bar(struct pci_dev *pPdev, int nBar)
{
    u64 u64Start;
    u64 u64Len;

    u64Start = udx_pci_resource_start(pPdev, nBar);
    u64Len = udx_pci_resource_len(pPdev, nBar);
    if (u64Start == 0 || u64Len == 0) {
        return NULL;
    }
    return udx_ioremap(u64Start, u64Len);
}

/* Linux pci_iomap: void * token. readl(token + reg) is the r8169 form. */
static inline void *
pci_iomap(struct pci_dev *pPdev, int nBar, unsigned long cbMax)
{
    struct udx_iomem *pIo;
    u64 u64Start;
    u64 u64Len;

    u64Len = udx_pci_resource_len(pPdev, nBar);
    if (cbMax != 0 && (u64)cbMax < u64Len) {
        u64Len = (u64)cbMax;
    }
    u64Start = udx_pci_resource_start(pPdev, nBar);
    if (u64Start == 0 || u64Len == 0) {
        return NULL;
    }
    pIo = udx_ioremap(u64Start, u64Len);
    return udx_linux_mmio_publish(pIo);
}

static inline void
pci_iounmap(struct pci_dev *pPdev, void *pAddr)
{
    (void)pPdev;
    udx_linux_mmio_release(pAddr);
}

static inline int
pci_register_driver(struct pci_driver *pDrv)
{
    if (pDrv != NULL && pDrv->pfnProbe == NULL && pDrv->probe != NULL) {
        pDrv->szName = pDrv->name;
        pDrv->pIdTable = pDrv->id_table;
        pDrv->pfnProbe = pDrv->probe;
        pDrv->pfnRemove = pDrv->remove;
        if (pDrv->shutdown != NULL) {
            pDrv->pfnQuiesce = pDrv->shutdown;
        }
    }
    return (int)udx_pci_register_driver(pDrv);
}

static inline int
pci_read_config_byte(struct pci_dev *pPdev, int nWhere, u8 *pVal)
{
    return (int)udx_pci_read_config_byte(pPdev, nWhere, pVal);
}

static inline int
pci_read_config_word(struct pci_dev *pPdev, int nWhere, u16 *pVal)
{
    return (int)udx_pci_read_config_word(pPdev, nWhere, pVal);
}

static inline int
pci_read_config_dword(struct pci_dev *pPdev, int nWhere, u32 *pVal)
{
    return (int)udx_pci_read_config_dword(pPdev, nWhere, pVal);
}

static inline int
pci_write_config_byte(struct pci_dev *pPdev, int nWhere, u8 u8Val)
{
    return (int)udx_pci_write_config_byte(pPdev, nWhere, u8Val);
}

static inline int
pci_write_config_word(struct pci_dev *pPdev, int nWhere, u16 u16Val)
{
    return (int)udx_pci_write_config_word(pPdev, nWhere, u16Val);
}

static inline int
pci_write_config_dword(struct pci_dev *pPdev, int nWhere, u32 u32Val)
{
    return (int)udx_pci_write_config_dword(pPdev, nWhere, u32Val);
}

static inline const char *
pci_name(const struct pci_dev *pPdev)
{
    return udx_pci_name(pPdev);
}

static inline void
pci_set_drvdata(struct pci_dev *pPdev, void *pData)
{
    if (pPdev == NULL) {
        return;
    }
    pPdev->dev.driver_data = pData;
    pPdev->pDriverData = pData;
    udx_pci_set_drvdata(pPdev, pData);
}

static inline void *
pci_get_drvdata(const struct pci_dev *pPdev)
{
    if (pPdev == NULL) {
        return NULL;
    }
    if (pPdev->dev.driver_data != NULL) {
        return pPdev->dev.driver_data;
    }
    return udx_pci_get_drvdata(pPdev);
}

static inline int
pci_domain_nr(const struct pci_bus *pBus)
{
    (void)pBus;
    return 0;
}

static inline unsigned int
pci_dev_id(const struct pci_dev *pPdev)
{
    unsigned int uBus;

    if (pPdev == NULL) {
        return 0;
    }
    uBus = (pPdev->bus != NULL) ? pPdev->bus->number : pPdev->u8Bus;
    return (uBus << 8) | pPdev->devfn;
}

static inline int
pci_alloc_irq_vectors(struct pci_dev *pPdev, unsigned int nMin,
                      unsigned int nMax, unsigned int uFlags)
{
    (void)uFlags;
    return udx_pci_alloc_irq_vectors(pPdev, (int)nMin, (int)nMax, uFlags);
}

static inline void
pci_free_irq_vectors(struct pci_dev *pPdev)
{
    udx_pci_free_irq_vectors(pPdev);
}

static inline int
pci_irq_vector(struct pci_dev *pPdev, unsigned int nNr)
{
    (void)nNr;
    if (pPdev == NULL) {
        return -1;
    }
    return (int)pPdev->irq;
}

/* Soft cfg image has no PCIe capability list. Read-request is not written. */
static inline int
pci_is_pcie(const struct pci_dev *pPdev)
{
    (void)pPdev;
    return 1;
}

static inline int
pcie_set_readrq(struct pci_dev *pPdev, int nRq)
{
    (void)pPdev;
    (void)nRq;
    return 0;
}

static inline int
pci_dev_msi_enabled(const struct pci_dev *pPdev)
{
    (void)pPdev;
    return 0;
}

/* Keep the ops object referenced. Nothing calls it until a PM core exists. */
#define pm_ptr(p) ((const void *)(p))

#define IORESOURCE_MEM 0x00000200u
#define IORESOURCE_IO  0x00000100u

#define PCI_EXP_LNKCTL            0x10u
#define PCI_EXP_LNKCTL_CLKREQ_EN  0x0100u
#define PCIE_LINK_STATE_L0S       1
#define PCIE_LINK_STATE_L1        2
#define PCI_D0                    0
#define PCI_D3hot                 3

enum {
    SYSTEM_RUNNING = 0,
    SYSTEM_HALT = 1,
    SYSTEM_POWER_OFF = 2,
    SYSTEM_RESTART = 3
};
/* Probe and shutdown run while the guest is up. */
static const int system_state = SYSTEM_RUNNING;

static inline int
pci_select_bars(struct pci_dev *pPdev, unsigned long uFlags)
{
    int nMask;
    int iBar;

    (void)uFlags;
    nMask = 0;
    if (pPdev == NULL) {
        return 0;
    }
    for (iBar = 0; iBar < 6; iBar++) {
        if (udx_pci_resource_len(pPdev, iBar) == 0) {
            continue;
        }
        if ((uFlags & IORESOURCE_MEM) != 0 &&
            udx_pci_resource_is_mem(pPdev, iBar)) {
            nMask |= 1 << iBar;
        }
        if ((uFlags & IORESOURCE_IO) != 0 &&
            !udx_pci_resource_is_mem(pPdev, iBar)) {
            nMask |= 1 << iBar;
        }
    }
    return nMask;
}

static inline int
pcim_enable_device(struct pci_dev *pPdev)
{
    return pci_enable_device(pPdev);
}

static inline int
pcim_set_mwi(struct pci_dev *pPdev)
{
    (void)pPdev;
    return -1;
}

static inline int
pcim_iomap_regions(struct pci_dev *pPdev, int nMask, const char *szName)
{
    void udx_printk(const char *szFmt, ...);
    int iBar;
    int fRtl;

    (void)szName;
    if (pPdev == NULL) {
        return -EINVAL;
    }
    fRtl = (pPdev->u16Vendor == (u16)0x10ecu &&
            pPdev->u16Device == (u16)0x8168u) ? 1 : 0;
    for (iBar = 0; iBar < 6; iBar++) {
        u64 u64Pa;
        u64 u64Len;

        if ((nMask & (1 << iBar)) == 0) {
            continue;
        }
        u64Pa = udx_pci_resource_start(pPdev, iBar);
        u64Len = udx_pci_resource_len(pPdev, iBar);
        pPdev->linux_iomap[iBar] = pci_iomap(pPdev, iBar, 0);
        if (fRtl) {
            udx_printk("linux: r8169: iomap bar=%d pa=0x%llx len=0x%llx %s\n",
                       iBar, (unsigned long long)u64Pa,
                       (unsigned long long)u64Len,
                       (pPdev->linux_iomap[iBar] != NULL) ? "ok" : "FAIL");
        }
        if (pPdev->linux_iomap[iBar] == NULL) {
            return -ENOMEM;
        }
    }
    return 0;
}

static inline void **
pcim_iomap_table(struct pci_dev *pPdev)
{
    return (pPdev != NULL) ? pPdev->linux_iomap : NULL;
}

static inline int
pcie_capability_read_word(struct pci_dev *pPdev, int nPos, u16 *pVal)
{
    (void)pPdev;
    (void)nPos;
    if (pVal != NULL) {
        *pVal = 0;
    }
    /* Soft cfg image has no PCIe capability. */
    return -EINVAL;
}

static inline int
pcie_capability_clear_word(struct pci_dev *pPdev, int nPos, u16 u16Clear)
{
    (void)pPdev;
    (void)nPos;
    (void)u16Clear;
    return 0;
}

static inline int
pcie_capability_set_word(struct pci_dev *pPdev, int nPos, u16 u16Set)
{
    (void)pPdev;
    (void)nPos;
    (void)u16Set;
    return 0;
}

static inline int
pci_disable_link_state(struct pci_dev *pPdev, int nState)
{
    (void)pPdev;
    (void)nState;
    return 0;
}

static inline int
pci_set_power_state(struct pci_dev *pPdev, int nState)
{
    (void)pPdev;
    (void)nState;
    return 0;
}

static inline void
pci_wake_from_d3(struct pci_dev *pPdev, int nEnable)
{
    (void)pPdev;
    (void)nEnable;
}

static inline int
pci_dev_run_wake(struct pci_dev *pPdev)
{
    (void)pPdev;
    return 0;
}

static inline int
pci_reset_bus(struct pci_dev *pPdev)
{
    (void)pPdev;
    return 0;
}

static inline int
pci_status_get_and_clear_errors(struct pci_dev *pPdev)
{
    (void)pPdev;
    return 0;
}
