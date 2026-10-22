/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Compile-time Linux MMIO names over UDX. Not a .ko loader (G-AC-1).
 * Dual DoD A/B OPEN.
 */
#pragma once

#include <udx/mmio.h>

#ifndef __iomem
#define __iomem
#endif

#define ioremap     udx_ioremap
#define iounmap     udx_iounmap
#define ioread8     readb
#define ioread16    readw
#define ioread32    readl
#define iowrite8    writeb
#define iowrite16   writew
#define iowrite32   writel

/*
 * Linux arity: readl(mmio + reg). pci_iomap returns a token from
 * udx_linux_mmio_publish. UDX's own (iomem, offset) accessors stay
 * udx_readl / udx_writel.
 */
static inline u32 readl(const volatile void *pAddr)
{
    return udx_linux_readl(pAddr);
}
static inline void writel(u32 u32Val, const volatile void *pAddr)
{
    udx_linux_writel(pAddr, u32Val);
}
static inline u16 readw(const volatile void *pAddr)
{
    return udx_linux_readw(pAddr);
}
static inline void writew(u16 u16Val, const volatile void *pAddr)
{
    udx_linux_writew(pAddr, u16Val);
}
static inline u8 readb(const volatile void *pAddr)
{
    return udx_linux_readb(pAddr);
}
static inline void writeb(u8 u8Val, const volatile void *pAddr)
{
    udx_linux_writeb(pAddr, u8Val);
}
static inline u64 readq(const volatile void *pAddr)
{
    const unsigned char *p = (const unsigned char *)pAddr;
    u64 u64Lo;
    u64 u64Hi;

    u64Lo = readl(p);
    u64Hi = readl(p + 4);
    return u64Lo | (u64Hi << 32);
}
static inline void memcpy_fromio(void *pDst, const volatile void *pSrc, size_t cb)
{
    size_t i;
    u8 *pOut;
    const volatile void *pIn;

    pOut = (u8 *)pDst;
    pIn = pSrc;
    for (i = 0; i < cb; i++) {
        pOut[i] = readb((const unsigned char *)pIn + i);
    }
}
static inline void memcpy_toio(volatile void *pDst, const void *pSrc, size_t cb)
{
    size_t i;
    const u8 *pIn;

    pIn = (const u8 *)pSrc;
    for (i = 0; i < cb; i++) {
        writeb(pIn[i], (unsigned char *)pDst + i);
    }
}
static inline void writeq(u64 u64Val, const volatile void *pAddr)
{
    unsigned char *p = (unsigned char *)(uintptr_t)pAddr;

    writel((u32)u64Val, p);
    writel((u32)(u64Val >> 32), p + 4);
}
