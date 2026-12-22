/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 */
    .text
    .globl _start
    .type  _start, @function
_start:
    xorl    %ebp, %ebp
    andq    $-16, %rsp
    call    edu_udx_c_entry
1:
    pause
    jmp     1b
    .size _start, .-_start

    .section .note.GNU-stack,"",@progbits
