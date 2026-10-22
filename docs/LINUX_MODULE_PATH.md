# GreenJade — Linux module path (abandoned leftover)

| Field | Value |
|-------|--------|
| **Status** | **Abandoned leftover** (not linked). Not product. Dual DoD **A/B OPEN** |
| **Law** | Dual MIT OR Apache-2.0 knano TCB · **G-AC-1** · Soft ≠ product |
| **Product path** | [ABI_FIRST_PIVOT.md](ABI_FIRST_PIVOT.md) · [UDX_LINUX_PORTER.md](UDX_LINUX_PORTER.md) · [USERSPACE_LINUX_DRIVER_HOST.md](USERSPACE_LINUX_DRIVER_HOST.md) |
| **Runbook** | [LAPTOP_LINUX_DRIVER_HOST.md](LAPTOP_LINUX_DRIVER_HOST.md) |

## One-sentence

**Collect/stage of host `.ko` is leftover inventory. It is not the product driver path, not `insmod`, and not Dual DoD close.**

## What this doc is not

| Claim | Verdict |
|-------|---------|
| Product drivers | **No** — product = Linux-shaped **userspace** over hot+cold ABI / **DDI·UDX** |
| Adapter | **No** — adapter is knano-written `linux/*.h` wrapping `udx_*`. Not a load-time header generator. Not this ksym path. |
| `insmod` / `finit_module` as product | **No** |
| GPL **source** in knano | **Forbidden** |
| GPL **`.ko` in the GJ kernel** | **G-AC-1 forbidden** |
| User-installable GPL **userspace ELF** on **their machine** | **In policy** — that is the UDX host path, not this leftover |
| Dual DoD A/B close | **OPEN** — leftover lamps ≠ USB path ≠ `ssh -t 10.200.125.50` |

Do **not** resume ksym / `r8169.ko` / `usb_storage.ko` as product work. Do **not** extend `load_soft_media_r8169` into a persist ELF loader. Product spawn (later) is ESP `EFI/GREENJADE/drivers/` ET_EXEC/ET_DYN only — never `linux-drivers/`, never ET_REL, never `.ko` magic.

## Leftover inventory (eng only)

`make collect-linux-drivers` and `make hwtest-img` may still copy host `.ko` + firmware under **`GJ-PERSIST/linux-drivers/`** (and ESP `\linux-drivers\` for the abandoned UEFI `.ko` LoadFile). That is **oracle / leftover media**, not G-AC-1 waiver, not spawn.

Freestanding in-kernel class (`rtl8168.c` / `xhci_msc.c`) stays **SKIP**. `rtl8168_udx` is **retired as product NIC hop** (do not launch; do not deepen ChipCmd). T0 net is **virtio-net**. `xhci_udx` Dual DoD **A** stays RS-off unless the operator names `USBCMD.RS=1`.

Fly stamp is `GJ_IMAGE_VERSION`. Do not invent next N. **0.2.0** reserved.

*G-AC-1 · Soft ≠ product · Dual DoD A/B OPEN. Module path = leftover, not product.*
