/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Walk module_init records from an unmodified driver translation unit.
 * Link this file with that .o. It is not part of libudx, so drivers that
 * do not use module_init do not need the section symbols.
 * Not insmod. Not a .ko. G-AC-1. Dual DoD A/B OPEN.
 */
#include <udx/udx.h>

extern int (*__start_udx_mod_init[])(void);
extern int (*__stop_udx_mod_init[])(void);
extern void (*__start_udx_mod_exit[])(void);
extern void (*__stop_udx_mod_exit[])(void);

int
udx_linux_module_init_run(void)
{
    int (**ppFn)(void);
    int nRc;

    nRc = 0;
    for (ppFn = __start_udx_mod_init; ppFn < __stop_udx_mod_init; ppFn++) {
        if (*ppFn == NULL) {
            continue;
        }
        nRc = (*ppFn)();
        if (nRc != 0) {
            return nRc;
        }
    }
    return 0;
}

void
udx_linux_module_exit_run(void)
{
    void (**ppFn)(void);

    for (ppFn = __start_udx_mod_exit; ppFn < __stop_udx_mod_exit; ppFn++) {
        if (*ppFn != NULL) {
            (*ppFn)();
        }
    }
}
