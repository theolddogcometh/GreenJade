/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Userspace ISA identity (same rules as kernel/include/gj/arch.h).
 * Exactly one of GJ_ARCH_X86_64 / GJ_ARCH_AARCH64.
 */
#pragma once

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

static inline void
gj_arch_mfence(void)
{
#if defined(GJ_ARCH_X86_64)
    __asm__ volatile("mfence" ::: "memory");
#elif defined(GJ_ARCH_AARCH64)
    __asm__ volatile("dmb sy" ::: "memory");
#else
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
}
