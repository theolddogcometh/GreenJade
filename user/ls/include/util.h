/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * OpenBSD <util.h> subset for vendored ls against libcgj. Glue only.
 */
#ifndef GJ_LS_UTIL_H
#define GJ_LS_UTIL_H

#include <stddef.h>

#define FMT_SCALED_STRSIZE 7

int getbsize(int *pHeaderLen, long *pBlockSize);
int fmt_scaled(long long nNumber, char *szBuf);
int pledge(const char *szPromises, const char *szExecPromises);
char *fflagstostr(unsigned long uFlags);

#endif
