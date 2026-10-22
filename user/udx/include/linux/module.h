/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Compile-time module metadata only. Not insmod, not a .ko loader (G-AC-1).
 * Dual DoD A/B OPEN.
 */
#pragma once

/*
 * Unmodified drivers end in module_init() / module_pci_driver().
 * The macro only records the function. udx_linux_module_init_run()
 * calls it after udx_init(). This is not insmod and not a .ko (G-AC-1).
 */
void udx_linux_register_init(int (*pfn)(void));
void udx_linux_register_exit(void (*pfn)(void));
int  udx_linux_module_init_run(void);
void udx_linux_module_exit_run(void);

#define module_init(fn) \
    static int (* const udx_mi_##fn)(void) \
        __attribute__((used, section("udx_mod_init"))) = (fn)
#define module_exit(fn) \
    static void (* const udx_me_##fn)(void) \
        __attribute__((used, section("udx_mod_exit"))) = (fn)

#define MODULE_LICENSE(szLic)
#define MODULE_AUTHOR(szWho)
#define MODULE_DESCRIPTION(sz)
#define MODULE_SOFTDEP(sz)
#define MODULE_FIRMWARE(sz)
#define MODULE_DEVICE_TABLE(kind, tab)
