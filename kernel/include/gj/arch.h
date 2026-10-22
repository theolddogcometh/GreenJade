/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * ISA identity for GreenJade product builds (x86_64 or aarch64).
 * Pure C11 header: macros + static inlines. No runtime state.
 *
 * Exactly one of GJ_ARCH_X86_64 / GJ_ARCH_AARCH64 is 1.
 * Makefile may -DGJ_ARCH_*=1; otherwise derive from the compiler.
 * Shared .c files call gj_arch_* instead of scattering __x86_64__.
 *
 * greppable: GJ_ARCH_X86_64 GJ_ARCH_AARCH64 GJ_ARCH_NAME
 */
#pragma once

#include <gj/types.h>

#if defined(GJ_ARCH_X86_64) && defined(GJ_ARCH_AARCH64)
#error "GJ_ARCH_X86_64 and GJ_ARCH_AARCH64 are mutually exclusive"
#endif

#if !defined(GJ_ARCH_X86_64) && !defined(GJ_ARCH_AARCH64)
#if defined(__x86_64__)
#define GJ_ARCH_X86_64 1
#elif defined(__aarch64__)
#define GJ_ARCH_AARCH64 1
#else
#error "GreenJade ISA: build x86_64 or aarch64 (or -DGJ_ARCH_X86_64 / GJ_ARCH_AARCH64)"
#endif
#endif

#if defined(GJ_ARCH_X86_64)
#define GJ_ARCH_NAME "x86_64"
#elif defined(GJ_ARCH_AARCH64)
#define GJ_ARCH_NAME "aarch64"
#endif

/** Contended-spin pause (x86 PAUSE / aarch64 YIELD). */
static inline void
gj_arch_cpu_relax(void)
{
#if defined(GJ_ARCH_AARCH64)
    __asm__ volatile("yield" ::: "memory");
#elif defined(GJ_ARCH_X86_64)
    __asm__ volatile("pause" ::: "memory");
#else
    __asm__ volatile("" ::: "memory");
#endif
}

/** Idle wait (x86 PAUSE / aarch64 WFE). Not hlt. */
static inline void
gj_arch_cpu_wait(void)
{
#if defined(GJ_ARCH_AARCH64)
    __asm__ volatile("wfe" ::: "memory");
#elif defined(GJ_ARCH_X86_64)
    __asm__ volatile("pause" ::: "memory");
#else
    __asm__ volatile("" ::: "memory");
#endif
}

/** Store/load fence for MMIO / UC. */
static inline void
gj_arch_mfence(void)
{
#if defined(GJ_ARCH_X86_64)
    __asm__ volatile("mfence" ::: "memory");
#elif defined(GJ_ARCH_AARCH64)
    __asm__ volatile("dmb ish" ::: "memory");
#else
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
}

/** Panic / halt-forever (x86 cli;hlt / aarch64 wfe). */
static inline void
gj_arch_halt_forever(void)
{
    for (;;) {
#if defined(GJ_ARCH_AARCH64)
        __asm__ volatile("wfe");
#elif defined(GJ_ARCH_X86_64)
        __asm__ volatile("cli; hlt");
#else
        __asm__ volatile("" ::: "memory");
#endif
    }
}

/** Disable local IRQs; return flags for gj_arch_irq_restore. */
static inline u64
gj_arch_irq_save(void)
{
    u64 u64Flags;

#if defined(GJ_ARCH_X86_64)
    __asm__ volatile("pushfq; popq %0; cli"
                     : "=r"(u64Flags)
                     :
                     : "memory", "cc");
#elif defined(GJ_ARCH_AARCH64)
    __asm__ volatile("mrs %0, daif" : "=r"(u64Flags));
    __asm__ volatile("msr daifset, #2" ::: "memory");
#else
    u64Flags = 0;
#endif
    return u64Flags;
}

/** Restore IRQ flags from gj_arch_irq_save. */
static inline void
gj_arch_irq_restore(u64 u64Flags)
{
#if defined(GJ_ARCH_X86_64)
    __asm__ volatile("pushq %0; popfq" : : "r"(u64Flags) : "memory", "cc");
#elif defined(GJ_ARCH_AARCH64)
    __asm__ volatile("msr daif, %0" : : "r"(u64Flags) : "memory");
#else
    (void)u64Flags;
#endif
}

/** 1 if local IRQs look disabled. Unknown ISA → 0. */
static inline int
gj_arch_irq_disabled_soft(void)
{
#if defined(GJ_ARCH_X86_64)
    u64 u64Flags;

    __asm__ volatile("pushfq; popq %0" : "=r"(u64Flags) : : "memory", "cc");
    return ((u64Flags & (1ull << 9)) == 0ull) ? 1 : 0;
#elif defined(GJ_ARCH_AARCH64)
    u64 u64Daif;

    __asm__ volatile("mrs %0, daif" : "=r"(u64Daif));
    return ((u64Daif & (1ull << 7)) != 0ull) ? 1 : 0;
#else
    return 0;
#endif
}
