/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Syscall enter/return trace. Off until GJ_SYS_KTRACE enables it.
 * Text lines use OpenBSD ktrace type names (KTR_SYSCALL / KTR_SYSRET).
 * Dual DoD A/B OPEN.
 */
#include <gj/ktrace.h>

#include <gj/klog.h>
#include <gj/string.h>
#include <gj/thread.h>

#define KTRACE_SLOT_CB 96u
#define KTRACE_SLOTS   32u

static char g_aKtr[KTRACE_SLOTS][KTRACE_SLOT_CB];
static u32 g_u32KtrN;
static u32 g_u32KtrOn;
static u32 g_u32KtrNest;
static u32 g_u32KtrPrint;

/* Echo a soft tag that contains "sshd". Other lines stay in the ring. */
#define KTRACE_PRINT_MAX 128u

static void
ktrace_store(const char *szLine)
{
    u32 u32Slot;
    u32 i;
    static u8 fSkipRet;

    if (szLine == NULL) {
        return;
    }
    u32Slot = g_u32KtrN % KTRACE_SLOTS;
    for (i = 0; i + 1u < KTRACE_SLOT_CB && szLine[i] != '\0'; i++) {
        g_aKtr[u32Slot][i] = szLine[i];
    }
    g_aKtr[u32Slot][i] = '\0';
    g_u32KtrN++;
    if (g_u32KtrPrint < KTRACE_PRINT_MAX) {
        struct gj_thread *pThr;
        const char *szTag;
        u32 u32Id;

        pThr = thread_current();
        szTag = (pThr != NULL) ? thread_soft_tag_get(pThr->u32Id) : NULL;
        /* NULL or no "sshd": stored above. Do not count or stop tracing. */
        if (szTag == NULL || strstr(szTag, "sshd") == NULL) {
            return;
        }
        /* Noise enter plus its sysret. No count. write and openat stay. */
        if (fSkipRet != 0u && strstr(szLine, "sysret") != NULL) {
            fSkipRet = 0u;
            return;
        }
        if (strstr(szLine, "nr=00000000") != NULL ||
            strstr(szLine, "nr=00000003") != NULL ||
            strstr(szLine, "nr=00000005") != NULL ||
            strstr(szLine, "nr=00000009") != NULL ||
            strstr(szLine, "nr=0000000b") != NULL ||
            strstr(szLine, "nr=0000000c") != NULL ||
            strstr(szLine, "nr=0000001c") != NULL ||
            strstr(szLine, "nr=00000020") != NULL ||
            strstr(szLine, "nr=00000027") != NULL ||
            strstr(szLine, "nr=0000005f") != NULL ||
            strstr(szLine, "nr=00000066") != NULL ||
            strstr(szLine, "nr=00000074") != NULL ||
            strstr(szLine, "nr=000000e4") != NULL ||
            strstr(szLine, "nr=00000106") != NULL) {
            fSkipRet = 1u;
            return;
        }
        u32Id = pThr->u32Id;
        g_u32KtrPrint++;
        kprintf("ktrace: thr=%u %s\n", u32Id, g_aKtr[u32Slot]);
        if (g_u32KtrPrint >= KTRACE_PRINT_MAX) {
            g_u32KtrOn = 0u;
        }
    }
}

/* Low 32 bits, eight digits, high digit first. */
static void
ktrace_hex4(char *pDst, u32 *pI, u64 u64V)
{
    static const char szHex[] = "0123456789abcdef";
    u32 i;

    i = *pI;
    pDst[i++] = szHex[(u64V >> 28) & 0xfu];
    pDst[i++] = szHex[(u64V >> 24) & 0xfu];
    pDst[i++] = szHex[(u64V >> 20) & 0xfu];
    pDst[i++] = szHex[(u64V >> 16) & 0xfu];
    pDst[i++] = szHex[(u64V >> 12) & 0xfu];
    pDst[i++] = szHex[(u64V >> 8) & 0xfu];
    pDst[i++] = szHex[(u64V >> 4) & 0xfu];
    pDst[i++] = szHex[u64V & 0xfu];
    *pI = i;
}

