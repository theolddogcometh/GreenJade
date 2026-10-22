/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * OpenBSD ls port stubs: pledge is a no-op on GreenJade; fmt_scaled is a
 * decimal fill of the OpenBSD 7-byte buffer; fflagstostr has no UFS flags.
 */
#include "util.h"

#include <stdio.h>

int
pledge(const char *szPromises, const char *szExecPromises)
{
    (void)szPromises;
    (void)szExecPromises;
    return 0;
}

int
fmt_scaled(long long nNumber, char *szBuf)
{
    if (szBuf == NULL) {
        return -1;
    }
    if (snprintf(szBuf, (size_t)FMT_SCALED_STRSIZE, "%lld", nNumber) < 0) {
        return -1;
    }
    return 0;
}

char *
fflagstostr(unsigned long uFlags)
{
    (void)uFlags;
    return "";
}
