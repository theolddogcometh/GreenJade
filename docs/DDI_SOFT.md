# GreenJade — Soft DDI / doors

| Field | Value |
|-------|--------|
| **Status** | Soft stub + live door NR. Soft ≠ product. Dual DoD **A/B OPEN** |
| **Law** | Dual MIT OR Apache-2.0 knano TCB · **G-AC-1** |
| **Code** | `kernel/drv/ddi_door.c` · `kernel/drv/devmgr_soft.c` · `kernel/include/gj/devmgr.h` |
| **Companions** | [ABI_FIRST_PIVOT.md](ABI_FIRST_PIVOT.md) · [UDX_LINUX_PORTER.md](UDX_LINUX_PORTER.md) · [LAPTOP_LINUX_DRIVER_HOST.md](LAPTOP_LINUX_DRIVER_HOST.md) · [USERSPACE_LINUX_DRIVER_HOST.md](USERSPACE_LINUX_DRIVER_HOST.md) |

## Door number

| Surface | Value | Not |
|---------|-------|-----|
| **`GJ_SYS_DDI`** | **483** | Linux **103** (`klogctl`). Stale `GJ_SYS_DDI=103` is leftover glass/comments. |
| **`mmap` NR 9** | heap / vfs_ram file / io_uring | **Not** BAR. |
| **BAR map** | **`DDI_OP_MAP_BAR`** → `vmm_map_user_device` | Not `mmap(2)`. No `/dev/vfio`. |

Private band **480–486** is always-native so LINUX-persona hosts keep DDI/NET/NOTIFY without stealing `gettimeofday`/`klogctl`.

## What soft DDI is

Publish SCAN / GET / OPEN / MAP_BAR so a **userspace** host can see PCI and map a BAR. Caps stay hidden. Soft OPEN is a **handle**, not a CNode mint. `gj_cap_ddi_*_product_ready()` stays **0**.

```text
userspace ELF  →  GJ_SYS_DDI 483  →  SCAN / GET / OPEN / MAP_BAR
               →  Linux mmap 9 = heap/file only
```

Product path remains [ABI_FIRST_PIVOT.md](ABI_FIRST_PIVOT.md): Linux-shaped userspace over hot+cold ABI / DDI·UDX. Stop in-tree class-driver rewrite.

## Ops (soft → product)

| Op | Soft today | Product later |
|----|------------|---------------|
| SCAN / GET | Live CF8 inventory | Same observation |
| OPEN | Soft handle; not exclusive | Class-owner exclusive per BDF (`GJ_ERR_BUSY` on second **class** OPEN) |
| MAP_BAR | UC user PTEs | MMIO_FRAME cap; still not mmap 9 |
| CFG | Live CF8 read | Same |
| DMA_NOTE | Identity / software table | Window cap (no new ordinal in v1) |
| CLOSE / death | Slot forget; unmap OPEN | Phase-A: mask, `~BME` on **8168 only**, unmap, software revoke. Never Command RMW on `8086:a12f` |

Fail closed: unknown op → error; no ambient bus-master; no `.ko` load path (**G-AC-1**).

## Hosts vs inventory

| Process | Role |
|---------|------|
| Adapter + user-disk ELF | Future 8168 class owner (GPL ELF on **their** machine is in policy; GPL source stays out of knano) |
| `rtl8168_udx` | **Retired** product NIC hop — do not launch; do not deepen ChipCmd. 8168 class slot **vacant**. |
| `xhci_udx` | Dual DoD **A** class residual. Never `USBCMD.RS=1` unless operator-named. |
| `ddi_host_gj` | Inventory SCAN/GET/CFG. **Must not** become the 8168 BAR / ChipCmd writer. |

T0 net is **virtio-net**. Adapter = knano-written `linux/*.h` wrapping `udx_*` — not a load-time header generator, not `insmod`.

## Dual DoD (OPEN)

Soft scan / bind / MAP_BAR / `product_ready` lamps **do not** close:

| # | Close when |
|---|------------|
| **A** | Host USB path on `xhci_udx` (scratchpad / RS-off ≠ close) |
| **B** | Host interactive `ssh -t 10.200.125.50` |

Fly stamp is `GJ_IMAGE_VERSION`. Do not invent next N. **0.2.0** reserved.

*G-AC-1 · Soft ≠ product · Dual DoD A/B OPEN.*
