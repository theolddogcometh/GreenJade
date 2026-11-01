/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Naked SysV x86_64 _start for vendored OpenBSD less. Same contract as ls:
 * do not use libcgj crt0.c (callee-saves vs kernel argv block).
 * argv[0] basename "more" is how OpenBSD turns less into more.
 */
    .text
    .globl _start
    .type  _start, @function
_start:
    xorl    %ebp, %ebp
    movq    (%rsp), %rdi
    leaq    8(%rsp), %rsi
    movq    %rdi, %rax
    leaq    16(%rsp,%rax,8), %rdx
    movq    %rdx, environ(%rip)
    pushq   %rdi
    pushq   %rsi
    pushq   %rdx
    call    _libcgj_stdio_init
    movq    (%rsp), %rdi
    call    _libcgj_env_init
    movq    8(%rsp), %rsi
    movq    (%rsi), %rdi
    testq   %rdi, %rdi
    jz      1f
    call    _libcgj_set_progname
1:
    popq    %rdx
    popq    %rsi
    popq    %rdi
    call    main
    movl    %eax, %edi
    call    exit
2:
    pause
    jmp     2b
    .size _start, .-_start

    .section .note.GNU-stack,"",@progbits
