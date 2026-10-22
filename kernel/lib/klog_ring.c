/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Circular kprintf tee. Never calls kprintf / vfs / console (reentrancy).
 * Views: vfs_ram /var/log/dmesg /proc/kmsg /dev/kmsg; LINUX_NR_syslog.
 * Dual DoD B OPEN. Soft!=product. No version stamp.
 */
#include <gj/klog.h>

static u8  g_aKlog[GJ_KLOG_CAP];
static u32 g_u32KlogHead; /* next write */
static u32 g_u32KlogLen;  /* 0 .. GJ_KLOG_CAP */

void
klog_putc(char chOut)
{
    g_aKlog[g_u32KlogHead] = (u8)chOut;
    g_u32KlogHead++;
    if (g_u32KlogHead >= GJ_KLOG_CAP) {
        g_u32KlogHead = 0;
    }
    if (g_u32KlogLen < GJ_KLOG_CAP) {
        g_u32KlogLen++;
    }
}

void
klog_write(const char *szText)
{
    if (szText == NULL) {
        return;
    }
    while (*szText != '\0') {
        klog_putc(*szText);
        szText++;
    }
}

u32
klog_len(void)
{
    return g_u32KlogLen;
}

u32
klog_cap(void)
{
    return GJ_KLOG_CAP;
}

void
klog_clear(void)
{
    g_u32KlogHead = 0;
    g_u32KlogLen = 0;
}

u32
klog_copy(u32 u32Off, void *pDst, u32 cb)
{
    u8 *pOut;
    u32 u32Len;
    u32 u32Head;
    u32 u32Start;
    u32 u32Avail;
    u32 u32Idx;
    u32 i;

    if (pDst == NULL || cb == 0u) {
        return 0;
    }
    u32Len = g_u32KlogLen;
    u32Head = g_u32KlogHead;
    if (u32Off >= u32Len) {
        return 0;
    }
    u32Avail = u32Len - u32Off;
    if (cb > u32Avail) {
        cb = u32Avail;
    }
    if (u32Head >= u32Len) {
        u32Start = u32Head - u32Len;
    } else {
        u32Start = GJ_KLOG_CAP - (u32Len - u32Head);
    }
    u32Idx = u32Start + u32Off;
    if (u32Idx >= GJ_KLOG_CAP) {
        u32Idx -= GJ_KLOG_CAP;
    }
    pOut = (u8 *)pDst;
    for (i = 0; i < cb; i++) {
        pOut[i] = g_aKlog[u32Idx];
        u32Idx++;
        if (u32Idx >= GJ_KLOG_CAP) {
            u32Idx = 0;
        }
    }
    return cb;
}
