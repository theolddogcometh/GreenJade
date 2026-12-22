/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Exception stubs + IRQ stubs + common trap path.
 * Dual license MIT OR Apache-2.0. No GPL. Stamp-free residual (no version
 * stamp; never GJ_IMAGE_VERSION). Pure .S arch entry — no kprintf lamps here.
 *
 * Soft deepen (ABI-stable frames - trap.h / IDT must match):
 *
 *   Exception path (isr_stub_N -> isr_common -> trap_dispatch):
 *     CPU pushes SS/RSP/RFLAGS/CS/RIP [+ error] for ring transitions.
 *     Stub pushes error (0 if none) then vector, then isr_common saves
 *     all GPRs. Resulting layout is struct gj_trap_frame (gj/trap.h):
 *       r15 r14 r13 r12 r11 r10 r9 r8 rbp rdi rsi rdx rcx rbx rax
 *       vector error rip cs rflags rsp ss
 *     isr_common: cld + call trap_dispatch(rdi = frame*). Rare return
 *     restores GPRs, drops vector+error, iretq.
 *
 *   IRQ path (irq_stub_*): save only SysV caller-saved GPRs, cld, call
 *     C handler (EOI inside C), restore, iretq. No trap_frame - handlers
 *     are short notify/EOI paths (P-IRQ-4 spirit).
 *
 *   Vectors of note:
 *     0..31  CPU exceptions (error-code vectors: 8,10-14,17,30)
 *     48     Local APIC timer
 *     49     reschedule / wake IPI
 *     50     TLB shootdown IPI
 *     0x41   MSI-X device -> Notification
 *     128    i386 Linux int 0x80 (PE32/WoW64 compat)
 *
 * C3 arch entry residual (Soft!=product; this unit exclusive; G-AC-1):
 *   Soft residual documents ABI frames + hazard ownership. Soft PASS !=
 *   product Dual DoD close. Dual DoD A/B remain OPEN (agent!=close).
 *   G-AC-1: stubs never claim Linux .ko product AC / wire owner.
 *   Product isolation lives in trap policy / caps / process AS death
 *   order; this unit only delivers ABI-stable entry frames.
 *
 *   H1 (irq stack smash class): irq_stub_* are lean caller-saved only.
 *     C handlers must EOI/notify only - never net_eth_poll on IRQ stack
 *     (fault_class=H1_irq_stack_smash). Eth poll ownership stays thr /
 *     scheduler_run. Stubs enforce thin frame; C units hold TIMER_H1_*.
 *   H2 (string-as-code / wild-rip class): isr_common only builds
 *     gj_trap_frame then trap_dispatch. Rate caps, FAULT pin honesty,
 *     and I=1 residual lamps live in trap.c (C3 no-COM1 panel residual).
 *   H3 (death residual): thr_exit before as_destroy is process/thread
 *     order, not stub code. Frame handoff enables user-kill path in
 *     trap_dispatch; stubs never free AS / CR3.
 *
 * Soft residual honesty (Soft!=product dual MIT OR Apache-2.0):
 *   soft=1 product=0 soft_ne_product=1 dual_dod_a=OPEN dual_dod_b=OPEN
 *   G-AC-1=1 freestanding_class=SKIP product_gate=0 never_blocks_m0=1
 *   unit=isr_stubs.S arch=x86_64 entry=trap|irq Soft!=product
 *
 * greppable: Soft!=product | soft_ne_product=1 | G-AC-1=1
 * greppable: dual_dod_a=OPEN | dual_dod_b=OPEN | Dual DoD OPEN
 * greppable: fault_class=H1_irq_stack_smash | H2 | H3=death_residual
 * greppable: isr_common | irq_stub | trap: soft stats
 * greppable: isr: soft residual | isr: soft deepen | C3 arch entry
 * Grep: isr_common, irq_stub, trap: soft stats
 */
.section .text

/*
 * Ring 3 may enter with RFLAGS.AC=1; IDT delivery does not clear it.
 * iretq restores the saved AC. CLAC is #UD without SMAP, so gate on the flag.
 */
.extern gj_smap_clac
.macro SMAP_CLAC
    cmpb $0, gj_smap_clac(%rip)
    je .Lsmap_clac_skip\@
    clac
.Lsmap_clac_skip\@:
.endm

