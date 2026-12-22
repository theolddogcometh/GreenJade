# Userspace

| Path | Status |
|------|--------|
| `libgj/` | Freestanding syscall stubs — `make userland` |
| `libgj-so/` · `libgj-gnu/` | Shared / GNU-shaped helpers |
| `libcgj/` | Clean-room glibc-shaped `libc.so.6` (continuum soft graph) |
| `init/` | First process → `build/user/init.elf` |
| `ld-gj/` | Dynamic linker |
| `shell/` · `vfsd/` · `session/` · `netstackd/` · `storaged/` | Product servers / leftover smoke (`netstackd` is `:7777`, not Dual DoD B) |
| `openssh/` | GJ glue for product SSH (OpenSSH 10.5 + OpenSSL 3.5). Vendor is `third_party/bsd/openssh/`. Dual DoD B **OPEN**. |
| `dash/` | GJ glue for product `/bin/sh`. Vendor is `third_party/bsd/dash/`. |
| `personality/` | Linux personality soft surface (ABI-first) |
| `protonrt-server/` | Ring-3 door server (linked into kernel smoke map) |
| `udx/` | **UDX** Linux-porter runtime — `make udx` → `build/libudx.a` |
| `udx/examples/` | Skeleton PCI driver — `make udx-example` → `./build/udx_skeleton` |
| `drivers/ddi_host_gj/` | Soft DDI host (`GJ_SYS_DDI` 103) for UDX bind residual |
| `drivers/rtl8168_udx/` | Retired ChipCmd hop. The spawn tag still names this slot; the live ELF is ESP-loaded `r8169_udx`. Dual DoD **B OPEN** |
| `drivers/r8169_host/` | Userspace r8169 glue. `make` builds `build/user/drivers/r8169_udx` for the ESP; `GJ_R8169_EMBED=1` is the bring-up override that links it into `greenjade.elf` |
| `drivers/xhci_udx/` | Dual DoD **A** product residual USB host **`8086:a12f`** (OPEN; Soft≠product) |
| `vulkan_icd/` · `hda_client/` · `scsi_mid/` | ICD / audio / SCSI mid soft paths |

## ABI-first driver story

Product progress is **Linux-shaped ABI + DDI/UDX hosts**, not in-kernel freestanding class-driver thrash:

1. **UDX** — clean-room Linux-shaped `probe` / `irq` / `dma` / `mmio` / `quiesce` ([udx/README.md](udx/README.md)).
2. **DDI soft** — `GJ_SYS_DDI` scan/open/map; soft ≠ product caps ([docs/DDI_SOFT.md](../docs/DDI_SOFT.md)).
3. **Dual DoD B** — ESP-loaded `r8169_udx` → kernel `net_tcp` → **OpenSSH** :22 — **OPEN** until host **interactive SSH login** (PTY). L3 ARP/ping proven. Banner / PK_OK / SUCCESS / remote echo ≠ login. `sshd_gj` is abandoned.
4. **Dual DoD A** — `xhci_udx` product residual — **OPEN** (scratchpad ≠ close). `USBCMD.RS=1` is allowed only for the named GJ-PERSIST/logs write. Freestanding MSC is that persist-log exception, not Dual DoD A.
5. **Host Linux modules** — lab soft load only; **G-AC-1** no `.ko` product AC ([docs/LINUX_MODULE_PATH.md](../docs/LINUX_MODULE_PATH.md)).
6. **T0 product NIC (QEMU)** remains **virtio-net**. Laptop wire is already **UDX**.

**Best combo for porters:** Linux-shaped probe/irq/dma/mmio + DDI `quiesce` + caps hidden + host inject for bring-up.

See [docs/UDX_LINUX_PORTER.md](../docs/UDX_LINUX_PORTER.md), [docs/ABI_FIRST_PIVOT.md](../docs/ABI_FIRST_PIVOT.md), [docs/TODO.md](../docs/TODO.md). Support: [Patreon — TheOldDog](https://www.patreon.com/cw/TheOldDog).
