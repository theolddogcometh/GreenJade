# Linux-shaped userspace drivers over hot+cold ABI / doors / DDI·UDX

| Field | Value |
|-------|--------|
| **Document** | Userspace Linux-shaped driver host (UDI) design |
| **Author** | GreenJade architecture (operator lock 2026-09-15; answers 2026-09-16) |
| **Date** | 2026-09-16 |
| **Status** | Draft (rev 5 — operator lock 2026-09-16: knano `linux/*.h` adapter) |
| **Law** | Dual **MIT OR Apache-2.0** knano TCB · **G-AC-1** · Soft ≠ product |
| **Stamp** | Do **not** invent `GJ_IMAGE_VERSION` / **0.2.0**. Do **not** flash. `USBCMD.RS=1` is allowed only for the named `GJ-PERSIST/logs` write (operator 2026-12-03). |
| **Dual DoD** | **A OPEN** until host USB path on `xhci_udx`. **B OPEN** until host **interactive SSH login** (`ssh -t 10.200.125.50`). Lamps / ARP / ping / banner / PK_OK / SUCCESS ≠ close. |

---

## Overview

GreenJade wins as a small dual-license microkernel TCB that **hosts Linux apps and Linux-shaped drivers in userspace**, not as a second Linux kernel and not as a clean-room rewrite of every PCI class driver. Operator lock (this conversation, 2026-09-15): **end users install Linux apps and Linux-shaped drivers** over the live hot+cold Linux ABI plus native doors **DDI·UDX**. User-installable **GPL userspace** driver ELFs on **their machine** are **in policy**. User-installable GPL **`.ko` in the GreenJade kernel** remains **forbidden (G-AC-1)**. No GPL **source** enters the knano TCB (`kernel/`, `user/`, `scripts/`, `abandoned/`, `third_party/` product).

Today’s tree still does the opposite of that lock in two places. First, in-tree `user/drivers/rtl8168_udx/rtl8168_udx.c` (**10508** lines of ChipCmd / FOVW / TNPDS / Own thrash) is a clean-room 8168 class driver, not a host for Linux `r8169`. Second, `docs/UDX_LINUX_PORTER.md`, `docs/ABI_FIRST_PIVOT.md`, and `AGENTS.md` still say “rewrite class drivers in-tree” and blanket “no GPL,” which **contradicts the operator**.

This design splits the knano **shim** (dual MIT/Apache) from the **user-disk GPL userspace binary**. It does **not** claim that `pci_iomap` aliases or a thin `udx_netdev` will run unmodified `r8169.c`.

**Operator 2026-09-16 (updated 2026-12-21):** in-tree `user/drivers/rtl8168_udx` (the 10k-line ChipCmd hop) is **retired as the product NIC hop**. Live laptop bring-up now runs the userspace **`r8169_udx`** ELF (`user/drivers/r8169_host/` + `GJ_R8169_SRC`) under catalog tag `rtl8168_udx` (`GJ_RTL8168_UDX_LAUNCH=1` in `config.h`). The default build loads `r8169_udx` from the ESP (`EFI/GREENJADE/drivers/r8169_udx`) so `greenjade.elf` carries no GPL binary and builds from a fresh clone. `GJ_R8169_EMBED=1` restores the kernel incbin as a bring-up override. OVMF load is proven; the G752 load is not yet flown. Dual DoD **B stays OPEN**. T0 net is **virtio-net**. `xhci_udx` is **not** retired (Dual DoD A; `USBCMD.RS=1` allowed only for the named `GJ-PERSIST/logs` write). `ddi_host` inventory must **not** become the 8168 BAR writer.

ESP runtime loading of `r8169_udx` is in the default build. Remaining work keeps class-owner exclusive OPEN (`xhci_udx` owns `8086:a12f`; userspace `r8169_udx` takes `10ec:8168`), adds crash Phase-A, and keeps the dual-license adapter **`user/udx/include/linux/*.h`** wrapping `udx_*` / DDI (KD-11) — not a daemon, not load-time codegen. Dual DoD A/B stay **OPEN**.

---

## Background & Motivation

### Current state (verified in tree)

| Layer | Live fact | Evidence |
|-------|-----------|----------|
| Native doors | LINUX-persona UDX hosts use **always-native** NRs **480–486** (NET / PLATFORM / NOTIFY / DDI / YIELD / EXIT / DEBUG_LOG). LINUX 96/98/99/103 stay `gettimeofday` / `getrusage` / `sysinfo` / `klogctl`. | `kernel/include/gj/syscall.h:48–59,196–205`; `kernel/syscall/dispatch.c:933–983` |
| DDI | `GJ_SYS_DDI = **483**`. SCAN/GET live CF8. OPEN = **soft handle**, not CNode; **not exclusive** (`not_sole_owner=1`). MAP_BAR = **real UC user PTEs** via `vmm_map_user_device`. IRQ_BIND = badge note on **global** MSI-X Notification. DMA_NOTE/BUF = identity PA, no VT-d window cap. CLOSE **does not** unmap PTEs. `gj_cap_ddi_*_product_ready()` **always 0**. | `user/libgj/include/gj/syscalls.h:177`; `kernel/include/gj/cap.h:133–149,181–183,388–413`; `kernel/drv/ddi_door.c:154–171,2514–2516,4615–4623,4940–5013` |
| MAP_BAR Command | Kernel **does** live-CF8 OR Command **0x04 MSE\|BME** for `10ec:8168` on MAP_BAR. Never Command on `8086:a12f` (RS-off). | `kernel/drv/ddi_door.c:163,4596–4600` |
| Stale DDI=103 | Comments, **greppable** `gj_sys_ddi=103`, and **compile-time** `if (GJ_SYS_DDI == 103u)` (always false since the private-band move). Live dispatch is `case GJ_SYS_DDI` at `native.c:3469` using the **483** define. Same stale string in docs and UDX hosts. | `kernel/syscall/native.c:151,898–920,3469,1539+`; `docs/DDI_SOFT.md:123`; `docs/LAPTOP_LINUX_DRIVER_HOST.md:5` |
| UDX porter | Linux-**shaped** `udx_*` (PCI + MMIO + IRQ table + identity-DMA + workqueue). **Not** Linux `pci.h` / netdev / NAPI / USB. Unmodified `r8169.c` **will not compile** against `libudx.a`. | `user/udx/`; `docs/UDX_LINUX_PORTER.md:69–89` |
| DMA window | `udx_host_soft_dma_window_request` **always** `u8Ok=0`, `u32WinId=0xffffffff`. Residual hosts call `udx_dma_iommu_grant`. FORCE32 identity **`[0, 1 GiB)`**. **No** `GJ_CAP_*` DMA-window ordinal (`cap.h:181–183`). | `user/udx/src/host.c:1903–1958`; `user/udx/src/dma.c:2648–2688`; `kernel/include/gj/dma_buf.h:116`; `kernel/mm/dma_buf.c:884–900` |
| IRQ | Hard MSI-X → `notify_pulse` **bit 0** (`GJ_MSIX_BADGE_SOFT`) on **global** Notification → `GJ_SYS_NOTIFY_WAIT` **482** → `udx_irq_dispatch` (`core.c:1573`). `udx_request_irq` fills a **process table**; it does **not** program MSI-X. `pci_msix_program_first` ORs Command **0x6** on **each** scanned MSI-X device (xHCI BME risk). | `kernel/include/gj/irq_msix.h:9–34,100,131`; `user/udx/src/irq.c:5–43,69–78`; `user/udx/src/core.c:1398–1407,1573`; `kernel/drv/pci_msix.c:2205–2274` |
| mmap | LINUX NR **9** is hot **anon / vfs_ram file / io_uring**. **Not** BAR map. BAR map is `DDI_OP_MAP_BAR`. `linux_abi.h:271` comment is **wrong**. `ioctl` NR 16 is **COLD** TTY/devctl, not VFIO. | `kernel/syscall/linux_hot.c:5554–5604`; `kernel/include/gj/linux_abi.h:271`; `kernel/include/gj/ddi_door.h:111–128` |
| Load path | Spawn is **weak kernel embed** (`gj_*_elf_blob` via `spawn_host_blob_get`). Catalog `szElfPath` (`/usr/lib/udx/rtl8168_udx`, `/bin/xhci_udx`, `/bin/ddi_host_gj`) is residual, **not** packed basenames. `dlopen` fail-closed. | `kernel/proc/spawn.c:62–77,276–293,1007–1039`; `user/libcgj/src/dlfcn.c:32–38` |
| VFS door | `GJ_VFS_OP_OPEN` **12** / `READFD` **14** are **vfs_ram** name/fd ops, **not** a GPT p2 / ext4 / FAT reader. `kernel/fs/` has no persist filesystem. | `kernel/include/gj/vfs_door.h:89–98` |
| Persist image | `make-hwtest-img.sh` default persist is **ext4** p2 (`GJ_HWTEST_PERSIST_FS=ext4`; FAT32 emergency). Dual-lands UDX hosts onto ESP `EFI/GREENJADE/drivers/` **and** `GJ-PERSIST/drivers/`. Also stages **GPL `.ko`** under `linux-drivers/`. | `scripts/make-hwtest-img.sh:60,80–81,133–140`; `scripts/stage-udx-drivers.sh:6–14` |
| UEFI media | After `ExitBootServices`, SimpleFS is gone. The only in-tree media loader is `load_soft_media_r8169()` — `LoadFile` of **`\linux-drivers\modules\r8169.ko`** (G-AC-1 leftover), not `EFI/GREENJADE/drivers/*.elf`. | `kernel/boot/uefi_stub.c:1791–1822,2338` |
| Net door | Ops **28–31** on `GJ_SYS_NET 480`. `g_fUdxReady` is **process-global** (`net_door.c:470`). Any NR-480 caller can arm/inject. Kernel does **not** write 8168 **class** registers; residual `rtl8168_udx` injects at `7810`. | `kernel/include/gj/net_door.h:225–247`; `kernel/net/net_door.c:470,1920–1928,2933–3044`; `user/drivers/rtl8168_udx/rtl8168_udx.c:7810,10411` |
| Personality | Catalog UDX plants **`GJ_SPAWN_HOST_PERSONA_LINUX=1`**. Private band stays native without flipping the PCB. | `kernel/include/gj/spawn.h:110–113`; `kernel/proc/spawn.c:278–290,931` |
| keep_live | `process_keep_live_refuse_kill` **refuses external kill** of catalog UDX hosts. Discriminator today is **`strstr` name** (`process_name_is_product_udx`, `process.c:2093–2108`), not spawn source. Self-exit still deaths. | `kernel/proc/process.c:37–52,2093–2191` |
| Unmap | `vmm_unmap_page` / `vmm_munmap` walk **active CR3** (`vmm.h:201,233`). `vmm_map_user_device` says caller unmaps via `vmm_unmap_page` / process teardown (`vmm.h:300–301`). **No** process-aware user-device unmap helper. H3 death: thr_exit → CR3 pub 0 → `as_destroy` (`process.c:12–15`). AS destroy drops PTEs; it does **not** stop bus-master or IOMMU. | `kernel/include/gj/vmm.h:198–233,281–305`; `kernel/proc/process.c:12–15,81–86` |
| ELF types | `elf_load` is ET_EXEC / ET_DYN (+ PT_INTERP/`ld-gj`). Freestanding hosts use `user/init/user.ld` **ENTRY `_start` at `0x4000000`**. | `kernel/proc/elf_load.c:5,40–45,82–83`; `user/init/user.ld:9–13` |
| Caps | `GJ_CAP_FRAME` / `IRQ` / `NOTIFICATION` exist. DMA window has **no** enum ordinal. | `kernel/include/gj/cap.h:133–149,181–183` |
| Firmware | `rtl_nic` firmware is packed under `GJ-PERSIST/linux-drivers/firmware/` (module-path leftover). UDX has **no** `udx_request_firmware`. | `scripts/make-hwtest-img.sh` linux-drivers stage; no symbol in `user/udx/` |

