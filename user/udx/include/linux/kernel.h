/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Compile-time Linux kernel names over UDX. Not a .ko loader (G-AC-1).
 * Dual DoD A/B OPEN.
 */
#pragma once

#include <udx/udx.h>

#define printk      udx_printk

#define KERN_EMERG  ""
#define KERN_ALERT  ""
#define KERN_CRIT   ""
#define KERN_ERR    ""
#define KERN_WARNING ""
#define KERN_NOTICE ""
#define KERN_INFO   ""
#define KERN_DEBUG  ""
