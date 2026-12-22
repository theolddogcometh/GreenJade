/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * PCI configuration mechanism #1 (CF8/CFC) is one address latch shared by
 * every CPU. Hold this lock for each address+data pair, and across any
 * read-modify-write or BAR sizing sequence. Recursive on the owning CPU.
 */
#ifndef GJ_PCI_CFG_H
#define GJ_PCI_CFG_H

#include <gj/types.h>

/** Mask local interrupts, take the config lock, return the prior flags. */
u64 gj_pci_cfg_lock(void);

/** Release one level and restore the flags from the matching lock. */
void gj_pci_cfg_unlock(u64 u64Flags);

#endif /* GJ_PCI_CFG_H */