### Pain points

1. **In-tree 8168 rabbit hole.** 10508-line class driver. VFIO `product program PASS` / `linkok=1` ≠ inject ≠ ARP ≠ Dual DoD B. Deepening ChipCmd does not host Linux `r8169`.
2. **Porter is not Linux.** Missing netdev/NAPI/SKB, USB URB/HCD, `pci_alloc_irq_vectors` / MSI-X, `dma_map_sg`, `pci_iomap`, phylib/MDIO, firmware, ethtool. DMA window request is a hard not-granted stub. IRQ bind is a table, not a Notification mint.
3. **Load is an embed, not an install.** No ext4/FAT reader. vfs_door is vfs_ram. UEFI LoadFile is `r8169.ko`. Users cannot drop an ELF on persist and have GJ spawn it.
4. **Docs lie about GPL and DDI NR.** Blanket “no GPL” fights the operator. Stale `GJ_SYS_DDI=103` is comments **and** dead compile-time arms **and** glass greps — not a typo to mechanical-replace.
5. **Caps and death are lamps.** `product_ready()` always 0. CLOSE forgets a slot. `keep_live` blocks external kill. `revoke.c:41` is honesty that UDX death revoke is OPEN, not a hook.
6. **Net inject is global.** `g_fUdxReady` is not a CNode right. A second process on NR 480 can arm the wire.

### Why now

Operator 2026-09-15: **stop rewriting Linux hardware drivers in-tree**. Host Linux-shaped drivers in userspace. Operator 2026-09-16: **retire `rtl8168_udx` as the product NIC hop now** (do not launch; do not deepen ChipCmd). Dual DoD A/B stay OPEN. T0 net is **virtio-net**. Laptop 8168 BAR is **unprogrammed** until a user-disk NIC ELF exists.

**This revision’s implementable slice** is M-shim (spawn skip of `rtl8168_udx`, exclusive OPEN for xhci, Phase-A, netdev wrap). It is **not** “Linux `r8169` runs” and **not** “in-tree 8168 still owns the wire.”

---

## Goals & Non-Goals

### Milestones (do not collapse)

| Milestone | Meaning | Closes Dual DoD? |
|-----------|---------|------------------|
| **M-shim** (this cycle) | Dual-license `libudx` netdev wrap of ops 28–31; skeleton stops calling `udx_dma_iommu_grant` (**prototype stays in `dma.h`**); **class-owner** exclusive OPEN (`xhci_udx` owns a12f; **8168 class slot vacant**); CLOSE/death Phase-A; **do not launch `rtl8168_udx`**; T0 virtio-net | **No** |
| **M-load** (after M-shim P0s) | UEFI SimpleFS snapshot of ESP `EFI/GREENJADE/drivers/` into a **boot_info table of 3** (not the `.ko` soft-media slot); spawn may load packed dual-license hosts; prove `ddi_host` **inventory without stealing 8168 class OPEN**; embed fallback; still **no** in-tree 8168 class launch | **No** |
| **User glue** (knano `linux/*.h` SDK) | See KD-11. knano **writes** `user/udx/include/linux/*.h` wrapping `udx_*` / DDI. That **is** the adapter, shipped as SDK. User’s Linux driver `.c` builds against those headers into a GJ static ELF on **their disk**. Not “headers only on their disk.” Load = spawn of that ELF. | **No** until host evidence |
| **Dual DoD B** | Host `ssh -t 10.200.125.50` interactive login via Linux-ABI OpenSSH | Close **B** only with that evidence |
| **Dual DoD A** | Host USB path on `xhci_udx` | Close **A** only with that evidence; RS-off until named |

### Goals

1. **Policy:** GPL **userspace ELF** on the user’s disk is in policy. GPL **source** stays out of knano. GPL **`.ko` in the GJ kernel** is forbidden (G-AC-1).
2. **M-shim NIC cut:** netdev wrap + **stop launching `rtl8168_udx`**. **Not** “Linux `r8169` runs.” **Not** “in-tree 8168 still programs BAR.” Named UDX aliases are shim growth, not an SDK that compiles `r8169.c`.
3. **Who starts which ELF (plain language).** For PCI `10ec:8168`, v1 answer is the **boot catalog** in `spawn.c` (plus DDI SCAN to see the device exists). **No new userspace “devmgr” process.** Catalog default: **do not start** `rtl8168_udx`. Later a user-disk ELF can be started the same way (catalog / ESP basename) — still not a Solaris daemon. `.udi` parser stays later/blocked.
4. **Crash isolation before untrusted ELF.** Phase-A (mask IRQ, Command `~BME` on 8168 only, unmap UC PTEs, `iommu_window_revoke`) on CLOSE and `process_death`. Userspace `pfnQuiesce` is untrusted.
5. **One class-driver BAR writer per BDF.** `xhci_udx` owns `8086:a12f`. **`10ec:8168` class slot is vacant** (retired hop; `ddi_host` must not fill it). Never two **class** hosts on one BDF. Never `ddi_host` as 8168 ChipCmd writer.
6. **Honesty.** Dual DoD A/B remain OPEN. No stamp invent. No flash. No `USBCMD.RS=1`. Soft lamps ≠ product close.

### Non-goals

| Non-goal | Why |
|----------|-----|
| GPL **source** in `kernel/` `user/` `scripts/` `abandoned/` `third_party/` product | Vendor-license folder law; `make license` FAIL |
| Linux **`.ko` in the GreenJade kernel** | **G-AC-1** |
| Ext4 (or any persist FS) in the kernel TCB | Closed: no |
| `GJ_VFS_OP_OPEN`/`READFD` as a disk path | Those are vfs_ram ops 12/14 |
| Extending `load_soft_media_r8169` to “load whatever is on persist” | That helper LoadFiles **`r8169.ko`** |
| Compiling unmodified `r8169.c` against today’s `libudx.a` (no `linux/*.h`) | Different API names; adapter is knano `user/udx/include/linux/*.h` wrapping `udx_*`/DDI, **compile-time**. Still not “unmodified Linux `.ko` runs.” |
| Claiming PR-alias surface is an SDK for `r8169` | Three aliases ≠ phylib/NAPI/firmware/module_init |
| Script that generates `linux/*.h` when a user tries to **load** a Linux kernel driver | Headers are **compile-time**. Load is not codegen. |
| `insmod` / load of `.ko` into the GJ kernel as this design’s “load” | **G-AC-1**. Load = spawn of a **userspace ELF** built against the shipped headers |
| Treating make-time map check / `gj-driver-cc` as `insmod` | Optional **later**; compile/link helper, not module load |
| Another in-tree 8168 class driver (`ChipCmd`/`FOVW`/`TNPDS` deepen) | Operator stop |
| Editing / deepening `rtl8168_udx.c` (ChipCmd/FOVW/TNPDS) | **Retired as product NIC hop** (2026-09-16). Do not launch. Do not delete 10k lines in this doc drop (later PR). |
| Launching `rtl8168_udx` as Dual DoD B class owner | Operator retire. Default catalog skip. Residual only if `GJ_RTL8168_UDX_LAUNCH=1` (named experiment). |
| `ddi_host` becoming the 8168 BAR / ChipCmd writer | Inventory only; never class owner of 8168 |
| Recasting `linux_cold_net.c` as the NIC driver | Socket cold bridge to `net_tcp`/`net_lo` |
| `/dev/vfio` or a vfio-user clone as product | GJ already has DDI doors |
| `dlopen` plugins | `dlfcn.c` fail-closed; static ELF per device |
| Host-glibc `cc r8169.c -ludx` as a GJ driver | Wrong entry, interp, PT_LOAD band |
| `udx_request_firmware` / phylib in M-shim | Adapter spec / later; firmware already packed for abandoned module path |
| Calling `pci_msix_program_first` / `pci_msix_enable_first` from UDX | All-device BME + MSI-X; xHCI RS-off risk |
| Closing Dual DoD A/B from bind lamps, `product program PASS`, ARP, ping, banner, PK_OK | Operator lock |
| Inventing `GJ_IMAGE_VERSION` / shipping **0.2.0** | Reserved |
| Live dash, GPU, Steam, bar3 | Do not climb rungs 6–8 while Dual DoD B is OPEN |
| `USBCMD.RS=1` | Dual DoD A park until the operator names that experiment |
| Flipping `gj_cap_ddi_*_product_ready()` to 1 because an ordinal or PTE appeared | Soft ≠ product |
| Removing `udx_dma_iommu_grant` from `dma.h` while `xhci_udx.c` includes only `udx.h` | Breaks the residual USB hop compile |

---

## Key Decisions

### KD-1 — License split: knano shim vs user-disk GPL ELF (operator 2026-09-15)

| Object | License / policy |
|--------|------------------|
| knano TCB (`kernel/`, `user/` glue including `user/udx/` and `user/drivers/*_udx` **shim/residual**, `scripts/`, `abandoned/`, dual trees) | Dual **MIT OR Apache-2.0** only. `make license` FAIL if vendor `COPYING`/`LICENCE` or `ed25519.c` leaks here. |
| `third_party/<license>/` | Existing vendor (OpenSSL Apache-2.0, OpenSSH/dash BSD, …). **No GPL import.** |
| **User disk (store)** | Operator may **store** a GPL userspace ELF on host-mounted **GJ-PERSIST** (ext4 p2). knano does not ship its source. **GJ spawn does not read persist** (KD-4 / KD-17). |
| **GJ spawn (boot)** | Embed residual, or M-load ram blob from ESP **`EFI/GREENJADE/drivers/`** only. PR10 copies operator ELF **onto ESP**. |
| `.ko` loaded **into the GJ kernel** | **Forbidden (G-AC-1).** Soft module path in `docs/LINUX_MODULE_PATH.md` stays abandoned leftover. Packed `linux-drivers/*.ko` is **not** this design’s load path. |

Rationale: “No GPL” was being read as “never run a GPL driver.” The operator split is **source-in-TCB** vs **binary-on-user-disk**. G-AC-1 is about **in-kernel `.ko`**, not about userspace.

