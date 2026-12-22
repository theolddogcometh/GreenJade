# GreenJade UDX — Linux-shaped porter contract

| Field | Value |
|-------|--------|
| **Status** | Honesty (PR1a). Soft ≠ product. Dual DoD **A/B OPEN** |
| **Law** | Dual **MIT OR Apache-2.0** knano TCB · **G-AC-1** |
| **Code** | `user/udx/` (`make udx` → `build/libudx.a`) |
| **Design** | [USERSPACE_LINUX_DRIVER_HOST.md](USERSPACE_LINUX_DRIVER_HOST.md) |
| **Companions** | [ABI_FIRST_PIVOT.md](ABI_FIRST_PIVOT.md) · [DDI_SOFT.md](DDI_SOFT.md) · [LAPTOP_LINUX_DRIVER_HOST.md](LAPTOP_LINUX_DRIVER_HOST.md) · [LINUX_MODULE_PATH.md](LINUX_MODULE_PATH.md) |

## Product path

**Linux-shaped userspace** over hot+cold Linux ABI / doors / **DDI·UDX**.

Do **not** rewrite PCI class drivers in-tree. knano ships the shim (`libudx` + doors). The class program lives in a **userspace ELF** on the machine that runs it.

| Allowed | Forbidden |
|---------|-----------|
| Linux-shaped `probe` / `remove` / `ioremap` / threaded IRQ / `dma_*` against UDX | In-tree ChipCmd / FOVW / TNPDS deepen of `rtl8168_udx` |
| User-installable **GPL userspace ELF** on **their** machine | GPL **source** in knano TCB (`kernel/` `user/` `scripts/` `abandoned/` dual trees) |
| knano-written adapter headers wrapping `udx_*` | Linux **`.ko` in the GJ kernel** (**G-AC-1**) |
| T0 **virtio-net** | Claiming Dual DoD close from bind lamps / ARP / ping / banner |

## Adapter

The **adapter** is knano-written `linux/*.h` wrapping `udx_*` (name-shim: Linux API names → `udx_*`).

| It is | It is not |
|-------|-----------|
| Compile-time headers so a Linux-shaped driver `.c` can call UDX | A load-time header generator |
| Dual-license knano glue | `insmod` / `finit_module` / in-kernel `.ko` |
| The porter surface | A knano daemon or Solaris `devmgr` process |

GPL driver **source** stays off knano. The user may compile a static GJ ELF (`user.ld` `ENTRY(_start)` at `0x4000000`, `libudx.a` + `libgj`) on **their disk**. That ELF is in policy. Shipping those headers is **not** Dual DoD close and is **not** “unmodified `r8169.c` runs.”

## Doors (do not confuse NRs)

| Surface | Number | Role |
|---------|--------|------|
| **`GJ_SYS_DDI`** | **483** | SCAN / GET / OPEN / **MAP_BAR** / CFG / DMA_NOTE. Always-native private band. |
| Linux **103** | `klogctl` | **Not** DDI. Stale `GJ_SYS_DDI=103` in comments/glass is leftover. |
| Linux **`mmap` 9** | heap / vfs_ram file / io_uring | **Not** BAR. BAR map = **`DDI_OP_MAP_BAR`**. |
| `GJ_SYS_NET` | 480 | ETH_INJECT / TX_PULL / UDX_READY / SET_MAC (netdev wrap). |
| `GJ_SYS_NOTIFY_WAIT` | 482 | MSI-X badge wait. |

## Linux → UDX names (shim)

| Linux-shaped name | UDX |
|-------------------|-----|
| `pci_register_driver` / `probe` / `remove` | `udx_pci_register_driver` · same names on `struct udx_pci_driver` |
| `pci_enable_device` | `udx_pci_enable` |
| `ioremap` / `readl` / `writel` | `udx_ioremap` / `udx_readl` / `udx_writel` |
| `request_irq` | `udx_request_irq` (**threaded**; kernel notifies) |
| `dma_alloc_coherent` / `dma_map_single` | `udx_dma_alloc_coherent` / `udx_dma_map_single` |
| DDI `quiesce` | `pfnQuiesce` (best-effort; kernel Phase-A is the revoke) |

Driver `.c` must not mint/revoke caps, program IOMMU page tables, or load a `.ko`.

## Retired product NIC hop

`user/drivers/rtl8168_udx` is **retired as the product NIC hop**.

| Rule | Meaning |
|------|---------|
| Do **not** deepen ChipCmd | No in-tree 8168 class rewrite. |
| Live laptop NIC ELF | Userspace `r8169_udx` (`user/drivers/r8169_host/` + `GJ_R8169_SRC`) runs under catalog tag `rtl8168_udx` (`GJ_RTL8168_UDX_LAUNCH=1` in `config.h`). The UEFI stub loads it from the ESP. `GJ_R8169_EMBED=1` is the bring-up override. |
| `ddi_host` | Inventory only, not the 8168 BAR / ChipCmd writer. |
| T0 net | **virtio-net** (QEMU). Dual DoD **B stays OPEN**. |

`xhci_udx` is **not** retired (Dual DoD **A**; `USBCMD.RS=1` allowed only for the named `GJ-PERSIST/logs` write).

## Dual DoD (OPEN)

| # | Close when | Not close |
|---|------------|-----------|
| **A** | Host USB path on `xhci_udx` | Scratchpad / RS-off / soft BOT lamps / `GJ-PERSIST/logs` write alone. `USBCMD.RS=1` is allowed only for the named `GJ-PERSIST/logs` write (operator 2026-12-03). |
| **B** | Host **interactive** `ssh -t 10.200.125.50` | Banner / ARP / ping / PK_OK / SUCCESS / `true` / remote `echo`. Retired `rtl8168_udx` hop ≠ close. |

Soft inject / SCAN / MAP_BAR / probe lamps ≠ product. Fly stamp is `GJ_IMAGE_VERSION` — do not invent next N; **0.2.0** reserved.

*G-AC-1 · Soft ≠ product · Dual DoD A/B OPEN.*
