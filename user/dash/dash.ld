/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * dash /bin/sh. OpenSSH session ELFs use user/init/user.ld at
 * 0x4000000. A shared address space cannot load dash there.
 * 0x3200000 sits above the 0x3000000 true/false stub and below
 * that window. Dual DoD B OPEN.
 */
ENTRY(_start)

SECTIONS
{
    . = 0x3200000;

    .text : {
        *(.text .text.*)
    }

    .rodata : {
        *(.rodata .rodata.*)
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
