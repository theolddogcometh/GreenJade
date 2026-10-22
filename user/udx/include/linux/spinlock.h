/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Compile-time Linux spinlock names over UDX. Not irqsave (IRQs are threaded).
 * Dual DoD A/B OPEN.
 */
#pragma once

#include <udx/work.h>

typedef struct udx_spinlock spinlock_t;

#define spin_lock_init  udx_spin_lock_init
#define spin_lock       udx_spin_lock
#define spin_unlock     udx_spin_unlock

/* Process-context stand-in. There is no hard-IRQ save on this host. */
typedef struct {
    int locked;
} raw_spinlock_t;

#define raw_spin_lock_init(pLock) do { if (pLock) (pLock)->locked = 0; } while (0)
#define raw_spin_lock_irqsave(pLock, flags) \
    do { (void)(pLock); (flags) = 0; } while (0)
#define raw_spin_unlock_irqrestore(pLock, flags) \
    do { (void)(pLock); (void)(flags); } while (0)
#define raw_spin_lock(pLock) do { (void)(pLock); } while (0)
#define raw_spin_unlock(pLock) do { (void)(pLock); } while (0)
#define spin_lock_irqsave raw_spin_lock_irqsave
#define spin_unlock_irqrestore raw_spin_unlock_irqrestore

struct mutex {
    int locked;
};
#define mutex_init(pMtx) do { if (pMtx) (pMtx)->locked = 0; } while (0)
#define mutex_lock(pMtx) do { if (pMtx) (pMtx)->locked = 1; } while (0)
#define mutex_unlock(pMtx) do { if (pMtx) (pMtx)->locked = 0; } while (0)
