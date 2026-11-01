/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * OpenBSD less calls pledge at startup. GreenJade has no pledge.
 * Returning 0 lets less keep going.
 */
#include "gj_less.h"

int
pledge(const char *szPromises, const char *szExecPromises)
{
    (void)szPromises;
    (void)szExecPromises;
    return 0;
}
