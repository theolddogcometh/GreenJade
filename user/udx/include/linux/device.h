/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once

#include <stdlib.h>
#include <udx/device.h>

/*
 * One definition. udx/pci.h embeds this in the PCI function.
 * udx points at the UDX device DMA/IRQ ops use. Not a .ko.
 */
#ifndef UDX_LINUX_DEVICE_DEFINED
#define UDX_LINUX_DEVICE_DEFINED 1
struct device {
    void              *driver_data;
    struct udx_device *udx;
    struct device     *parent;
    void              *managed;
};
#endif

static inline void *
dev_get_drvdata(const struct device *pDev)
{
    return (pDev != NULL) ? pDev->driver_data : 0;
}

static inline void
dev_set_drvdata(struct device *pDev, void *pData)
{
    if (pDev != NULL) {
        pDev->driver_data = pData;
    }
}

void udx_printk(const char *szFmt, ...);

/* Visible on the serial filter. Returns err. */
#define dev_err_probe(dev, err, fmt, ...) \
    ((void)(dev), \
     udx_printk("linux: r8169: err=%d " fmt, (int)(err), ##__VA_ARGS__), \
     (int)(err))
#define dev_err(dev, fmt, ...) ((void)0)
#define dev_warn(dev, fmt, ...) ((void)0)
#define dev_info(dev, fmt, ...) ((void)0)
#define dev_dbg(dev, fmt, ...) ((void)0)
#define dev_notice(dev, fmt, ...) ((void)0)

static inline void *
devm_kcalloc(struct device *pDev, size_t n, size_t cb, unsigned int gfp)
{
    (void)pDev;
    (void)gfp;
    return calloc(n, cb);
}
