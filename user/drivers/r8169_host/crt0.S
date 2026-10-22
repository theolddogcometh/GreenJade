/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Freestanding _start for the userspace r8169 host. Not a .ko.
 */
    .text
    .globl _start
    .type  _start, @function
_start:
    xorl    %ebp, %ebp
    andq    $-16, %rsp
    call    r8169_udx_c_entry
1:
    pause
    jmp     1b
    .size _start, .-_start

    .section .note.GNU-stack,"",@progbits