Docs that still say “no GPL” / “clean-room rewrite only” must be revised (PR1a). **Do not** edit `AGENTS.md` unless the operator accepts this turn.

### KD-2 — One LINUX-personality process per device

Spawn plants `GJ_SPAWN_HOST_PERSONA_LINUX=1` (`kernel/include/gj/spawn.h:112–113`). The process uses:

- **Linux hot+cold ABI** for heap, futex, clone, files, sockets (`mmap` 9, `futex`, `clone`, `socket` via `linux_cold_net.c`).
- **Native private band 480–486** for device authority. `gj_syscall_dispatch` forces native on that band **without writing the PCB** (`kernel/syscall/dispatch.c:933–983`).

Do **not** recast the process as NATIVE-only.

### KD-3 — BAR map is DDI MAP_BAR, not `mmap` NR 9

`gj_linux_hot_mmap` is anon / io_uring / vfs_ram file (`kernel/syscall/linux_hot.c:5554–5604`). Device UC map is `DDI_OP_MAP_BAR` → `vmm_map_user_device` (`kernel/drv/ddi_door.c:4615–4623`). Fix `kernel/include/gj/linux_abi.h:271` in PR1b.

There is **no `/dev/vfio`**. `ioctl` NR 16 is COLD TTY/devctl (`linux_dispatch.c` `set_cold`).

### KD-4 — M-shim does not load untrusted persist ELFs; M-load uses ESP SimpleFS snapshot, never vfs_door-as-ext4

Today `spawn_host_blob_get` resolves weak embeds (`kernel/proc/spawn.c:1007–1039`). Catalog `szElfPath` is not a packed basename.

**Closed (was OQ3):** Do **not** put ext4 in the TCB. Do **not** treat `GJ_VFS_OP_OPEN`/`READFD` as a persist reader (`vfs_door.h:94–98` = vfs_ram ops **12/14**). After ExitBootServices, UEFI SimpleFS is gone unless copied first.

**Chosen bring-up path (M-load):**

1. **Before ExitBootServices**, a **new** UEFI helper (not `load_soft_media_r8169`) SimpleFS-copies `EFI/GREENJADE/drivers/{ddi_host,rtl8168_udx,xhci_udx}` into LoaderData pages.
2. Publish them on a **new tail** of `struct gj_boot_info` (version stays **1**, same non-breaking pattern as `u64SoftMedia*` — `boot_info.h:47–48,150–179`). **Do not** reuse `u64SoftMediaPhys/Bytes` or `GJ_BOOT_F_SOFT_MEDIA` (those are the ESP **`.ko`** leftover). Suggested:
   - `#define GJ_BOOT_F_UDX_HOST_BLOB (1u << 6)`
   - `#define GJ_BOOT_UDX_HOST_N 3u`
   - `struct gj_boot_udx_host_blob { u64 u64Phys; u64 u64Bytes; u8 aName[32]; };`
   - fields after `u64SoftMediaBytes`: `u32 u32UdxHostN;` + `aUdxHost[3]`.
