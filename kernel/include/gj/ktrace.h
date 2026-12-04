/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Original GreenJade syscall trace. Not a copy of OpenBSD kern_ktrace.c.
 * Record type numbers match OpenBSD sys/sys/ktrace.h (KTR_SYSCALL=1,
 * KTR_SYSRET=2), vendored under third_party/bsd/openbsd-ktrace/.
 * The running log is text so it does not link that BSD tree into the TCB.
 * Dual DoD A/B OPEN.
 */
#ifndef GJ_KTRACE_H
#define GJ_KTRACE_H

#include <gj/syscall.h>
#include <gj/types.h>

/* GJ_SYS_KTRACE is 487 in gj/syscall.h. Do not define it again.
 * arg0 = op. 1 enable, 0 disable, 2 pull.
 * Pull: arg1 = user buffer, arg2 = capacity. i64Ret = bytes copied.
 * 487 is in the private native band, so LINUX personality still hits it. */

void gj_ktrace_set(u32 u32On);
void gj_ktrace_note_enter(const struct gj_syscall_regs *pRegs);
void gj_ktrace_note_ret(const struct gj_syscall_regs *pRegs);
i64 gj_ktrace_pull(char *pDst, u32 cbDst);
void gj_ktrace_boot_selftest(void);

#endif
