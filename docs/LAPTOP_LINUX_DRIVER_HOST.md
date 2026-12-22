# GreenJade — Laptop Linux-shaped driver host (G752VT)

| Field | Value |
|-------|--------|
| **Status** | Operator runbook. Dual DoD **A/B OPEN**. Soft ≠ product |
| **DUT** | ASUS ROG **G752VT** · lab **10.200.125.50** · `:22` |
| **Law** | Dual MIT OR Apache-2.0 knano TCB · **G-AC-1** |
| **Stamp** | Panel `STATUS (static) v${GJ_IMAGE_VERSION}` after flash. Do not invent next N. **0.2.0** reserved |
| **Companions** | [ABI_FIRST_PIVOT.md](ABI_FIRST_PIVOT.md) · [UDX_LINUX_PORTER.md](UDX_LINUX_PORTER.md) · [DDI_SOFT.md](DDI_SOFT.md) · [LINUX_MODULE_PATH.md](LINUX_MODULE_PATH.md) · [USERSPACE_LINUX_DRIVER_HOST.md](USERSPACE_LINUX_DRIVER_HOST.md) · [G752VT_LINUX_HWTEST.md](G752VT_LINUX_HWTEST.md) |

## One-sentence goal

**Run GreenJade on the G752VT with Linux-shaped userspace drivers over hot+cold ABI / DDI·UDX — not in-tree class rewrites, not `.ko` in the kernel, not Dual DoD close from lamps.**

## Product path (read first)

| Rule | Meaning |
|------|---------|
| **Product** | Linux-shaped **userspace** over hot+cold ABI / **DDI·UDX**. Stop rewriting class drivers in knano. |
| **GPL** | User-installable **GPL userspace ELF** on **their machine** = in policy. GPL **source** stays out of knano TCB. GPL **`.ko` in the GJ kernel** = **G-AC-1** forbidden. |
| **Adapter** | knano-written `linux/*.h` wrapping `udx_*`. Not a load-time header generator. Not `insmod`. |
| **`GJ_SYS_DDI`** | **483** (not Linux 103/`klogctl`). **`mmap` 9** = heap/file. BAR = DDI **MAP_BAR**. |
| **NIC hop** | In-tree `user/drivers/rtl8168_udx` ChipCmd hop is **retired**. Laptop wire uses userspace `r8169_udx` (spawn tag `rtl8168_udx`), loaded from the ESP (`EFI/GREENJADE/drivers/r8169_udx`). `GJ_R8169_EMBED=1` is the bring-up override. OVMF load is proven; the G752 load is not yet flown. Dual DoD **B OPEN**. T0 = **virtio-net**. `ddi_host` must not write 8168 BAR. |
| **USB hop** | `xhci_udx` **not** retired. Dual DoD **A OPEN**. Operator named **GJ-PERSIST/logs** (2026-12-03): `USBCMD.RS=1` is allowed only for that write; a log file is not Dual DoD A close. |
| **Freestanding** | NIC **SKIP** (`GJ_RTL8168_PROBE=0`). USB MSC **opt-in** (`GJ_XHCI_MSC_PROBE=1`) links `abandoned/kernel/drv/xhci_msc.c` for the named `GJ-PERSIST/logs` write only. Not Dual DoD close. |

## G752VT silicon

| Device | PCI ID | Product stance |
|--------|--------|----------------|
| Wired NIC | **`10ec:8168`** | Userspace `r8169_udx` ELF (spawn tag `rtl8168_udx`; loaded from the ESP). Retired in-tree `rtl8168_udx` ChipCmd hop does not run. |
| USB xHCI | **`8086:a12f`** (`00:14.0`) | `xhci_udx` residual. `USBCMD.RS=1` allowed only for named `GJ-PERSIST/logs` write. USB 3.0 ports only. |
| IOMMU | VT-d translated under Linux | Product DMA is windows, not identity-forever. |
| Serial | No DB9 | Panel + stick logs. |

Linux inventory stick (`make linux-hwtest-img`) is a **topology oracle** only — not GJ product.

## Dual DoD (OPEN)

| # | Close when | Not close |
|---|------------|-----------|
| **A** | Host USB path on `xhci_udx` | Scratchpad / RS-off / soft BOT. |
| **B** | Host **interactive** `ssh -t 10.200.125.50` | Banner / ARP / ping / PK_OK / SUCCESS / `true` / retired `rtl8168_udx`. |

Soft DDI bind lamps ≠ TX/RX ≠ login ≠ USB path. Historical SUCCESS on abandoned `sshd_gj` is not this stamp.

## Operator media (human flash)

```sh
make
make drivers-udx dash
make hwtest-img
./scripts/gj-image-version.sh --report
```

Pack proof is **extracted** media, not `build/esp`. Flash is a **human** step (`sudo ./scripts/install-hwtest-usb.sh /dev/sdX` in a real shell). Agents must not `dd` to `/dev/sd*`.

| Stick | Make | Use |
|-------|------|-----|
| GreenJade | `make hwtest-img` | GJ boot + ESP `EFI/GREENJADE/drivers/` (UDX ELFs). Persist `linux-drivers/*.ko` is leftover inventory, **not** spawn. |
| Linux inventory | `make linux-hwtest-img` | PCI/USB/IOMMU map only |

After flash: confirm **STATUS (static) v${GJ_IMAGE_VERSION}**. Do not invent next N.

*G-AC-1 · Soft ≠ product · Dual DoD A/B OPEN. Never USBCMD.RS=1 unless named.*
