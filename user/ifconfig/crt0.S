/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Naked _start for ifconfig. Syscalls only.
 */
    .text
    .globl _start
    .type  _start, @function
_start:
    xorl    %ebp, %ebp
    movq    (%rsp), %rdi
    leaq    8(%rsp), %rsi
    call    main
    movl    %eax, %edi
    movq    $60, %rax
    syscall
1:
    pause
    jmp     1b
    .size _start, .-_start
