/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * One recursive lock for PCI configuration ports (see gj/pci_cfg.h).
 */
#include <gj/cpu.h>
#include <gj/pci_cfg.h>
#include <gj/spinlock.h>

static struct gj_spinlock g_lockPciCfg = GJ_SPINLOCK_INIT;
static struct gj_cpu *g_pPciCfgOwner;
static u32 g_u32PciCfgDepth;

u64
gj_pci_cfg_lock(void)
{
    u64 u64Flags = gj_irq_save();
    struct gj_cpu *pCpu = cpu_current();

    if (__atomic_load_n(&g_pPciCfgOwner, __ATOMIC_RELAXED) != pCpu) {
        gj_spin_lock(&g_lockPciCfg);
        __atomic_store_n(&g_pPciCfgOwner, pCpu, __ATOMIC_RELAXED);
    }
    g_u32PciCfgDepth++;
    return u64Flags;
}

void
gj_pci_cfg_unlock(u64 u64Flags)
{
    if (--g_u32PciCfgDepth == 0u) {
        __atomic_store_n(&g_pPciCfgOwner, (struct gj_cpu *)NULL,
                         __ATOMIC_RELAXED);
        gj_spin_unlock(&g_lockPciCfg);
    }
    gj_irq_restore(u64Flags);
}