3. `kmain` `pmm_soft_reserve`s the **UDX** spans **separately** from the `.ko` soft-media span.
4. `spawn_host_blob_get` looks up **basename** (`ddi_host`, `rtl8168_udx`, `xhci_udx`), not catalog `szElfPath`. QEMU Multiboot: table **valid-empty** (`u32UdxHostN=0`) → embed fallback (T0).
5. **GJ-PERSIST/drivers/** (ext4 p2) is **operator store** only. Boot-time GJ does not mount it. PR10 copies onto **ESP**.

**Acceptable smaller first step:** pack-time vfs_ram **seed** from the same bytes as today’s embeds (no new FS). Still not vfs_door-as-ext4.

`dlopen` stays fail-closed. Drivers are **static ELFs**.

**M-load is blocked** until class-owner exclusive OPEN + Phase-A (KD-9, KD-14) **and** this boot_info tail is drawn. First M-load proof = packed **`ddi_host` inventory** (does **not** take the 8168 **class-owner** slot). Split: UEFI filler one overnight file, spawn consume the next.

### KD-5 — Retire `rtl8168_udx` as the product NIC hop (operator 2026-09-16)

The in-tree class driver `user/drivers/rtl8168_udx` (**10508** lines) is **retired as Dual DoD B class owner**. Do **not** deepen ChipCmd / FOVW / TNPDS. Do **not** take a call site in that file in shim PRs.

**Honesty (not Dual DoD close):**

| Fact | Meaning |
|------|---------|
| In-tree `user/drivers/rtl8168_udx` ChipCmd hop | **Retired.** Do not launch that binary (`scripts/stage-udx-drivers.sh` skips it when `GJ_RTL8168_UDX_LAUNCH` is unset in env). |
| Live NIC slot (`GJ_RTL8168_UDX_LAUNCH=1` in `config.h`) | Launches userspace **`r8169_udx`** under catalog tag `rtl8168_udx`, loaded from the ESP. `GJ_R8169_EMBED=1` is the bring-up override that incbins it. |
| Dual DoD B | **Stays OPEN** until host interactive SSH login. |
| Do **not** delete the 10k lines in this design-doc edit | Later PR may delete the retired tree. |
| Product NIC path | UDX shim + **user-disk / ESP** ELF (`r8169_udx`, GPL OK on their disk). knano does not staff an in-tree 8168 replacement. |
| `ddi_host` | Inventory. **Must not** become the 8168 BAR writer / class owner. |
| `xhci_udx` | **Not retired.** Dual DoD A residual. `USBCMD.RS=1` allowed only for the named `GJ-PERSIST/logs` write (operator 2026-12-03); a log file is not close. |
| QEMU T0 | **virtio-net** remains product net. Do not arm `ETH_UDX_READY` on 8168. |

M-shim NIC work in knano is dual-license **netdev wrap** in `user/udx/` only (doors 28–31), plus spawn skip.

### KD-6 — DDI NR is 483; product_ready stays 0; do not mechanical-replace 103

Live contract: `GJ_SYS_DDI 483`, ops 1–12 + 16. Dispatch: `native.c:3469` `case GJ_SYS_DDI`.

Stale `=103` is three different things (PR1c):

| Kind | Example | Action |
|------|---------|--------|
| Comment | `native.c:151` `GJ_SYS_DDI (103)` | Docs/honesty; optional comment fix |
| Greppable glass | `gj_sys_ddi=103` (`native.c:1539+`, UDX hosts) | **Leave** as `stale=103` until glass is updated; add **`gj_sys_ddi=483` once** |
| Compile-time | `if (GJ_SYS_DDI == 103u)` (`native.c:904–920`) | **Always false** today; retargeting to 483 **re-enables** residual `u32Ok` arms. Do **not** retarget without a one-line note that this re-enables counters. Prefer leave false. |
| Same for NET | `if (GJ_SYS_NET == 96u)` (`native.c:898,1175`) | Live NET is **480**. Same minefield. Do not retarget in honesty. |

Do not touch `ddi_host_gj.c` / `xhci_udx.c` / `host.c` greps in the honesty PR (wrong writer files).

`product_ready()` stays 0 until Scheme A CNode mint exists. Soft OPEN handle ≠ cap.

### KD-7 — DMA v1 is FORCE32 identity + software grant; no new cap ordinal; residual keeps `iommu_grant`

| Today | M-shim / v1 product honesty |
|-------|------------------------------|
| Residual `.c` calls `udx_dma_iommu_grant` (`dma.c:2648`; `rtl8168_udx.c` / `xhci_udx.c`) | **Keep the `dma.h:433` prototype and `dma.c` export.** `xhci_udx.c` includes **only** `<udx/udx.h>` → `dma.h` (`xhci_udx.c:175`; `udx.h:119`). Removing the prototype does not compile. PR3 = **skeleton call site** + comment on the existing prototype (“residual hosts; not a product mint”). Do **not** edit `rtl8168_udx.c` / `xhci_udx.c`. Do not move the decl to `udx_internal.h` until a cycle that may touch `xhci_udx.c`. |
| `udx_host_soft_dma_window_request` always not-granted | Stays not-granted as a **cap mint**. Geometric FORCE32 `[0,1 GiB)` remains the real cover (`dma_buf.h:116`, `iommu_vtd.c:40–41,101`). |
| No `GJ_CAP_*` DMA-window ordinal (`cap.h:181`) | **v1: do not add an enum value** (packed type-table risk). Window = identity SLPT + per-BDF software grant. `product_ready()` stays 0. |
| Driver-visible alloc/map | `udx_dma_alloc_coherent` / `udx_dma_map_*` fail-closed outside `[0,1GiB)` when FORCE32 |

Later (not M-shim): `devmgr` mints a window cap; driver `.c` only alloc/map.

### KD-8 — IRQ M-shim: badge-per-handle on the global Notification; no all-device MSI-X program

Today: one global Notification, bit 0, `IRQ_MSIX_SOFT_USER_SLOTS` 8 (`irq_msix.h:9–34,100`). `udx_irq_dispatch` at `core.c:1573`. `udx_request_irq` is table-only (`irq.c:5–43`).

**M-shim (PR5):** distinct **badge bit per DDI handle** on the **existing global** note; refuse a second device silently sharing bit 0. `udx_request_irq` stays the threaded table. H1 locks stay 0 (`irq_msix.h:117–128`).

**Deferred:** programming the device MSI-X table. Do **not** call `pci_msix_program_first` / `pci_msix_enable_first` (`pci_msix.c:2205–2274`) — they OR Command **0x6** on **each** scanned MSI-X device (xHCI BME / Dual DoD A). A later PR may program MSI-X **keyed by the OPEN handle’s BDF** and **never** enable MSI-X or BME on `8086:a12f` unless the operator names RS-on.

Hardware remains one-vector class until that later PR. Document the one-device limitation on `udx_pci_alloc_irq_vectors`.

### KD-9 — CLOSE and crash Phase-A; process-aware unmap; keep_live split

There is **no** `vmm_unmap` for a user-device range. `vmm_unmap_page` / `vmm_munmap` use **active CR3** (`vmm.h:201,233`). CLOSE from a DDI syscall only unmaps the right AS if that process’s CR3 is active.

**Specify:**

1. New helper `vmm_unmap_user_device(pProc, va, cb)`: activate **target** CR3 (or walk `pProc` tables), unmap UC BAR pages, restore caller CR3, TLB shootdown. Does not free MMIO PA.
2. **Phase-A order** (kernel, not the dying process), **before** CR3 publish 0 / `as_destroy` (`process.c:12–15`):
   1. Mask MSI-X for that BDF (handle unbind already exists).
   2. PCI Command **`~BME`** for **`10ec:8168` only** (inverse of MAP_BAR MSE|BME). **Never** Command RMW on `8086:a12f` (RS-off). xHCI Phase-A is mask + unmap + software revoke only.
   3. **`iommu_window_revoke(bus, slot, func)`** (`iommu.h:134–135`) for that BDF’s **software** window table. Do **not** punch or shrink the **global** VT-d identity SLPT `[0, 1 GiB)` (`iommu_vtd.c:40–41,101`) — that cover is shared by every FORCE32 device.
   4. `vmm_unmap_user_device` for granted BARs.
3. Hook from **`process_death`**, not only `DDI_OP_CLOSE`. `revoke.c:41` is comment honesty, not the hook.
4. Userspace `pfnQuiesce` is best-effort; **do not trust it**.

**keep_live (`process.c:37–52,2093–2191`):**

Today `process_name_is_product_udx()` is **`strstr`** of `szExecPath` / thread tag for `"rtl8168_udx"`, `"xhci_udx"`, `"ddi_host"`. Packed ESP basenames are those same strings, so an M-load `ddi_host` would still `refuse_kill`.

**Discriminator is spawn source, not name:**

| `u8HostSrc` (PCB/slot, set at spawn) | External kill | Rationale |
|--------------------------------------|---------------|-----------|
| `GJ_HOST_SRC_EMBED` (weak `gj_*_elf_blob`) | May `refuse_kill` (today’s park) | Overnight residual; Dual DoD OPEN |
| `GJ_HOST_SRC_ESP_BLOB` (boot_info UDX table) | **Must not** `refuse_kill` | Untrusted media; Phase-A on kill/self-exit |
| `GJ_HOST_SRC_USER` (later operator ELF) | **Must not** `refuse_kill` | Same |

Name `strstr` **must not** imply `keep_live`. `process_keep_live_refuse_kill` gates on `u8HostSrc == EMBED` (and may still use name to avoid treating sshd as UDX). Stripping `keep_live` from every name match would un-park **embed** hosts — do not do that.

Self-exit still deaths. Do not `as_destroy` while USER threads are live (H3).

### KD-10 — Porter netdev wraps the net door; kernel may RMW PCI Command, never 8168 class registers

Frozen ops on `GJ_SYS_NET 480`:

| Op | # | Role |
|----|---|------|
| `ETH_INJECT` | 28 | RX frame → `net_eth` demux |
| `ETH_TX_PULL` | 29 | Drain kernel TX queue into UDX DMA |
| `ETH_UDX_READY` | 30 | Arm UDX L2 (`g_fUdxReady`) |
| `ETH_SET_MAC` | 31 | Station MAC into `net_l2` |

A Linux-shaped `udx_net_device` in **libudx** calls these four. It does not `writel` ChipCmd. Residual `rtl8168_udx` already injects at `7810`; the wrap lives in `user/udx/` so a future user-disk host can use it **without** this design editing `rtl8168_udx.c`.

**Kernel PCI Command (not class registers):**

- MAP_BAR live-CF8 ORs **MSE|BME** for `10ec:8168` (`ddi_door.c:163,4596–4600`).
- `pci_msix_program_first` ORs Command **0x6** on each scanned MSI-X device — **do not reuse** as-is (KD-8).
- Kernel **must not** write 8168 **class** registers (ChipCmd / TNPDS / RDSAR / FOVW / PHYAR). After KD-5, **no in-tree process** owns ChipCmd until a user-disk NIC ELF exists.
- Never Command on `8086:a12f` from MAP_BAR (RS-off). Phase-A BM stop = Command `~BME` for that BDF only.

T0: virtio-net until UDX armed. After `ETH_UDX_READY`, UDX owns the wire; virtio must not dual-drive.

### KD-11 — Adapter is knano-shipped `linux/*.h` (compile-time SDK; not a daemon; not insmod)

Linux `r8169.c` calls **Linux kernel** APIs (`pci_enable_device`, `register_netdev`, `napi_gro_receive`, …). GreenJade `libudx` has **different names** (`udx_pci_enable`, inject/pull doors, …). Those are **not the same**. Unmodified `r8169.c` will not compile against `libudx.a` alone.

The **adapter** is knano-written **Linux-named headers** at **`user/udx/include/linux/*.h`**, wrapping `udx_*` / DDI. That **is** the adapter. knano **ships those headers as SDK**. “User glue on their disk” is **not** the only path and is **not** the product answer.

- Headers are **compile-time**. A user (or later `gj-driver-cc`) includes them when **building** a GJ static ELF (`user.ld` `ENTRY(_start)` at **`0x4000000`** + `libudx.a` + `libgj`). Not glibc `cc r8169.c -ludx`.
- **Do not** write a script that generates headers when a user tries to **load** a Linux kernel driver.
- Load of **`.ko` into the GJ kernel** remains **forbidden (G-AC-1)**.
- **Load** = spawn of a **userspace ELF** built against those headers.
- Optional **later**: make-time map check, or `gj-driver-cc`. **Not** `insmod`.

**knano does not import `r8169.c` and does not staff an in-tree port of that `.c`.** GPL source stays off knano trees. The user may compile **their** Linux driver `.c` against the shipped `linux/*.h` on their machine (GPL OK on **their disk** as userspace ELF). Not a `.ko`. Not `linux-drivers/`. Not a knano daemon.

M-shim may still add `udx_pci_iomap` / `udx_dma_map_sg` / `udx_pci_alloc_irq_vectors` as **aliases** the `linux/*.h` wrap. That is not “`r8169` runs.” CFG walk = door `CFG_READ` (live CF8), not UDX’s soft type-0 blob.

### KD-12 — Dual DoD A/B stay OPEN; no stamp, no flash, no RS-on

Evidence required later (not this design):

- **B:** host `ssh -t` interactive login on **10.200.125.50** via Linux-ABI OpenSSH.
- **A:** host USB path on `xhci_udx` (scratchpad / RS-off ≠ close).

### KD-13 — SDK is GJ freestanding, not host glibc

In-tree UDX hosts link static `libudx` + `libgj` + `user/init/user.ld` at `0x4000000`. OpenSSH is `-static` / DSO_NONE. `elf_load` supports PT_INTERP/`ld-gj`, which is **not** glibc.

Pack (later PR): `include/udx/` + **`include/linux/`** (KD-11 wrap of `udx_*`/DDI) + `libudx.a` + `libgj` + `user.ld` + CRT `_start` notes. GPL `.c` is compiled **by the user** with that SDK on their machine. Headers are compile-time; pack is not load-time codegen.

### KD-14 — Class-owner exclusive OPEN; userspace `r8169_udx` takes 8168 (retired in-tree hop)

Today OPEN is **not** exclusive (`not_sole_owner=1`). Catalog still *lists* three hosts (`spawn.c:276–293`): `ddi_host_gj`, `rtl8168_udx`, `xhci_udx`. `ddi_host` OPENs both G752 IDs as inventory.

**Current stance (updated 2026-12-21):**

| Process | Catalog role | OPEN of 8168 / a12f |
|---------|--------------|---------------------|
| `user/drivers/rtl8168_udx` | retired ChipCmd hop | **Do not launch.** |
| `r8169_udx` (spawn tag `rtl8168_udx`) | `udx_nic` (class) | **Class owner** of `10ec:8168` (`GJ_RTL8168_UDX_LAUNCH=1` in `config.h`; loaded from the ESP). |
| `xhci_udx` | `udx_usb_hc` (class) | **Class owner** of `8086:a12f` (not retired) |
| `ddi_host_gj` | inventory | OPEN allowed; **never** class owner of 8168 or a12f; **must not** become the 8168 BAR writer |

Identify class owner by spawn flag `u8DdiClassOwner`, **not** by “any OPEN handle.”

**M-shim PR2a:**

1. At most **one class-driver OPEN** per BDF. Second **class** OPEN → **`GJ_ERR_BUSY`** (`error.h:106`, not `GJ_ERR_PERM`).
2. `ddi_host` OPEN does **not** consume the class-owner slot. After a class owner is live, `ddi_host` **MAP_BAR** of that BDF → `GJ_ERR_BUSY`. SCAN/GET/CFG remain. Even when 8168 has no class owner loaded, `ddi_host` must not take class-owner rights / ChipCmd.
3. Retired in-tree `user/drivers/rtl8168_udx` is not launched; userspace `r8169_udx` fills the 8168 slot and is loaded from the ESP.
4. M-load: do not spawn a second **class** host if the slot is held. **Do not** prove M-load by giving `ddi_host` exclusive ownership of 8168.
5. `.udi` `net_wrap=` is documentation, not a kernel lock.

**Do not land a global per-BDF exclusive OPEN** that treats inventory and class hosts the same.

### KD-15 — Net-inject v1 is ungated NR 480; libudx is not the enforcement plane

`ETH_UDX_READY` / `ETH_INJECT` / `ETH_TX_PULL` use global `g_fUdxReady` (`net_door.c:470,1920–1928,2933–3044`). **Any** LINUX-persona process that can issue NR 480 can arm the wire and inject frames. There is **no** CNode net-inject right.

**v1 mitigation:** class-owner exclusive OPEN (KD-14) + **no in-tree 8168 class host** (KD-5) + T0 virtio. `udx_register_netdev` is library policy only; a raw syscall bypasses it. **Do not** call libudx the enforcement plane.

**Later PR (not M-shim):** mint/check a net-inject right on the host CNode, **or** bind READY/INJECT to the exclusive DDI handle. Until then the security table must not claim a CNode right.

### KD-16 — Who starts which ELF for `10ec:8168`? (plain language; no new daemon)

This is **not** “invent a Solaris device-manager server.” It is only: **who decides which process to start for that PCI id?**

**v1 (operator 2026-09-16, no extra process):**

1. Kernel **DDI SCAN** already lists PCI devices (you can see `10ec:8168` exists).
2. The **boot catalog** in `spawn.c` already names the first-party hosts. That table is the v1 “who to start.”
3. After KD-5, that table **does not start** `rtl8168_udx` (default). So v1 starts **no** 8168 class ELF. T0 virtio still has a net. Laptop 8168 BAR stays unprogrammed. Dual DoD B **OPEN**.
4. A userspace **“devmgr server”** and a **`.udi` parser** stay **blocked / later**. They are **not required** to retire `rtl8168_udx` or to run UDX.
5. **Do not** make v1 depend on a new policy process.

If a parser exists later: max 4 KiB, 32 keys, basename `[A-Za-z0-9._-]+`, ignore `license=`, fail-closed on parse error. Still not required for M-shim.

### KD-17 — Product spawn paths never `linux-drivers/`

Product ELF source is **only**:

- kernel embed (residual), or
- ram blob from ESP **`EFI/GREENJADE/drivers/`** (M-load).

**Never** `GJ-PERSIST/linux-drivers/` or ESP `\linux-drivers\`. `elf_probe` fail-closed: **ET_EXEC / ET_DYN** only; reject ET_REL; reject `.ko` magic; reject kernel-module vermagic strings. Soft media `.ko` LoadFile stays abandoned leftover.

---

## Proposed Design

### 1. Process / cap / door flow (M-shim now; dashed = later)

```mermaid
flowchart TB
  subgraph esp["ESP EFI/GREENJADE/drivers/ — M-load after Phase-A"]
    ELF["dual-license packed ELF\nGPL userspace ELF later"]
    UDI[".udi later; parser blocked — not required for v1"]
  end

  subgraph tcb["knano TCB — MIT OR Apache-2.0"]
    UEFI["UEFI SimpleFS snapshot\nbefore ExitBootServices"]
    SPAWN["spawn LINUX persona\nembed fallback"]
    DDI["GJ_SYS_DDI 483\nclass-owner exclusive OPEN"]
    NET["GJ_SYS_NET 480\nINJECT/PULL/READY global v1"]
    NTFY["GJ_SYS_NOTIFY_WAIT 482\nbadge-per-handle"]
    VMM["vmm_map_user_device\nvmm_unmap_user_device"]
    IOMMU["VT-d identity [0,1GiB)"]
    DEATH["process_death Phase-A\nbefore as_destroy"]
  end

  subgraph host["LINUX-personality driver process"]
    SHIM["libudx.a — netdev wrap"]
    DRV["xhci_udx Dual DoD A residual\n8168 class slot vacant"]
  end

  subgraph apps["Linux apps"]
    SSHD["sshd LINUX ABI\nlinux_cold_net → net_tcp"]
  end

  ELF -.-> UEFI
  UEFI -.-> SPAWN
  SPAWN --> host
  DRV --> SHIM
  SHIM --> DDI
  SHIM --> NET
  SHIM --> NTFY
  DDI --> VMM
  DDI --> IOMMU
  DEATH --> DDI
  NET --> SSHD
```

### 2. Bind sequence

```mermaid
sequenceDiagram
  autonumber
  participant Cat as residual catalog / later ESP blob
  participant Host as driver process LINUX
  participant DDI as GJ_SYS_DDI 483
  participant Vmm as vmm
  participant Irq as irq_msix global note
  participant Net as GJ_SYS_NET 480

  Cat->>Host: spawn embed (xhci / ddi_host; not rtl8168_udx)
  Host->>DDI: SCAN GET
  Host->>DDI: OPEN(index)
  Note over DDI: class-owner exclusive per BDF<br/>8168 class slot vacant by default<br/>ddi_host never 8168 class owner<br/>second class OPEN = GJ_ERR_BUSY
  DDI-->>Host: handle
  Host->>DDI: MAP_BAR
  Note over DDI: never a12f Command; 8168 MAP_BAR MSE|BME<br/>only if a class owner exists (vacant = nobody ChipCmd)
  DDI->>Vmm: vmm_map_user_device UC
  Host->>DDI: IRQ_BIND badge-per-handle
  Note over Irq: still one global Notification
  Host->>Net: ETH_SET_MAC + ETH_UDX_READY
  Note over Net: v1 global g_fUdxReady; not a CNode right
  loop datapath
    Irq-->>Host: NOTIFY_WAIT 482
    Host->>Host: udx_irq_dispatch
    Host->>Net: ETH_INJECT / ETH_TX_PULL
  end
  Host-->>DDI: CLOSE or process_death
  Note over DDI: Phase-A ~BME, mask, unmap, then forget slot
```

### 3. Two-binary model (honesty)

```mermaid
flowchart LR
  subgraph knano["knano git — dual MIT/Apache"]
    K["kernel doors + caps"]
    U["user/udx libudx.a"]
    L["user/udx/include/linux/*.h\nwraps udx_*/DDI"]
    R["rtl8168_udx unlaunched residual\nnot product NIC hop"]
  end

  subgraph disk["User machine — driver ELF"]
    G["GPL userspace ELF\nGJ static user.ld 0x4000000"]
    M[".udi informational later"]
  end

  G -->|"exec as process"| K
  U -->|"syscall 480-486 + Linux ABI"| K
  L -->|"compile-time include"| G
  G -->|"static link libudx+libgj"| U