.macro ISR_NOERR n
.global isr_stub_\n
.type isr_stub_\n, @function
isr_stub_\n:
    pushq $0
    pushq $\n
    jmp isr_common
.endm

.macro ISR_ERR n
.global isr_stub_\n
.type isr_stub_\n, @function
isr_stub_\n:
    pushq $\n
    jmp isr_common
.endm

/*
 * Shared IRQ prologue/epilogue: caller-saved only (SysV).
 * Handler symbol is an extern C function; must EOI as needed.
 */
.macro IRQ_STUB name, handler
.global \name
.type \name, @function
.extern \handler
\name:
    push %rax
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %r8
    push %r9
    push %r10
    push %r11
    cld
    SMAP_CLAC
    call \handler
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rax
    iretq
.endm

ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13
ISR_ERR   14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_NOERR 21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_NOERR 29
ISR_ERR   30
ISR_NOERR 31

/* i386 Linux int 0x80 (vector 128) — PE32/WoW64 compat syscall */
.global isr_stub_128
.type isr_stub_128, @function
isr_stub_128:
    pushq $0
    pushq $128
    jmp isr_common

/*
 * Timer IRQ. The C handler only sets the quantum flag (H1: no schedule
 * and no net_eth_poll on the dedicated IRQ stack). Swap GS only for
 * 64-bit user CS 0x2b. 0x1b is 32-bit user; GS is already kernel.
 * Copy the 14-qword frame onto the thread kernel stack before
 * sched_preempt_if_due unless RSP is already that stack. A ring-0 tick
 * still on the shared IRQ stack must not switch_context there. If the
 * interrupted RSP (hardware frame, 96(%rsp)) lies in
 * [tss_irq_rsp0()-65536, tss_irq_rsp0()), that kernel frame still lives
 * on the shared stack: skip the schedule. The yield flag stays set.
 * If %gs:0 is 0, not canonical, or stack_res_kstack_ok fails, iretq
 * without scheduling.
 */
/* Embedded aKstack. Must match GJ_THR_KSTACK_SIZE (48 KiB / 49152) in gj/thread.h. */
.set TIMER_KSTACK_BYTES, 49152
/* Bytes in g_aRsp0Stack. Half-open range ends at tss_irq_rsp0(). */
.set IRQ_RSP0_BYTES, 65536
.extern tss_irq_rsp0
/*
 * skip is the pop / swapgs / iretq epilogue. Caller-saved GPRs die
 * across tss_irq_rsp0; the interrupted RSP is re-read from the frame.
 * No GPR is live into the epilogue. Do not push: that would move 96(%rsp).
 */
.macro SKIP_SCHED_IF_IRQ_RSP skip
    call tss_irq_rsp0
    mov 96(%rsp), %rdx
    cmp %rax, %rdx
    jae .Lirq_rsp_sched\@
    sub $IRQ_RSP0_BYTES, %rax
    cmp %rax, %rdx
    jb .Lirq_rsp_sched\@
    jmp \skip
.Lirq_rsp_sched\@:
.endm
.extern thread_exit
.extern timer_iret_retire
/*
 * iretq #GP(0) if CS is not a kernel or user code selector, or if a
 * kernel return rip is below the image (0.1.531: CS=0 RIP=0xb at
 * irq_stub_0). Retire the current thread on a private stack instead
 * of taking the fault. cli already held on the bad path.
 */
.macro IRET_OR_RETIRE
    cmpw $8, 8(%rsp)
    je .Liret_kern\@
    cmpw $0x1b, 8(%rsp)
    je .Liret_ok\@
    cmpw $0x2b, 8(%rsp)
    je .Liret_ok\@
    jmp .Liret_bad\@
.Liret_kern\@:
    cmpq $__kernel_start, (%rsp)
    jb .Liret_bad\@
    cmpq $__bss_start, (%rsp)
    jae .Liret_bad\@
.Liret_ok\@:
    iretq
.Liret_bad\@:
    /* (%rsp) is the interrupted RIP. Pass it before the stack switch. */
    mov (%rsp), %rdi
    cli
    lea .Liret_emerg_top(%rip), %rsp
    push $0
    jmp timer_iret_retire
