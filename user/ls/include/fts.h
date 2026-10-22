/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * OpenBSD FTS_ROOTLEVEL names for vendored ls. libcgj uses level 0 at roots.
 */
#pragma once
#include_next <fts.h>
#ifndef FTS_ROOTLEVEL
#define FTS_ROOTLEVEL 0
#endif
#ifndef FTS_ROOTPARENTLEVEL
#define FTS_ROOTPARENTLEVEL (-1)
#endif
#ifndef FTS_NAMEONLY
#define FTS_NAMEONLY 0x0100
#endif
