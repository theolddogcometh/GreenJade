/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Naked SysV x86_64 _start for freestanding rtl8168_udx (-msse2).
 * C _start + sysretq RSP can be misaligned before the first C call.
 * No libcgj environ: this ELF is not a POSIX process.
 */
    .text
    .globl _start
    .type  _start, @function
_start:
    xorl    %ebp, %ebp
    andq    $-16, %rsp          /* SysV: 16-byte aligned before call */
    call    rtl8168_udx_c_entry
    /* ring-3 must not hlt */
1:
    pause
    jmp     1b
    .size _start, .-_start

    .section .note.GNU-stack,"",@progbits