```

### 4. `.udi` manifest (schema only; parser blocked on KD-16)

In-tree examples (when PR exists) use **dual-license** labeling:

```text
# EFI/GREENJADE/drivers/rtl8168_udx.udi  (in-tree residual — MIT OR Apache-2.0)
name=rtl8168_udx
elf=rtl8168_udx
pci_vendor=0x10ec
pci_device=0x8168
class=net
bars=0,2
dma=force32
irq=msix
net_wrap=inject_pull
persona=linux
license=MIT OR Apache-2.0
```

User-disk manifests may set `license=` to whatever the user built; the parser **ignores** `license=` (not TCB policy). Do not copy a `GPL-2.0-only` sample into git.

Rules when a parser exists:

- Unknown keys / parse error → do not spawn.
- `elf` basename `[A-Za-z0-9._-]+` under **`EFI/GREENJADE/drivers/`** only (no `..`, no `linux-drivers/`).
- `pci_vendor`/`pci_device` must match DDI GET or skip.
- `net_wrap=inject_pull` is not exclusive OPEN (KD-14).
- One `.udi` → one process.
- Max 4 KiB, 32 keys.

### 5. M-load path (after Phase-A + exclusive OPEN)

Not vfs_door. Not ext4.

```text
UEFI SimpleFS (before ExitBootServices) — new helper, not load_soft_media_r8169
  read EFI/GREENJADE/drivers/{ddi_host,rtl8168_udx,xhci_udx}
  → boot_info.aUdxHost[3] + GJ_BOOT_F_UDX_HOST_BLOB
     (NOT u64SoftMedia* / GJ_BOOT_F_SOFT_MEDIA / r8169.ko)
  PMM-reserve those LoaderData spans separately from .ko leftover
ExitBootServices
spawn_host_blob_get:
  lookup basename in aUdxHost[]
  if blob present and elf_probe ET_EXEC/ET_DYN OK
     and class-owner slot free (ddi_host proof does not take 8168 class slot)
     and u8HostSrc = ESP_BLOB (not keep_live)
  → elf_load those bytes
  else → weak embed (today; QEMU table valid-empty)
```

Catalog `szElfPath` is **not** the lookup key. Packed name = basename.

### 6. Linux-shaped shim (libudx) — M-shim

Keep `udx_pci_register_driver` / `probe` / `remove` / `pfnQuiesce`. Add **only** in `user/udx/`:

```c
/* Linear frame. Not Linux sk_buff. Not NAPI. */
struct udx_sk_buff;
struct udx_net_device {
    u8   aMac[6];
    int (*pfnStartXmit)(struct udx_sk_buff *pSkb, struct udx_net_device *pDev);
};

