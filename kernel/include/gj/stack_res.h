/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Per-thread stack reservation. The window is the size of physical RAM.
 * Only touched pages are mapped. The low page is a guard.
 */
#ifndef GJ_STACK_RES_H
#define GJ_STACK_RES_H

#include <stdint.h>

void stack_res_init(void);
/* Syscall-stack top for table slot idx. 0 if PMM/VMM cannot map it. */
u64 stack_res_kstack(u32 idx);
/* Run-stack top for the initial switch frame. 0 on failure. */
u64 stack_res_run(u32 idx);
/* 1 if va sits in any reservation, including the guard page. */
int stack_res_owns(u64 va);
/* 1 if va is a reservation guard page. */
int stack_res_is_guard(u64 va);
/* Map one not-present page inside a reservation above the guard. */
int stack_res_grow(u64 va);
/* 1 if a ring-3 frame copy onto this stack top is safe. */
int stack_res_kstack_ok(u64 top);
/* Run-window guard of the reservation that owns kstack_top. 0 if none. */
u64 stack_res_run_guard(u64 kstack_top);
/* User ELF stack: map a hole in (guard, top). 1 if mapped. */
int stack_user_grow(u64 va, u64 stack_top);
void stack_res_prove_entry(void *pArg);
/* Map this slot's prefaulted pages into a process CR3. */
void stack_res_install(u32 idx, u64 cr3);
/* Park a thread after a guard fault. Does not return to the fault. */
void stack_res_exited(void);

#endif
