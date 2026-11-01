/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * OpenBSD less calls tcsetattr with TCSASOFT. Linux termios has no such bit.
 * Zero means "apply the modes we passed."
 */
#ifndef GJ_LESS_TERMIOS_H
#define GJ_LESS_TERMIOS_H

#include_next <termios.h>

#ifndef TCSASOFT
#define TCSASOFT 0
#endif

#endif
