/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Linux DMA names over UDX. The first argument is struct device *.
 * Not a .ko loader (G-AC-1). Dual DoD A/B OPEN.
 */
#pragma once

#include <linux/device.h>
#include <linux/mm.h>
#include <linux/types.h>
#include <udx/dma.h>

#define dma_data_direction          udx_dma_data_direction
#define DMA_BIDIRECTIONAL           UDX_DMA_BIDIRECTIONAL
#define DMA_TO_DEVICE               UDX_DMA_TO_DEVICE
#define DMA_FROM_DEVICE             UDX_DMA_FROM_DEVICE
#define DMA_NONE                    UDX_DMA_NONE

#define DMA_BIT_MASK(n) \
    (((n) >= 64) ? (~0ULL) : ((1ULL << (n)) - 1ULL))

static inline void dma_wmb(void) { __sync_synchronize(); }
/* Descriptor OWN is written after dma_wmb. The G752 NIC
 * reads DRAM, not the CPU cache. Dual DoD B OPEN. */
void udx_dma_clflush_range(void *pVa, size_t cb);
static inline void dma_rmb(void) { __sync_synchronize(); }
static inline void smp_wmb(void) { __sync_synchronize(); }
static inline void smp_rmb(void) { __sync_synchronize(); }
static inline void smp_mb(void) { __sync_synchronize(); }

static inline void *
dma_alloc_coherent(struct device *dev, size_t size, dma_addr_t *dma_handle, gfp_t gfp)
{
    (void)gfp;
    return udx_dma_alloc_coherent(dev ? dev->udx : NULL, size, dma_handle, 0);
}
static inline void
dma_free_coherent(struct device *dev, size_t size, void *cpu, dma_addr_t dma_handle)
{
    udx_dma_free_coherent(dev ? dev->udx : NULL, size, cpu, dma_handle);
}
static inline void *
dmam_alloc_coherent(struct device *dev, size_t size, dma_addr_t *dma_handle, gfp_t gfp)
{
    return dma_alloc_coherent(dev, size, dma_handle, gfp);
}
static inline void
dmam_free_coherent(struct device *dev, size_t size, void *cpu, dma_addr_t dma_handle)
{
    dma_free_coherent(dev, size, cpu, dma_handle);
}

static inline dma_addr_t
dma_map_single(struct device *dev, void *cpu, size_t size, enum dma_data_direction dir)
{
    return udx_dma_map_single(dev ? dev->udx : NULL, cpu, size, dir);
}
static inline void
dma_unmap_single(struct device *dev, dma_addr_t dma, size_t size, enum dma_data_direction dir)
{
    udx_dma_unmap_single(dev ? dev->udx : NULL, dma, size, dir);
}
static inline int dma_mapping_error(struct device *dev, dma_addr_t dma)
{
    return udx_dma_mapping_error(dev ? dev->udx : NULL, dma);
}
static inline void
dma_sync_single_for_cpu(struct device *dev, dma_addr_t dma, size_t size,
                        enum dma_data_direction dir)
{
    udx_dma_sync_single_for_cpu(dev ? dev->udx : NULL, dma, size, dir);
}
static inline void
dma_sync_single_for_device(struct device *dev, dma_addr_t dma, size_t size,
                           enum dma_data_direction dir)
{
    udx_dma_sync_single_for_device(dev ? dev->udx : NULL, dma, size, dir);
}

static inline dma_addr_t
dma_map_page(struct device *dev, struct page *page, size_t offset, size_t size,
             enum dma_data_direction dir)
{
    void *cpu;

    cpu = NULL;
    if (page != NULL && page->addr != NULL) {
        cpu = (unsigned char *)page->addr + offset;
    }
    return dma_map_single(dev, cpu, size, dir);
}
static inline void
dma_unmap_page(struct device *dev, dma_addr_t dma, size_t size, enum dma_data_direction dir)
{
    dma_unmap_single(dev, dma, size, dir);
}

static inline int dma_set_mask(struct device *dev, u64 mask)
{
    (void)dev;
    (void)mask;
    return 0;
}
static inline int dma_set_coherent_mask(struct device *dev, u64 mask)
{
    (void)dev;
    (void)mask;
    return 0;
}
static inline int dma_set_mask_and_coherent(struct device *dev, u64 mask)
{
    (void)dev;
    (void)mask;
    return 0;
}

struct scatterlist {
    void *pCpu;
    unsigned int length;
    unsigned int offset;
    struct page *page;
    dma_addr_t dma_address;
};

#define sg_dma_address(pSg) ((pSg)->dma_address)
#define sg_dma_len(pSg)     ((pSg)->length)

static inline int
dma_map_sg(struct device *dev, struct scatterlist *sg, int nents, enum dma_data_direction dir)
{
    void *cpu;

    if (nents != 1 || sg == NULL || sg->length == 0) {
        return 0;
    }
    cpu = sg->pCpu;
    if (cpu == NULL && sg->page != NULL) {
        cpu = (unsigned char *)page_address(sg->page) + sg->offset;
    }
    sg->dma_address = dma_map_single(dev, cpu, sg->length, dir);
    if (dma_mapping_error(dev, sg->dma_address)) {
        return 0;
    }
    return 1;
}
static inline void
dma_unmap_sg(struct device *dev, struct scatterlist *sg, int nents, enum dma_data_direction dir)
{
    if (nents != 1 || sg == NULL) {
        return;
    }
    dma_unmap_single(dev, sg->dma_address, sg->length, dir);
    sg->dma_address = 0;
}
