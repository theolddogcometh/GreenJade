/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
#include <linux/types.h>
#include <stdlib.h>

struct device;

struct page {
    void *addr;
    unsigned int order;
    unsigned long private;
};

#define PAGE_SIZE 4096u
#define PAGE_SHIFT 12
#define NUMA_NO_NODE (-1)

static inline int get_order(unsigned long size)
{
    int order;
    unsigned long pages;

    pages = (size + PAGE_SIZE - 1) >> PAGE_SHIFT;
    order = 0;
    while (pages > 1) {
        pages >>= 1;
        order++;
    }
    return order;
}

static inline void *page_address(const struct page *p)
{
    return (p != NULL) ? p->addr : NULL;
}

/* Contiguous low DMA, mapped into this process. Not the BSS heap. */
void *udx_dma_user_pages_alloc(unsigned int order);
void udx_dma_user_pages_free(void *pAddr, unsigned int order);

static inline struct page *
alloc_pages_node(int node, gfp_t gfp, unsigned int order)
{
    struct page *p;

    (void)node;
    (void)gfp;
    p = (struct page *)calloc(1, sizeof(*p));
    if (p == NULL) {
        return NULL;
    }
    p->order = order;
    p->addr = udx_dma_user_pages_alloc(order);
    if (p->addr == NULL) {
        free(p);
        return NULL;
    }
    return p;
}

static inline struct page *alloc_page(gfp_t gfp)
{
    return alloc_pages_node(NUMA_NO_NODE, gfp, 0);
}

static inline void __free_pages(struct page *p, unsigned int order)
{
    (void)order;
    if (p == NULL) {
        return;
    }
    udx_dma_user_pages_free(p->addr, p->order);
    free(p);
}

static inline int dev_to_node(const struct device *dev)
{
    (void)dev;
    return 0;
}
