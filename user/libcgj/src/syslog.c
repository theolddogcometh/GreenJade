/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * syslog: write to fd 2. No /dev/log, no socket/connect — those can
 * hang or ENOSYS on GJ. DUT sshd is -e (stderr).
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>

static int g_nLogMask = LOG_UPTO(LOG_DEBUG);
static int g_nOption;
static int g_nFacility = LOG_USER;
static char g_aIdent[64];

static const char *const s_aPri[] = {
    "emerg", "alert", "crit", "err", "warning", "notice", "info", "debug"
};

void
openlog(const char *szIdent, int nOption, int nFacility)
{
    g_nOption = nOption;
    if (nFacility != 0) {
        g_nFacility = nFacility & ~0x07;
    }
    g_aIdent[0] = '\0';
    if (szIdent != NULL) {
        size_t nCopy = 0;

        while (szIdent[nCopy] != '\0' && nCopy + 1 < sizeof(g_aIdent)) {
            g_aIdent[nCopy] = szIdent[nCopy];
            nCopy++;
        }
        g_aIdent[nCopy] = '\0';
    }
}

void
closelog(void)
{
    g_aIdent[0] = '\0';
    g_nOption = 0;
    g_nFacility = LOG_USER;
}

int
setlogmask(int nMask)
{
    int nOld = g_nLogMask;

    if (nMask != 0) {
        g_nLogMask = nMask;
    }
    return nOld;
}

void
vsyslog(int nPriority, const char *szFmt, va_list ap)
{
    int nPri = nPriority & 0x07;
    char aBody[384];
    char aErr[512];
    int nBody;
    int nE = 0;
    const char *szPri;

    if (szFmt == NULL) {
        return;
    }
    if ((g_nLogMask & LOG_MASK(nPri)) == 0) {
        return;
    }
    (void)g_nFacility;

    nBody = vsnprintf(aBody, sizeof(aBody), szFmt, ap);
    if (nBody < 0) {
        return;
    }
    if (nBody >= (int)sizeof(aBody)) {
        nBody = (int)sizeof(aBody) - 1;
    }

    szPri = (nPri <= 7) ? s_aPri[nPri] : "info";
    if (g_aIdent[0] != '\0') {
        int nR = snprintf(aErr + nE, sizeof(aErr) - (size_t)nE, "%s: ",
                          g_aIdent);

        if (nR > 0) {
            nE += nR;
            if (nE >= (int)sizeof(aErr)) {
                nE = (int)sizeof(aErr) - 1;
            }
        }
    }
    if ((g_nOption & LOG_PID) != 0 && nE < (int)sizeof(aErr) - 1) {
        int nR = snprintf(aErr + nE, sizeof(aErr) - (size_t)nE, "[%d] ",
                          (int)getpid());

        if (nR > 0) {
            nE += nR;
            if (nE >= (int)sizeof(aErr)) {
                nE = (int)sizeof(aErr) - 1;
            }
        }
    }
    if (nE < (int)sizeof(aErr) - 1) {
        int nR = snprintf(aErr + nE, sizeof(aErr) - (size_t)nE, "<%s> ", szPri);

        if (nR > 0) {
            nE += nR;
            if (nE >= (int)sizeof(aErr)) {
                nE = (int)sizeof(aErr) - 1;
            }
        }
    }
    {
        size_t cbLeft = sizeof(aErr) - (size_t)nE;
        size_t cbCopy = (size_t)nBody;

        if (cbCopy >= cbLeft) {
            cbCopy = cbLeft > 0 ? cbLeft - 1 : 0;
        }
        if (cbCopy > 0) {
            memcpy(aErr + nE, aBody, cbCopy);
            nE += (int)cbCopy;
        }
    }
    if (nE > 0 && aErr[nE - 1] != '\n' && nE + 1 < (int)sizeof(aErr)) {
        aErr[nE++] = '\n';
    }
    if (nE > 0) {
        (void)write(2, aErr, (size_t)nE);
    }
}

void
syslog(int nPriority, const char *szFmt, ...)
{
    va_list ap;

    va_start(ap, szFmt);
    vsyslog(nPriority, szFmt, ap);
    va_end(ap);
}