.endm
.macro TIMER_STUB name, handler
.global \name
.type \name, @function
.extern \handler
.extern sched_preempt_if_due
\name:
    push %rax
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %r8
    push %r9
    push %r10
    push %r11
    cld
    SMAP_CLAC
    call \handler
    /* CS of the interrupted frame sits above the 9 saved GPRs.
     * 0x2b is GJ_GDT_USER_CS (sysret). GS was swapped there.
     * 0x1b is 32-bit user via iretq. GS is still the kernel percpu.
     * Ring 0 joins at 4: GS is already kernel. Do not swapgs. */
    mov 80(%rsp), %eax
    test $3, %al
    jz 4f
    cmp $0x2b, %ax
    jne 4f
    swapgs
4:
    mov %gs:0, %rax
    test %rax, %rax
    jz 3f
    /* Bits 63:47 must be all 0 or all 1. Anything else #GPs the store. */
    mov %rax, %rdi
    shr $47, %rdi
    jz 8f
    cmp $0x1ffff, %rdi
    jne 3f
8:
    /* Reservation or boot image, and the destination page is mapped. */
    push %rax
    mov %rax, %rdi
    call stack_res_kstack_ok
    test %eax, %eax
    pop %rax
    jz 3f
    /* rax = kstack top. Schedule in place only when this frame already
     * sits on that stack. Otherwise RSP is the shared IRQ stack. */
    cmp %rax, %rsp
    jae 5f
    mov %rax, %rdi
    sub $TIMER_KSTACK_BYTES, %rdi
    cmp %rdi, %rsp
    jb 5f
    SKIP_SCHED_IF_IRQ_RSP 9f
    call sched_preempt_if_due
    jmp 9f
5:
    /* 14 qwords. A mov loop, not rep movs: compat ES/DS can #GP rep. */
    sub $120, %rax
    and $-16, %rax
    add $8, %rax
    mov %rsp, %rsi
    mov %rax, %rdi
    mov $14, %ecx
6:
    mov (%rsi), %rdx
    mov %rdx, (%rdi)
    add $8, %rsi
    add $8, %rdi
    dec %ecx
    jnz 6b
    mov %rdi, %rsp
    sub $112, %rsp
    SKIP_SCHED_IF_IRQ_RSP 9f
    call sched_preempt_if_due
9:
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rax
    cmpw $0x2b, 8(%rsp)
    jne 7f
    swapgs
7:
    IRET_OR_RETIRE
3:
    cmpw $0x2b, 80(%rsp)
    jne 2f
    swapgs
    jmp 2f
2:
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rax
    IRET_OR_RETIRE
.endm

/* IRQ0 timer (legacy PIT path) — no error code; EOI in C handler */
TIMER_STUB irq_stub_0, irq_timer_handler

/*
 * Unhandled PIC IRQs (vectors 33–47). Real hardware often delivers a
 * spurious IRQ7 (vector 39) the moment IF is set after PIC remap; without
 * a present IDT gate that becomes #GP(err=IDT|EXT|index=39) — G752 halt
 * inside timer_irq_enable right after sti. Shared EOI stub is enough.
 */
IRQ_STUB irq_stub_pic_spurious, irq_pic_spurious_handler

/* Local APIC timer (vector 48). EOI and the tick. Slice on the thread stack. */
TIMER_STUB irq_stub_apic_timer, apic_timer_irq

/* Reschedule / wake IPI (vector 49) — EOI only, wakes HLT */
IRQ_STUB irq_stub_ipi_resched, apic_ipi_resched_irq

/* TLB shootdown IPI (vector 50) */
IRQ_STUB irq_stub_ipi_tlb, apic_ipi_tlb_irq

/* MSI-X device IRQ (vector 0x41) → Notification */
IRQ_STUB irq_stub_msix, irq_msix_handler

.extern trap_dispatch
.global isr_common
.type isr_common, @function
isr_common:
    /* Full GPR save → struct gj_trap_frame (see trap.h). */
    push %rax
    push %rbx
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %rbp
    push %r8
    push %r9
    push %r10
    push %r11
    push %r12
    push %r13
    push %r14
    push %r15
    mov %rsp, %rdi
    cld                       /* SysV: DF clear before C */
    SMAP_CLAC
    call trap_dispatch
    /* If returns: restore and iretq (rare — user kill may return to idle) */
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rbp
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rbx
    pop %rax
    add $16, %rsp   /* vector + error */
    iretq

.size isr_common, . - isr_common

.section .bss
.align 16
.Liret_emerg:
    .skip 4096
.Liret_emerg_top:

.section .note.GNU-stack,"",@progbits