static void
ktrace_fmt_enter(const struct gj_syscall_regs *pRegs, char *pDst, u32 cb)
{
    u32 i;

    if (pDst == NULL || cb < 36u) {
        return;
    }
    pDst[0] = 'K';
    pDst[1] = 'T';
    pDst[2] = 'R';
    pDst[3] = ' ';
    pDst[4] = 's';
    pDst[5] = 'y';
    pDst[6] = 's';
    pDst[7] = 'c';
    pDst[8] = 'a';
    pDst[9] = 'l';
    pDst[10] = 'l';
    pDst[11] = ' ';
    i = 12u;
    pDst[i++] = 'n';
    pDst[i++] = 'r';
    pDst[i++] = '=';
    ktrace_hex4(pDst, &i, pRegs->u64Nr);
    pDst[i++] = ' ';
    pDst[i++] = 'a';
    pDst[i++] = '0';
    pDst[i++] = '=';
    ktrace_hex4(pDst, &i, pRegs->u64Arg0);
    pDst[i] = '\0';
    (void)cb;
}

static void
ktrace_fmt_ret(const struct gj_syscall_regs *pRegs, char *pDst, u32 cb)
{
    u32 i;

    if (pDst == NULL || cb < 24u) {
        return;
    }
    pDst[0] = 'K';
    pDst[1] = 'T';
    pDst[2] = 'R';
    pDst[3] = ' ';
    pDst[4] = 's';
    pDst[5] = 'y';
    pDst[6] = 's';
    pDst[7] = 'r';
    pDst[8] = 'e';
    pDst[9] = 't';
    pDst[10] = ' ';
    i = 11u;
    pDst[i++] = 'r';
    pDst[i++] = 'e';
    pDst[i++] = 't';
    pDst[i++] = '=';
    ktrace_hex4(pDst, &i, (u64)pRegs->i64Ret);
    pDst[i] = '\0';
    (void)cb;
}

void
gj_ktrace_set(u32 u32On)
{
    g_u32KtrOn = (u32On != 0u) ? 1u : 0u;
}

void
gj_ktrace_note_enter(const struct gj_syscall_regs *pRegs)
{
    char aLine[KTRACE_SLOT_CB];

    if (g_u32KtrOn == 0u || pRegs == NULL || g_u32KtrNest != 0u) {
        return;
    }
    if (pRegs->u64Nr == GJ_SYS_KTRACE) {
        return;
    }
    g_u32KtrNest = 1u;
    ktrace_fmt_enter(pRegs, aLine, sizeof(aLine));
    ktrace_store(aLine);
}

void
gj_ktrace_note_ret(const struct gj_syscall_regs *pRegs)
{
    char aLine[KTRACE_SLOT_CB];

    if (g_u32KtrNest == 0u || pRegs == NULL) {
        return;
    }
    ktrace_fmt_ret(pRegs, aLine, sizeof(aLine));
    ktrace_store(aLine);
    g_u32KtrNest = 0u;
}

i64
gj_ktrace_pull(char *pDst, u32 cbDst)
{
    u32 u32Start;
    u32 u32Count;
    u32 u32i;
    u32 u32Out;
    u32 u32Slot;
    u32 u32c;

    if (pDst == NULL || cbDst == 0u) {
        return 0;
    }
    pDst[0] = '\0';
    if (g_u32KtrN == 0u) {
        return 0;
    }
    u32Count = g_u32KtrN;
    if (u32Count > KTRACE_SLOTS) {
        u32Count = KTRACE_SLOTS;
    }
    u32Start = g_u32KtrN - u32Count;
    u32Out = 0u;
    for (u32i = 0u; u32i < u32Count; u32i++) {
        u32Slot = (u32Start + u32i) % KTRACE_SLOTS;
        for (u32c = 0u; g_aKtr[u32Slot][u32c] != '\0'; u32c++) {
            if (u32Out + 2u >= cbDst) {
                pDst[u32Out] = '\0';
                return (i64)u32Out;
            }
            pDst[u32Out++] = g_aKtr[u32Slot][u32c];
        }
        if (u32Out + 2u >= cbDst) {
            break;
        }
        pDst[u32Out++] = '\n';
    }
    pDst[u32Out] = '\0';
    return (i64)u32Out;
}

void
gj_ktrace_boot_selftest(void)
{
    struct gj_syscall_regs stRegs;
    char aPull[128];
    i64 nPull;

    memset(&stRegs, 0, sizeof(stRegs));
    stRegs.u64Nr = 39u;
    stRegs.u64Arg0 = 1u;
    gj_ktrace_set(1u);
    gj_ktrace_note_enter(&stRegs);
    stRegs.i64Ret = 1;
    gj_ktrace_note_ret(&stRegs);
    gj_ktrace_set(0u);
    nPull = gj_ktrace_pull(aPull, (u32)sizeof(aPull));
    if (nPull > 0) {
        kprintf("ktrace: self %s", aPull);
    } else {
        kprintf("ktrace: self empty\n");
    }
}