int  udx_register_netdev(struct udx_net_device *pDev); /* SET_MAC + UDX_READY */
void udx_netif_rx(struct udx_net_device *pDev, const void *pFrame, u32 cb);
int  udx_netdev_tx_pull(struct udx_net_device *pDev, void *pBuf, u32 cbMax);
```

`udx_register_netdev` is **library** policy for READY. Enforcement is exclusive OPEN + one NIC process (KD-15), not this function.

Do **not** call this from `rtl8168_udx.c` in M-shim.

`udx_dma_iommu_grant`: **keep** `dma.h` prototype + `dma.c` export (required for `xhci_udx.c`). Skeleton **stops calling** it. Comment on the prototype: residual hosts; not a product mint.

`udx_pci_iomap`: refuse if MAP_BAR never granted that BAR.

CFG: live cap walk = `DDI_OP_CFG_READ`, not the soft type-0 blob.

### 7. Kernel mechanism

Scheme A: slot + gen, one CNode per process.

| Object | M-shim | Later |
|--------|--------|-------|
| MMIO | UC PTEs + **class-owner** exclusive OPEN; no FRAME mint | `gj_cap_mint` FRAME |
| IRQ | badge-per-handle on global note | per-host Notification + BDF-keyed MSI-X |
| DMA | FORCE32 `[0,1GiB)` software grant; no new ordinal | window cap |
| Net inject | global `g_fUdxReady` | CNode right or handle-bind |
| Death | Phase-A before `as_destroy`; `keep_live` only `GJ_HOST_SRC_EMBED` | same |

Until mints exist, `product_ready()` stays 0.

### 8. T0 vs laptop wire

| Environment | NIC owner |
|-------------|-----------|
| QEMU T0 | **virtio-net** (product net this cycle). Do not arm `ETH_UDX_READY` on 8168. |
| G752VT / VFIO | **Nobody programs 8168 BAR** (retired hop, default unlaunched). Freestanding SKIP (`GJ_RTL8168_PROBE=0`). Dual DoD B OPEN. `xhci_udx` still Dual DoD A residual, RS-off. |

`linux_cold_net.c` remains the **socket** ABI for sshd. It is not a driver.

### 9. USB (Dual DoD A, later)

Same process model. URB/HCD is after M-shim. **RS-off** until the operator names RS-on. Scratchpad ≠ close. PR5/PR12 must not BME/MSI-X-enable `8086:a12f`.

---

## API / Interface Changes

### Native doors (frozen numbers — do not renumber)

| NR | Name | M-shim change |
|----|------|----------------|
| 480 | `GJ_SYS_NET` | **No new ops.** Wrap **uses** 28–31. Still **global** READY/inject (KD-15). |
| 481 | `GJ_SYS_PLATFORM_INFO` | Unchanged. Do not fold unsafe all-device MSI-X program here. |
| 482 | `GJ_SYS_NOTIFY_WAIT` | Wait on global note; badge mask per handle (KD-8). Per-host Notification later. |
| 483 | `GJ_SYS_DDI` | **Class-owner** exclusive OPEN (`GJ_ERR_BUSY`); CLOSE → Phase-A unmap. **NR stays 483.** |
| 484–486 | YIELD / EXIT / DEBUG_LOG | Unchanged. |

### New / changed kernel helpers

- `vmm_unmap_user_device(struct gj_process *pProc, u64 va, u64 cb)` — not “call `vmm_unmap`” (that symbol is not a user-device range API).
- DDI OPEN: **class-owner** exclusive per BDF (`GJ_ERR_BUSY`); `ddi_host` inventory OPEN does not consume the slot.
- `process_death`: Phase-A hook; `iommu_window_revoke` per BDF; no identity-SLPT punch; a12f no Command.
- PCB `u8HostSrc`: `refuse_kill` only if `GJ_HOST_SRC_EMBED`.
- `gj_boot_info` tail: `aUdxHost[3]` + `GJ_BOOT_F_UDX_HOST_BLOB`; never `GJ_BOOT_F_SOFT_MEDIA`.

### New userspace types (dual-license `user/udx/`)

- `udx_net_device` / `udx_netif_rx` (M-shim).
- Later: `udx_pci_iomap`, `udx_pci_alloc_irq_vectors`, `udx_dma_map_sg`.
- Keep `udx_dma_iommu_grant` in public `dma.h` (xhci includes only `udx.h`). Skeleton stops calling it. Comment only.

### Spawn / pack

- M-load: ram blob from ESP `EFI/GREENJADE/drivers/` only.
- Embed fallback unchanged. Do not delete `gj_rtl8168_udx_elf_blob` in this cycle (unlaunched residual). Spawn **skips** launching it by default.
- `.udi` copy is pack-only until parser exists.

### Linux ABI

- No new LINUX NRs for BAR map.
- Fix `LINUX_NR_mmap` comment only (PR1b).
- No vfio ioctls.

### Before / after (load)

**M-shim (now):** catalog launches `ddi_host` + `xhci_udx`; **skips `rtl8168_udx`** unless `GJ_RTL8168_UDX_LAUNCH=1`. Embed → LINUX persona → class-owner OPEN (**a12f** only by default). 8168 class slot vacant.

**M-load (after Phase-A):** blob bytes from `boot_info.aUdxHost[]` (`u8HostSrc=ESP_BLOB`, not `keep_live`); skip second **class** host; `ddi_host` proof does not take 8168 class slot. Still do not launch in-tree 8168 hop. QEMU empty table → embed.

---

## Data Model Changes

| Object | Today | M-shim | Later |
|--------|-------|--------|-------|
| DDI OPEN | software slot, `not_sole_owner=1`; ddi_host OPENs both G752 IDs | **class-owner** exclusive per BDF (`GJ_ERR_BUSY`); inventory OPEN allowed | + CNode FRAME |
| MAP_BAR grant | VA+PA in slot; no unmap | + Phase-A unmap on CLOSE/death | FRAME cap |
| DMA | identity cookie; no window type | same; `product_ready==0` | window cap ordinal **or** stay software |
| IRQ bind | 8-slot handle→badge, often bit 0 | badge-per-handle; refuse silent share | per-host Notification; BDF MSI-X |
| Net READY | `g_fUdxReady` global | **unchanged** (honest) | handle- or cap-gated |
| Host catalog | 3 compile-time rows; launches rtl | **skip `rtl8168_udx` unless `GJ_RTL8168_UDX_LAUNCH=1`**; 8168 class vacant | user-disk NIC ELF may take 8168 slot |
| Driver ELF | kernel `.S` embed | embed | ESP ram blob; user-disk GPL after P0s |
| keep_live | `strstr` name (`process.c:2093–2108`) | `u8HostSrc==EMBED` only; name must not imply keep_live | ESP/user never |

**Migration:** additive. No stamp bump. Do **not** delete `rtl8168_udx.c` / `gj_rtl8168_udx_elf_blob` in M-shim (unlaunched residual). Spawn skip is the product change.

---

## Alternatives Considered

### A. vfio-user clone (rejected as product)

Industry protocol; new char-dev ABI on top of DDI we already have. Operator: no `/dev/vfio`; mmap 9 is not BAR. Out-of-tree vfio-user adapter would be user-disk, not knano TCB.

### B. In-tree `rtl8168_udx` deepen (rejected — operator stop; **retired as product hop 2026-09-16**)

10508-line clean-room 8168. `program PASS` ≠ SSH. Does not host `r8169`. **This is the rabbit hole.** Operator: **do not launch** as Dual DoD B class owner. Do not delete 10k lines in this doc drop.

### C. `dlopen` plugin (rejected)

`dlopen` fail-closed (`dlfcn.c:32–38`). In-process GPL + dual-license shim shares an AS. Isolation unit is one process per device.

### D. `.ko` in the GreenJade kernel (forbidden)

**G-AC-1.** Abandoned leftover (`docs/LINUX_MODULE_PATH.md`). Packed `linux-drivers/*.ko` + UEFI LoadFile is **not** the allowed GPL path (the allowed path is **userspace ELF** in `drivers/`).

### E. Grow UDX until unmodified `r8169.c` compiles in-tree (deferred, not M-shim)

Multi-year clean-room Linux **core** (phylib+NAPI+firmware+PCI) so unmodified `r8169.c` compiles against `libudx` with no wrap. Not chosen. Adapter (KD-11) is knano-shipped **`user/udx/include/linux/*.h`** wrapping `udx_*`/DDI. Size: phylib+NAPI+firmware+PCI core is larger than this entire M-shim PR list.

### F. UEFI SimpleFS snapshot of ESP `drivers/` (chosen for M-load)

Already have SimpleFS for `.ko`. Copy **`EFI/GREENJADE/drivers/`** only, before ExitBootServices. Never `.ko`. **Verdict: yes**, after Phase-A + class-owner exclusive OPEN. First proof `ddi_host` **inventory** (does not steal 8168 class OPEN). Handoff is a **new boot_info tail**, not `u64SoftMedia*`.

### G. Keep residual `rtl8168_udx` as the only BAR writer until Dual DoD B has a Linux-ABI sshd session (**superseded 2026-09-16**)

Operator retired the in-tree hop as product NIC. **Verdict: do not launch.** Dual DoD B work continues on **T0 virtio-net** + Linux-ABI OpenSSH. Laptop 8168 BAR unprogrammed until a user-disk NIC ELF exists. Persist install remains pack-only; Dual DoD B is **not** blocked on a new FS.

### H. DPDK/uio-shaped user driver vs Linux `r8169.c`

A DPDK-style poll driver would match inject/pull more closely than `r8169.c`. Operator asked for **Linux-shaped** drivers, not a second DPDK. **Verdict:** M-shim wrap is uio-shaped (poll + doors); later a user may compile `r8169.c` against knano `linux/*.h`. Do not start a DPDK port in knano.

### I. Userspace `devmgr` first vs kernel `.udi`

Security core prefers userspace policy. Kernel `.udi` parser grows TCB. **Verdict (operator 2026-09-16):** no new policy process in v1. SCAN + boot catalog. `.udi` / userspace devmgr **blocked / later**, not required to retire `rtl8168_udx` or run UDX.

---

## Security & Privacy Considerations

| Threat | Severity | Mitigation |
|--------|----------|------------|
| GPL `.ko` executed in kernel | **P0** | G-AC-1; spawn userspace ET_EXEC/ET_DYN only; **never** `linux-drivers/`; do not extend `load_soft_media_r8169` |
| Driver process DMA anywhere | **P0** | FORCE32 `[0,1GiB)`; map fail-closed outside; TE on G752 |
| MMIO / BM left after crash | **P0** | Phase-A **before** `as_destroy`: `~BME`, mask, unmap; **before** untrusted persist ELF |
| Two processes programming the same BAR | **P0** | Class-owner exclusive OPEN; 8168 slot **vacant**; `ddi_host` never class owner; skip second **class** host |
| Untrusted ELF inherits `keep_live` | **P0** | `u8HostSrc` at spawn; `refuse_kill` only `GJ_HOST_SRC_EMBED`; name `strstr` must not imply keep_live |
| IRQ storm / hard-IRQ driver code | **P1** | Threaded handlers; H1 no `net_eth_poll` from `irq_msix` |
| Confused deputy / spoof inject | **P1** | **v1: ungated NR 480** (`g_fUdxReady` global). Mitigation = **no in-tree 8168 class host** + T0 virtio + exclusive OPEN. **Not** a CNode right. |
| Persist path traversal / `.ko` next to ELF | **P1** | ESP `EFI/GREENJADE/drivers/` only; basename charset; reject ET_REL / vermagic |
| User-disk GPL binary treated as trusted | **P1** | Untrusted: caps + Phase-A; no ambient root |
| Mechanical `103`→`483` re-enables residual arms / breaks glass | **P1** | PR1c inventory; do not retarget compile-time `== 103u` |
| `USBCMD.RS=1` / xHCI BME via MSI-X helper | **P0** policy | Never Command on a12f from MAP_BAR; **never** `pci_msix_program_first` as-is |
| All-device MSI-X program | **P0** | KD-8 defer; BDF-keyed later |

AuthN of drivers: **none** beyond “operator put it on ESP/persist.” Isolation is caps + AS, not signatures, in v1.

Privacy: no full-frame serial dumps.

---

## Observability

Sparse greppable lines (`no-densify`). Do not stamp-storm. Do not retarget `gj_sys_ddi=103` glass keys.

| Event | Lamp / metric | Not a close |
|-------|---------------|-------------|
| Class-owner OPEN deny | `ddi_door: class-owner BUSY bdf=…` once | Dual DoD |
| Phase-A | `ddi_door: phase-a unmap pid=…` once (`~BME` only if 8168) | Dual DoD |
| ESP blob load (M-load) | `spawn: esp blob name=…` once | Dual DoD |
| `.udi` skip | `spawn: udi SKIP reason=…` | Dual DoD |
| `ETH_UDX_READY` | existing `net_door: soft ETH_UDX_READY` | B OPEN |
| First `ETH_INJECT` | existing `net_door: soft ETH_INJECT first` | B OPEN |
| DDI NR honesty | add **`gj_sys_ddi=483` once**; keep `stale=103` | not a close |

Dual DoD B close remains **host interactive SSH**, not a lamp.

---

## Rollout Plan

**Dual DoD A/B remain OPEN through every stage.** No flash. No `USBCMD.RS=1`. No `GJ_IMAGE_VERSION` bump.

```mermaid
flowchart TD
  P0["P0a docs honesty  P0b mmap comment  P0c native.c inventory — no 103 retarget"]
  Pskip["P-skip: spawn do not launch rtl8168_udx (default 0)"]
  P1["P1 class-owner exclusive OPEN + Phase-A — 8168 slot vacant; xhci owns a12f"]
  P2["P2 skeleton stop calling iommu_grant; dma.h prototype stays"]
  P3["P3 udx_netdev wrap — user/udx only"]
  P4["P4 badge-per-handle — after PR2c; serialize ddi_door.c"]
  P5["P5a UEFI aUdxHost table  P5b spawn consume — not r8169.ko slot"]
  P6["P6 .udi parser — BLOCKED / later; not required for v1"]
  P7["P7 aliases pci_iomap/dma_map_sg/irq vectors — not an r8169 SDK"]
  P8["P8 GJ SDK pack user.ld+libudx+libgj"]
  P9["P9 user-disk ELF copy script — after P5; no flash"]
  T0["T0 virtio-net unchanged"]
  B["Dual DoD B OPEN until ssh -t"]
  A["Dual DoD A OPEN; RS-off"]

  P0 --> Pskip --> P1 --> P2 --> P3
  P1 --> P4
  P1 --> P5
  P5 --> P6
  P2 --> P7
  P4 --> P7
  P5 --> P8 --> P9
  T0 -.-> B
  P3 -.-> B
```

**Feature flags:** `GJ_RTL8168_PROBE=0` (freestanding NIC SKIP). `GJ_XHCI_MSC_PROBE=1` (named `GJ-PERSIST/logs` write only; not Dual DoD A close). `GJ_RTL8168_UDX_LAUNCH=1` in `config.h` spawns ESP-loaded userspace `r8169_udx` under tag `rtl8168_udx`. `GJ_R8169_EMBED=1` is the bring-up override. T0 virtio. M-load additive.

**Rollback:** embed path; virtio T0; revert one PR / one file (overnight).

**Staging:** QEMU virtio first. VFIO laptop second (`hw-vm`). DUT flash is **human**.

---

## PR Plan

Ordered. Overnight: **one hole, one writer file**. Serialize `ddi_door.c`. Dual DoD A/B **OPEN** in every description. No stamp invent. **Do not implement persist/`.udi`/alias-SDK from this draft until P1 lands.**

### PR1a — Honesty docs (safe)

| | |
|--|--|
| **Title** | docs: user-disk GPL userspace ELF in policy; `GJ_SYS_DDI=483`; mmap is not BAR |
| **Files** | `docs/UDX_LINUX_PORTER.md`, `docs/ABI_FIRST_PIVOT.md`, `docs/DDI_SOFT.md`, `docs/LAPTOP_LINUX_DRIVER_HOST.md`, `docs/LINUX_MODULE_PATH.md`, `docs/ABI_WAVE_STATUS.md` if it still says 103. **Not** `AGENTS.md` unless the operator accepts this turn. **Not** `native.c`. **Not** `ddi_host_gj.c` / `xhci_udx.c` / `host.c`. |
| **Depends** | none |
| **Description** | Record KD-1/KD-3/KD-5/KD-6. Stop telling porters to rewrite class drivers in-tree. Keep G-AC-1 for `.ko`. `rtl8168_udx` retired as product NIC hop (do not launch). Dual DoD A/B OPEN. |

### PR-skip — Do not launch `rtl8168_udx` (operator 2026-09-16)

| | |
|--|--|
| **Title** | spawn: skip rtl8168_udx unless GJ_RTL8168_UDX_LAUNCH=1 |
| **Files** | `kernel/proc/spawn.c` **only** (catalog launch). **Not** `rtl8168_udx.c` (do not delete 10k lines here). |
| **Depends** | none (honesty docs optional) |
| **Description** | Default **0**: catalog does not start class idx 1 (embed **or** ESP blob). 8168 class slot vacant. Nobody ChipCmd. Dual DoD B **OPEN**. T0 virtio-net unchanged. `xhci_udx` still launches. `ddi_host` still inventory, never 8168 class owner. Residual experiment = operator sets the flag. Dual DoD OPEN. |

### PR1b — `linux_abi.h` mmap comment

| | |
|--|--|
| **Title** | linux_abi.h: mmap NR 9 is heap/file, not BAR |
| **Files** | `kernel/include/gj/linux_abi.h` (comment at 271 only) |
| **Depends** | none |
| **Description** | One-line honesty. No runtime change. |

### PR1c — `native.c` 103 inventory (no mechanical retarget)

| | |
|--|--|
| **Title** | native.c: inventory stale DDI=103 / NET=96; add gj_sys_ddi=483 once |
| **Files** | `kernel/syscall/native.c` **only** if this PR runs; otherwise a reviewer note is enough to start |
| **Depends** | none; do not combine with PR1a host-file greps |
| **Description** | List every `GJ_SYS_DDI == 103u`, greppable `gj_sys_ddi=103`, and `GJ_SYS_NET == 96u`. **Do not** change conditions to 483/480 (that re-enables residual `u32Ok` arms compiled out since the private-band move). Prefer add **`gj_sys_ddi=483` once** and mark old keys `stale=103`. Persona `no-densify`. Dual DoD OPEN. |

### PR2a — Class-owner exclusive OPEN (`ddi_door.c` only)

| | |
|--|--|
| **Title** | ddi_door: one class-driver OPEN per BDF; `GJ_ERR_BUSY`; ddi_host inventory |
| **Files** | `kernel/drv/ddi_door.c` |
| **Depends** | none |
| **Description** | **Not** global exclusive OPEN. Class owner = `u8DdiClassOwner`. Default: **xhci** owns a12f; **8168 vacant**. Second **class** OPEN → `GJ_ERR_BUSY`. `ddi_host` OPEN does not consume the slot and **must not** become 8168 class owner / ChipCmd writer. Do **not** require `rtl8168_udx` to OPEN 8168. Dual DoD OPEN. |

### PR2b — Process-aware user-device unmap (`vmm.c`)

| | |
|--|--|
| **Title** | vmm: vmm_unmap_user_device(pProc, va, cb) |
| **Files** | `kernel/mm/vmm.c`, `kernel/include/gj/vmm.h` |
| **Depends** | none (serialize with MAP_BAR reviewers; not `ddi_door.c` in the same overnight cycle) |
| **Description** | Activate target CR3 or walk `pProc` tables. `vmm_unmap_page` is active-CR3 only — do not pretend a range `vmm_unmap` exists. Dual DoD OPEN. |

### PR2c — CLOSE + `process_death` Phase-A; keep_live split

| | |
|--|--|
| **Title** | ddi_door+process: Phase-A ~BME, mask, unmap before as_destroy |
| **Files** | **Serialize:** `ddi_door.c` **after PR2a**; then `kernel/proc/process.c` death hook (second cycle — one file per overnight) |
| **Depends** | PR2a, PR2b |
| **Description** | CLOSE and `process_death` run Phase-A **before** CR3 pub 0. Command `~BME` **8168 only**; **never** a12f Command. DMA stop = `iommu_window_revoke(bdf)` — **do not** shrink global identity SLPT. PCB `u8HostSrc`: `refuse_kill` **only** `GJ_HOST_SRC_EMBED`; name `strstr` must not imply `keep_live`. Do not claim `product_ready()=1`. Dual DoD OPEN. |

### PR3 — Skeleton: stop calling `udx_dma_iommu_grant`

| | |
|--|--|
| **Title** | udx skeleton: drop iommu_grant call; keep dma.h prototype |
| **Files** | `user/udx/examples/skeleton_pci_driver.c`; optional one-line comment on `user/udx/include/udx/dma.h:433` |
| **Depends** | none |
| **Description** | **Do not remove** the `dma.h` prototype (`xhci_udx.c` includes only `<udx/udx.h>`). Residual hosts **unchanged**. FORCE32 `[0,1GiB)` unchanged. **No new cap ordinal.** `product_ready()` stays 0. Dual DoD OPEN. |

### PR4 — `udx_netdev` wrap (first functional; libudx only)

| | |
|--|--|
| **Title** | libudx: netdev wrap of net door ops 28–31 |
| **Files** | **only** `user/udx/include/udx/netdev.h`, `user/udx/src/netdev.c`, `user/udx/Makefile` |
| **Depends** | none (doors exist) |
| **Description** | Library wrap. **Not** enforcement (KD-15). **No** `rtl8168_udx.c`. In-tree hop is **unlaunched**; wrap is for a future user-disk NIC ELF. T0 virtio-net. Dual DoD B OPEN until `ssh -t`. |

### PR5 — Badge-per-handle (after PR2a; serialize `ddi_door.c`)

| | |
|--|--|
| **Title** | irq_msix+ddi: badge-per-handle; refuse silent bit0 share |
| **Files** | `kernel/drv/irq_msix.c` may start after PR2a (**different file**). `kernel/drv/ddi_door.c` **after PR2c** (not parallel with 2a/2c). `user/udx/src/irq.c` only if a new `udx_pci_alloc_irq_vectors` is a **later** user/udx-only PR. |
| **Depends** | **PR2c** (`ddi_door.c` badge notes). `irq_msix.c` work may begin after PR2a. |
| **Description** | Still one global Notification. **Do not** call `pci_msix_program_first`. H1 locks stay 0. Dual DoD OPEN. Never MSI-X/BME on `8086:a12f`. |

### PR6a — UEFI fill `aUdxHost[3]` (blocked on PR2c)

| | |
|--|--|
| **Title** | uefi_stub: SimpleFS copy EFI/GREENJADE/drivers/ into boot_info UDX table |
| **Files** | `kernel/include/gj/boot_info.h` (non-breaking tail; version stays 1); `kernel/boot/uefi_stub.c` **new** helper — **not** `load_soft_media_r8169`; `kernel/boot/boot_info.c` if `boot_info_clear` must zero the tail; `kmain` PMM-reserve of UDX spans **separate** from `.ko` |
| **Depends** | **PR2c**. Overnight: `uefi_stub.c` **or** `boot_info.h` first, not both+spawn. |
| **Description** | `GJ_BOOT_F_UDX_HOST_BLOB (1u<<6)`, `GJ_BOOT_UDX_HOST_N 3`, `aUdxHost[]` after `u64SoftMediaBytes`. **Never** overwrite `u64SoftMedia*` / `GJ_BOOT_F_SOFT_MEDIA`. QEMU: table valid-empty. Dual DoD OPEN. |

### PR6b — spawn consume UDX blobs

| | |
|--|--|
| **Title** | spawn: basename lookup in boot_info.aUdxHost; embed fallback |
| **Files** | `kernel/proc/spawn.c` (`spawn_host_blob_get`); set `u8HostSrc=ESP_BLOB` |
| **Depends** | PR6a, PR2a, PR2c |
| **Description** | Lookup **basename**, not `szElfPath`. `elf_probe` ET_EXEC/ET_DYN; reject ET_REL / `.ko` / vermagic. Skip second **class** host if class-owner slot held. **Prove `ddi_host` inventory — does not take 8168 class OPEN.** `keep_live` only EMBED. Dual DoD OPEN. |

### PR7 — `.udi` parser (BLOCKED)

| | |
|--|--|
| **Title** | (blocked) `.udi` parse |
| **Files** | TBD after operator OQ1 |
| **Depends** | Operator 2026-09-16: **not required for v1**. Later if wanted; PR6b if kernel parser needs blob bytes |
| **Description** | Do **not** implement from this draft. Not needed to retire `rtl8168_udx` or run UDX. If kernel later: 4 KiB / 32 keys / basename charset / ignore `license=`. Dual DoD OPEN. |

### PR8 — Linux-shaped aliases (do not overclaim)

| | |
|--|--|
| **Title** | libudx: pci_iomap, dma_map_sg, pci_alloc_irq_vectors (1-vector) |
| **Files** | `user/udx/include/udx/{pci,dma,irq}.h` + src |
| **Depends** | PR3, PR5 |
| **Description** | Aliases. **Not** an SDK that compiles `r8169.c`. CFG walk = door CFG_READ, not soft type-0 blob. Dual DoD OPEN. |

### PR9 — GJ SDK pack (headers + `user.ld` + libs)

| | |
|--|--|
| **Title** | pack: UDX SDK = include/udx + libudx.a + libgj + user.ld |
| **Files** | `scripts/stage-udx-drivers.sh` or pack notes in existing stage; **not** `install-hwtest-usb.sh` |
| **Depends** | PR6a recommended (ESP already has driver bins) |
| **Description** | Document GJ-targeted static ELF at `0x4000000`, no host libc. No GPL source. Dual DoD OPEN. No flash. |

### PR10 — User-disk copy script (after real load path)

| | |
|--|--|
| **Title** | scripts: copy userspace driver ELF+.udi onto ESP drivers/ (pack only) |
| **Files** | new `scripts/install-udx-driver.sh` or extend `stage-udx-drivers.sh`. **Not** `install-hwtest-usb.sh`. |
| **Depends** | PR6b |
| **Description** | Operator copies a **self-built GJ static ELF**. No GPL in git. No flash. Dual DoD OPEN. |

### PR11 — USB URB/HCD shape (later; Dual DoD A OPEN)

| | |
|--|--|
| **Title** | libudx: URB/HCD shape (RS-off) |
| **Files** | new `user/udx/include/udx/usb.h` + src; **not** RS-on in `xhci_udx.c` |
| **Depends** | PR8 |
| **Description** | Scratchpad ≠ Dual DoD A close. Never `USBCMD.RS=1` unless operator names it. |

### PR12 — BDF-keyed MSI-X program (later)

| | |
|--|--|
| **Title** | pci_msix: program table for OPEN handle BDF only |
| **Files** | `kernel/drv/pci_msix.c` (new helper, **not** `program_first`); `ddi_door.c` after other ddi_door PRs |
| **Depends** | PR5 |
| **Description** | Never `8086:a12f`. Never all-device Command 0x6. Dual DoD A OPEN. |

### PR13 — Net-inject confinement (later)

| | |
|--|--|
| **Title** | net_door: READY/INJECT require exclusive DDI handle or CNode right |
| **Files** | `kernel/net/net_door.c` (one writer) |
| **Depends** | PR2a |
| **Description** | Until this lands, document ungated NR 480 (KD-15). Dual DoD OPEN. |

---

## Open Questions

### Operator answers 2026-09-16

These are **final**.

**Q1 — Who starts which ELF for PCI `10ec:8168`?**  
(Was phrased as “who is product devmgr.” That did **not** mean invent a Solaris device-manager daemon.)

- **Closed.** Kernel DDI **SCAN** lists PCI devices. The **boot catalog** in `spawn.c` names first-party hosts — that is v1 “who to start.”
- A userspace **devmgr server** and a **`.udi` parser** stay **blocked / later**. They are **not required** to retire `rtl8168_udx` or to run UDX.
- **v1 does not depend on a new policy process.** See KD-16.

**Q2 — Retire in-tree `rtl8168_udx` now?**  
- **Closed: yes.** It is **not** the product NIC hop. Do not launch it (default). Do not deepen ChipCmd/FOVW/TNPDS. Do not delete 10k lines in this doc drop. Until a Linux-shaped userspace NIC ELF exists, **nobody programs 8168 BAR**. Dual DoD B **OPEN**. `ddi_host` must not become that writer. `xhci_udx` is **not** retired. T0 **virtio-net**. See KD-5.

**Q3 — What is “M-adapter”?**  
- **Closed in plain language (KD-11, operator lock this conversation 2026-09-16).** Linux `r8169.c` calls Linux kernel APIs. `libudx` uses different names. The adapter is knano-written **`user/udx/include/linux/*.h`** wrapping `udx_*` / DDI, shipped as SDK. Headers are **compile-time**. **Not** “user glue on their disk” as the only path. **Not** a script that generates headers when someone tries to load a Linux kernel driver. Load of `.ko` into the GJ kernel remains **G-AC-1** forbidden. **Load** = spawn of a userspace ELF built against those headers. Optional later: make-time map check or `gj-driver-cc` — **not** `insmod`. knano does **not** import `r8169.c`.

### Other items (already closed)

1. **Per-host Notification vs badge bits.** M-shim = badge-per-handle (KD-8). Full mint later. Not blocking v1.
2. **Persist filesystem at boot.** **Closed: no ext4 in TCB.** M-load = UEFI SimpleFS snapshot of ESP `drivers/` (KD-4).
3. **SDK distribution.** Closed as KD-13: GJ static `user.ld` + libs, not glibc.
4. **Exclusive OPEN.** **Closed: KD-14 class-owner.** 8168 class slot **vacant**. `ddi_host` never class owner. `xhci_udx` owns a12f.

---

## Risks

| Risk | Severity | Mitigation |
|------|----------|------------|
| Honesty PR treated as Dual DoD close | **P0** | Every PR repeats OPEN; no stamp |
| Persist/ext4 reader attempted | **P0** | KD-4; vfs_door is vfs_ram; no ext4 |
| Untrusted ELF before Phase-A | **P0** | PR6a/PR6b depend on PR2c |
| Dual NIC writers | **P0** | Vacant 8168 class slot; `ddi_host` never ChipCmd; skip second class host |
| `keep_live` ghost BM | **P0** | `u8HostSrc`; name `strstr` must not imply `refuse_kill` |
| Mechanical 103→483 | **P1** | PR1c inventory only |
| Growing UDX toward Linux headers | **P1** | M-shim named `udx_*`; adapter is compile-time knano `linux/*.h`, not load-time codegen / insmod |
| `.ko` in `drivers/` or spawn from `linux-drivers/` | **P1** | Path allowlist; ET_REL / vermagic reject |
| Two writers on `rtl8168_udx.c` | **P1** | **Forbidden**; hop retired; do not deepen; spawn skip is `spawn.c` not that file |
| Two writers on `ddi_door.c` | **P1** | Serialize PR2a → PR2c → PR5 (`Depends: PR2c`) |
| libudx treated as inject enforcement | **P1** | KD-15 |
| `pci_msix_program_first` on xHCI | **P0** | Do not call; PR12 BDF-keyed later |

---

## References

- Operator lock 2026-09-15: user-disk GPL userspace ELF in policy; `.ko` in kernel forbidden; stop in-tree 8168 rewrite.
- Operator answers 2026-09-16: who-starts-ELF = SCAN + boot catalog (no new daemon); **retire `rtl8168_udx` as product NIC hop** (do not launch); adapter = knano `user/udx/include/linux/*.h` wrapping `udx_*`/DDI (SDK; compile-time; load = spawn ELF, not insmod).
- `AGENTS.md` — G-AC-1, Dual DoD A/B OPEN, fly stamp, vendor-license (do not edit unless operator accepts).
- `docs/DESIGN_SPEC_COMPLETE.md` §12–13 — “Import GPL **source**” / “Load Linux `.ko`” = TCB / in-kernel, not userspace ELF.
- `docs/SECURITY_CORE_DESIGN.md` — death=cleanup; IRQ/MMIO/IOMMU windows.
- `docs/CAP_ADDRESSING.md` — Scheme A slot+gen.
- `kernel/include/gj/syscall.h:48–59,196–205` — private band 480–486; DDI 483.
- `kernel/syscall/dispatch.c:933–983` — always-native private band.
- `kernel/syscall/native.c:151,898–920,3469` — stale 103 vs live `case GJ_SYS_DDI`.
- `kernel/include/gj/cap.h:133–149,181–183,388–413` — FRAME/IRQ/NOTIF exist; DMA window ordinal does not; `product_ready()` 0.
- `kernel/drv/ddi_door.c:163,2514–2516,4596–4600,4615–4623,4786–4800,4940–5013` — Command MSE|BME, MAP_BAR UC, live CFG_READ, CLOSE no unmap.
- `kernel/include/gj/vmm.h:201,233,300–301` — active-CR3 unmap; no user-device range unmap.
- `kernel/proc/process.c:12–15,37–52,2093–2191` — H3 order; `keep_live` **name `strstr`**.
- `kernel/include/gj/boot_info.h:47–48,91–104,150–179` — version 1; `u64SoftMedia*` is `.ko`; non-breaking tail pattern.
- `kernel/include/gj/iommu.h:132–135` — `iommu_window_revoke` per BDF.
- `kernel/include/gj/error.h:89,106` — `GJ_ERR_BUSY` ownership conflict.
- `kernel/net/net_door.c:470,2933–3044` — global `g_fUdxReady`.
- `kernel/drv/pci_msix.c:2205–2274` — all-device enable/program + Command 0x6.
- `kernel/boot/uefi_stub.c:1791–1822` — LoadFile `r8169.ko` leftover.
- `kernel/include/gj/vfs_door.h:89–98` — OPEN/READFD = vfs_ram ops 12/14.
- `kernel/proc/spawn.c:276–293,1007–1039` — catalog + embed.
- `user/init/user.ld:9–13` — `_start` at `0x4000000`.
- `user/libcgj/src/dlfcn.c:32–38` — `dlopen` fail-closed.
- `user/udx/src/core.c:1398–1407,1573` — NOTIFY_WAIT skip; `udx_irq_dispatch`.
- `third_party/PROVENANCE.md` — vendor folder law.

---

## Revision Summary

- **2026-09-15** — Initial draft from operator lock + tree evidence.
- **2026-09-15 rev 2** — Review 4e3a4a49: persist = UEFI ESP SimpleFS snapshot (not vfs_door/ext4); exclusive OPEN + Phase-A **before** untrusted ELF; M-shim wrap ≠ `r8169` host; net-inject honest global NR 480; `keep_live` split; kernel Command ≠ class registers; SDK = `user.ld` 0x4000000; PR1 split off `native.c` 103 minefield; no `rtl8168_udx.c` in wrap PR; DMA no new ordinal; `.udi` blocked on operator. Dual DoD A/B **OPEN**. No stamp. No flash. No `USBCMD.RS=1`.
- **2026-09-15 rev 3** — Re-review: **KD-14 class-owner exclusive** (`GJ_ERR_BUSY`); `ddi_host` inventory OPEN does not steal 8168 so catalog order still binds `rtl8168_udx`. **`u8HostSrc`** for `keep_live` (name `strstr` must not imply refuse_kill). **PR3 keeps `dma.h` prototype** (xhci includes only `udx.h`). **M-load boot_info `aUdxHost[3]`** distinct from `r8169.ko` soft media; PR6a/PR6b split. Phase-A uses **`iommu_window_revoke`**, no identity-SLPT punch; a12f no Command. KD-1 spawn vs persist **store**. PR5 **Depends: PR2c**. Dual DoD A/B **OPEN**.
- **2026-09-16 rev 4** — Operator answers: (Q1) who starts which ELF = DDI SCAN + boot catalog; **no new devmgr process**; `.udi` blocked/later, not required for v1. (Q2) **`rtl8168_udx` retired as product NIC hop** — do not launch (`GJ_RTL8168_UDX_LAUNCH=0`); do not deepen ChipCmd; do not delete 10k lines here; 8168 BAR **unprogrammed**; Dual DoD B OPEN; `ddi_host` not the writer; `xhci_udx` not retired; T0 virtio-net. (Q3) adapter = **user glue** (name-shim or thin `probe`); knano ships SDK only. Dual DoD A/B **OPEN**. No stamp. No flash. No `USBCMD.RS=1`.
- **2026-09-16 rev 5** — Operator lock this conversation: knano **writes** `user/udx/include/linux/*.h` wrapping `udx_*`/DDI — that **is** the adapter, shipped as SDK. Not “user glue on their disk” as the only path. Headers **compile-time**; no load-time header generator. `.ko` into GJ kernel remains **G-AC-1**. Load = spawn of a userspace ELF built against those headers. Optional later: make-time map check / `gj-driver-cc`, not `insmod`. Dual DoD A/B **OPEN**. No stamp. No flash. No `USBCMD.RS=1`.
