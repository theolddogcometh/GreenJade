/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Same load address as user/init/user.ld, plus the module_init section
 * that udx_linux_module_init_run walks.
 */
ENTRY(_start)

SECTIONS
{
    . = 0x4000000;

    .text : {
        *(.text .text.*)
    }

    .rodata : {
        *(.rodata .rodata.*)
    }

    .udx_mod_init : {
        __start_udx_mod_init = .;
        KEEP(*(udx_mod_init))
        __stop_udx_mod_init = .;
    }

    .udx_mod_exit : {
        __start_udx_mod_exit = .;
        KEEP(*(udx_mod_exit))
        __stop_udx_mod_exit = .;
    }

    .data : {
        *(.data .data.*)
    }

    .bss : {
        *(.bss .bss.*)
        *(COMMON)
    }

    /DISCARD/ : {
        *(.note .note.*)
        *(.comment)
        *(.eh_frame*)
    }
}
