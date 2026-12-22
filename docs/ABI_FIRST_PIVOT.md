# GreenJade — ABI-first pivot

| Field | Value |
|-------|--------|
| **Status** | **Accepted** honesty (PR1a). Dual DoD **A/B OPEN** |
| **Inventory** | [ABI_WAVE_STATUS.md](ABI_WAVE_STATUS.md) |
| **Law** | Dual MIT OR Apache-2.0 knano TCB · **G-AC-1** · Soft ≠ product |
| **Design** | [USERSPACE_LINUX_DRIVER_HOST.md](USERSPACE_LINUX_DRIVER_HOST.md) |
| **Companions** | [UDX_LINUX_PORTER.md](UDX_LINUX_PORTER.md) · [DDI_SOFT.md](DDI_SOFT.md) · [LAPTOP_LINUX_DRIVER_HOST.md](LAPTOP_LINUX_DRIVER_HOST.md) · [LINUX_MODULE_PATH.md](LINUX_MODULE_PATH.md) · [LINUX_ABI_HYBRID.md](LINUX_ABI_HYBRID.md) |
| **Bar3** | [STEAM_BAR3_STATUS.md](STEAM_BAR3_STATUS.md) only — do not climb while Dual DoD **B** is OPEN |

## One-sentence strategy

**GreenJade is a small dual-license microkernel TCB that hosts Linux-shaped apps and drivers in userspace over hot+cold ABI / DDI·UDX — not a second Linux kernel, not in-kernel class drivers, and not a knano rewrite of every PCI class driver.**

## Product path

| Rule | Meaning |
|------|---------|
| **Product drivers** | Linux-shaped **userspace** over hot+cold ABI / doors / **DDI·UDX**. Stop telling porters to rewrite class drivers in-tree. |
| **G-AC-1** | No Linux **`.ko` runs in the GJ kernel** as product. Soft module path is leftover — [LINUX_MODULE_PATH.md](LINUX_MODULE_PATH.md). |
| **GPL split** | User-installable **GPL userspace ELF** on **their machine** is **in policy**. GPL **source** stays out of knano TCB. |
| **Adapter** | knano-written `linux/*.h` wrapping `udx_*`. Not a load-time header generator. Not `insmod`. |
| **T0 net** | **virtio-net** on QEMU. |
| **Laptop 8168** | In-tree `rtl8168_udx` ChipCmd hop is **retired**. The kernel NIC slot stays tagged `rtl8168_udx` and runs userspace `r8169_udx` loaded from the ESP, so `greenjade.elf` carries no GPL binary and builds from a fresh clone. `GJ_R8169_EMBED=1` is the bring-up override. Dual DoD **B OPEN**. |
| **Laptop USB** | `xhci_udx` (not retired). Dual DoD **A OPEN**. Operator named **GJ-PERSIST/logs** (2026-12-03): `USBCMD.RS=1` is allowed for that write. A log file is not close. |
| **Freestanding class** | NIC **SKIP** (`GJ_RTL8168_PROBE=0`). USB MSC **opt-in** (`GJ_XHCI_MSC_PROBE=1`) links abandoned `xhci_msc.c` for the persist-log write only. Not Dual DoD close. |
| **Doors** | `GJ_SYS_DDI` **= 483** (not Linux 103/`klogctl`). `mmap` NR **9** is heap/file, not BAR (BAR = DDI **MAP_BAR**). |

```text
  PRODUCT                              NOT PRODUCT
  ────────────────────────────────     ────────────────────────────────
  Hot+cold Linux ABI (apps)            Linux .ko init/exec in the GJ kernel
  Userspace driver ELF (GPL OK on      GPL source in knano TCB
    the user's machine)                In-tree 8168 ChipCmd rewrite
  Adapter linux/*.h → udx_*            insmod / finit_module as product
  virtio-net T0                        Dual DoD close from lamps
  xhci_udx Dual DoD A residual         USBCMD.RS=1 except named GJ-PERSIST/logs
```

## Engineering order (do not invert)

1. Linux ABI Option C (hot + cold) so real Linux apps (OpenSSH-portable, dash) can session.  
2. DDI·UDX userspace hosts. **Do not** staff a new in-tree 8168 class driver.  
3. **Dual DoD B:** host **interactive** `ssh -t 10.200.125.50` via Linux-ABI OpenSSH. Banner / PK_OK / SUCCESS / `true` ≠ close. Abandoned `sshd_gj` is not linked.  
4. **Dual DoD A:** host USB path on `xhci_udx`. RS may be set only for the named GJ-PERSIST/logs write.  
5. Live dash, GPU, Steam, bar3 — **later**. Do not climb rungs 6–8 while Dual DoD **B** is OPEN.

## Disposition

| Code | Role | Product? |
|------|------|----------|
| `user/udx/` | Dual-license shim (`libudx.a`) | Shim only — not a class driver |
| `user/drivers/rtl8168_udx` | Retired ChipCmd hop | **No** — Dual DoD B stays OPEN |
| `user/drivers/r8169_host` → `build/user/drivers/r8169_udx` | Laptop NIC ELF (spawn tag `rtl8168_udx`; loaded from the ESP) | Userspace host; Dual DoD B OPEN |
| `user/drivers/xhci_udx` | Dual DoD A residual | **OPEN** until host USB path |
| `user/drivers/ddi_host_gj` | Inventory | Must **not** become 8168 BAR writer |
| `abandoned/kernel/drv/rtl8168.c` | Freestanding SKIP | **No** |
| `abandoned/kernel/drv/xhci_msc.c` | Linked only for named GJ-PERSIST/logs | **No** — not Dual DoD A |
| Collect/stage `linux-drivers/*.ko` | Leftover inventory | **No** — not spawn path; **G-AC-1** |

Fly stamp is `GJ_IMAGE_VERSION`. Do not invent next N. **0.2.0** reserved.

*G-AC-1 · Soft ≠ product · Dual DoD A/B OPEN.*
