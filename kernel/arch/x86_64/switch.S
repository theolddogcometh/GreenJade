/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Cooperative context switch (kernel threads).
 *
 *   void switch_context(u64 *pOldRsp, u64 u64NewRsp);
 *     rdi = &old->u64Rsp
 *     rsi = new->u64Rsp   (absolute stack pointer value, not a pointer-to)
 *
 * Soft deepen (ABI-stable frame contract - thr_build_initial_rsp must match):
 *
 *   Saved frame layout at *pOldRsp after switch (low -> high address):
 *     +0x00  r15
 *     +0x08  r14
 *     +0x10  r13
 *     +0x18  r12
 *     +0x20  rbx
 *     +0x28  rbp
 *     +0x30  rip   (return address; ret pops this)
 *
 *   A saved rip outside [__kernel_start, __bss_start) is not kernel
 *   text. That includes BSS thread slots and a smashed low rip
 *   (0.1.530 #UD rip=0x13). Do not ret, and do not touch that rsp.
 *   Load the private 4096-byte emergency stack in this file, set
 *   rsp ≡ 8 (mod 16), and jmp thread_exit. thread_exit does not
 *   return. One stack is enough for -smp 1.
 *
 *   thr_build_initial_rsp (thread.c) pushes in reverse so the first resume
 *   pops r15..rbp then rets into thread_trampoline. Do not reorder pushes
 *   without updating thr_build_initial_rsp and any hand-built frames.
 *
 *   Only SysV callee-saved GPRs are preserved (rbx, rbp, r12-r15). Caller-
 *   saved regs are live only across C calls, not across schedule().
 *   Does not touch CR3, GS, FPU/SSE, or per-CPU SYSCALL user shadows -
 *   those are the scheduler / thread_install_kstack responsibility.
 *
 * C3 arch entry residual (Soft!=product; this unit only; stamp-free):
 *   Arch soft edge for schedule()->switch_context coop path. Soft residual
 *   honesty only - does NOT claim product RR / full preemption complete.
 *   Dual DoD A/B remain OPEN. G-AC-1: no Linux .ko product AC from this unit
 *   (dual MIT OR Apache-2.0 only; no GPL).
 *   H1: switch_context is thr-stack schedule path only - never net_eth_poll
 *       and never hot IRQ entry (caller = schedule/C; IRQ handlers must not
 *       call this). net_eth_irq=0 stands at this edge.
 *   H2: no kprintf/serial in this TU - no stamp storms / no small-stack flood.
 *   H3: death residual is thread_exit_process (C) - this edge only swaps
 *       callee-saved frames; thr kill / as_destroy order is not rewritten here.
 *   Soft notes (product later, Soft!=product today):
 *     - no FPU/SSE/xsave path (integer coop soft only)
 *     - no CR3/AS switch here (process_as_activate / thr u64Cr3 is C)
 *     - no GS / SYSCALL USER_* shadow swap here (thread_install_kstack / C)
 *   greppable: Soft!=product * G-AC-1 * Dual DoD OPEN
 *              switch_context * thr_build_initial_rsp
 *              C3 arch entry residual * soft_ne_product=1
 *              net_eth_irq=0 * H1 * H2 * H3
 *
 * Grep: switch_context, thr_build_initial_rsp, Soft!=product
 */
.section .text
.global switch_context
.type switch_context, @function
.extern thread_exit
.extern switch_context_bad
switch_context:
    /*
     * The BSS-rip check snapshots (%rsp) into %rax, then ret pops
     * (%rsp) again. IF=1 in that window lets the timer stub rewrite
     * the slot (0.1.528 #UD at &g_aThreads[6], CS=8, IF=1). cli
     * covers the pops, the check, and ret. Do not sti here.
     * schedule() returns with IF still clear; the idle loop and
     * iretq put it back. Sti in schedule's epilogue triple-faulted
     * 0.1.529 on sessiond SYS_EXIT.
     *
     * 0.1.541 VFIO: rsi was 0x28708948de220f07 (bytes inside
     * cpu_load_cr3) and rdi was 0x28. The pop #SS'd and -no-reboot
     * exited. Reject that pair before any push or store.
     */
    cli
    /* rdi = &old->u64Rsp, rsi = new->u64Rsp */
    test $7, %rsi
    jnz .Lswitch_args
    mov %rsi, %rax
    shr $47, %rax
    jnz .Lswitch_args
    cmp $0x1000, %rsi
    jb .Lswitch_args
    test $7, %rdi
    jnz .Lswitch_args
    mov %rdi, %rax
    shr $47, %rax
    jnz .Lswitch_args
    cmp $0x1000, %rdi
    jb .Lswitch_args
    push %rbp
    push %rbx
    push %r12
    push %r13
    push %r14
    push %r15
    mov %rsp, (%rdi)       /* *pOldRsp = current SP (points at r15) */
    mov %rsi, %rsp         /* switch to new stack */
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %rbx
    pop %rbp
    /* (%rsp) is the saved rip. Well-formed frames are ≡ 8 (mod 16).
     * cli above this load stays through ret, so the slot cannot
     * change between the compare and the pop. */
    mov (%rsp), %rax
    lea __kernel_start(%rip), %rcx
    cmp %rcx, %rax
    jb .Lswitch_bad
    lea __bss_start(%rip), %rcx
    cmp %rcx, %rax
    jb .Lswitch_ret
.Lswitch_bad:
    /* Not kernel text. Do not touch the corrupt stack. */
    lea .Lswitch_emerg_top(%rip), %rsp
    push $0
    jmp thread_exit
.Lswitch_args:
    /* rdi/rsi still the rejected pointers. Emergency stack, then report. */
    lea .Lswitch_emerg_top(%rip), %rsp
    push $0
    call switch_context_bad
    jmp thread_exit
.Lswitch_ret:
    ret

.size switch_context, . - switch_context

/* Bad-rip park only. Not a thread stack. One CPU (-smp 1). */
.section .bss
.align 16
.Lswitch_emerg:
    .skip 4096
.Lswitch_emerg_top:

.section .note.GNU-stack,"",@progbits
