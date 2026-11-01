# Hardware test — operator pack

> ARCHIVE (2026-11-01): fly records for 0.1.482 onward live in docs/FLYLOG.md.
> Do not append new fly sections here. make flylog-check enforces the new law.

## Archived cut — **v0.1.481** · PHY poll after cold autoneg (not the current fly)

**0.1.481.** **0.1.480** glass (`~/Pictures/20261023_232444929.JPG`) was `STATUS (STATIC) V0.1.480` with hold 4 `UDX INJ=0 TX=0 LNK=0` and TCP counters at zero. That line is the spawn placeholder. r8169 waited about 3 s for autoneg and then stopped reading the PHY. This cut keeps reading it and rewrites hold 4 `lnk=` when the bit changes. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved. ESP `drivers/rtl8168_udx` stays **SKIP**. NIC object is `drivers/r8169_udx`. Pack proof = extracted ESP GPT p1 @ 1 MiB. Flash is human. Tester `10.200.125.214` had no route while this image was built (the laptop is on GreenJade).

**0.1.481 pack** (`build/greenjade-hwtest.img` 2.0 GiB). Extracted ESP **MATCH** vs `build/`:

| Object | SHA-256 |
|--------|---------|
| `KERNEL.ELF` / `build/greenjade.elf` | `eb25e29feb77914b3788b3bc54ea193dccc59eff0065e7ea17f8a07310ad1a24` |
| `drivers/r8169_udx` | `9fc78b24c811be33565d2837d0d14a731e73b0049a8e91276ee36af777963158` |
| `drivers/xhci_udx` | `5b94a4edab7a2368c034f5f871a4b28856b91a6d273891bfac257e513123ab3c` |
| `rootfs-full/bin/sh` / `dash.elf` | `b14d6820886ad5b57a8f59c4123f8c184dc9eaeb95f3f55b267c0d56de6f622a` |

Panel `STATUS (static) v0.1.481`. **Not DUT flash.** Score hold 4 for `lnk=1`. `lnk=0` after a minute with the cable in is still no link. Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.480** · hardware-test image (glass LNK=0)

Panel `STATUS (STATIC) V0.1.480`. Hold 4 `UDX INJ=0 TX=0 LNK=0`. TCP22 all zero. xHCI `RS=0`. Dual DoD **A/B OPEN**. Kernel `e8f2a6d6…`.

## Prior fly — **v0.1.303** · debug · hardware debug pack (login OPEN)

**0.1.303.** Operator-named hardware debug pack of the 0.1.302 tree: kmain skip `rtl8168_udx` (`GJ_RTL8168_UDX_LAUNCH=0`), Linux-named UDX headers, libudx netdev wrap. 8168 BAR unprogrammed. T0 virtio-net. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved. Pack proof = extracted ESP GPT p1 @ 1 MiB, not `build/esp`. Flash is human. Skip `nc` on `:22`. Score after flash: glass `v0.1.303` / `main: rtl8168_udx skip` / `sshd: live` `0x4000000` / ping **10.200.125.50** only if linkok. skip/sshd/pack ≠ login.

**0.1.303 pack** (`build/greenjade-hwtest.img` 2.0 GiB, mtime 2026-09-16 11:01). Extracted ESP **MATCH** vs `build/`:

| Object | SHA-256 |
|--------|---------|
| `KERNEL.ELF` / `build/greenjade.elf` | `6f897f984b6795dbf4f95a86a4e3cd6630a734aebeb9c27d10cafd23709dcd9f` |
| `drivers/rtl8168_udx` | `44bb38881612701c0370a55b8892daa5c625487dc9562fb532c2bd75f52fbcad` |
| `drivers/xhci_udx` | `f83236262815e5c56201a1b7321b8c70a60a2da125beafc6f283f70c142074c9` |
| `rootfs-full/bin/sh` / `dash.elf` | `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` |
| `user/sshd.elf` / OpenSSH DUT | `b2963b67b7360ca1fd38a875415422a4df91653c3aff81f339237db3cba9c407` |

Panel `STATUS (static) v0.1.303`. **Not DUT flash.** Dual DoD **A/B OPEN**.

**0.1.303 DUT glass** (`~/Pictures/20260916_114509.JPG`, PHOTO 3 4 9): title **`STATUS (STATIC) V0.1.303`**. Hold **1** `M0 OK`. Hold **2** `TE MODE=HW TES=1 TT=ML SLPT=1 RDY BUS3 IO16`. Hold **3** `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold **4** **`UDX RTL MISS`** (kmain skip; never overwrote miss-first pin with `inj=`). Hold **7** `IP 10.200.125.50 :22` (STATUS pin, not L3). Hold **8** `DOD A=OPEN B=OPEN`. Hold **9** `TCP22 SYN=0 EST=0 ACK=0 ACC=0 RTX=0 ID=0 SK=0`. No `FAULT PINNED`. No `USER KILL`.

**0.1.303 host (this turn · 10.200.125.103 `enp7s0`):** ping **10.200.125.50** **0/2**. arping **0/3**. neigh **FAILED**. DUT MAC `2c:56:dc:0b:6a:13` **absent**. UDP :7 timeout. UDP :9 klog **0 B**. Empty fast log matches hold4 **RTL MISS**: nobody programs 8168 BAR. Hold7 IP pin ≠ ARP/ping. **Not Dual DoD B.** Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved.

**0.1.303 VFIO** (tree ELF `946201cf…` empty rtl embed, QEMU pid **6207**, serial **127793 B**, `sudo -n` systemd-run `gj-vfio`): `vfio-pci,host=0000:03:00.0,x-no-mmap=on` **no** guest virtio-net. `version=0.1.303` MATCH. `main: rtl8168_udx skip`. **no** rtl live-elf. `xhci_udx` live. `sshd: live` `0x4000000`. `net_l2: backend=none (UDX)`. Ping **10.200.125.50** **0/2**. WiFi `.214` stayed UP. **Not Dual DoD B.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.302** · debug · kmain skip rtl8168_udx live-elf (login OPEN)

**0.1.302.** vs 301 VFIO: `spawn.c` skip never ran because `main_udx_linux_elf_spawn` mints rtl before `process_spawn_host_launch`. kmain now skips that mint when `GJ_RTL8168_UDX_LAUNCH=0`. 8168 BAR unprogrammed. T0 virtio-net. Linux-named `user/udx/include/linux/*.h` + libudx netdev wrap (ops 28–31) in tree. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved. VFIO QEMU. Monitor **`quit`**. Skip `nc` on `:22`. Score: `version=0.1.302` / `main: rtl8168_udx skip` / no `udx: live elf name=rtl8168_udx` / `sshd: live` / ping **10.200.125.50** only if linkok. skip/sshd ≠ login.

**0.1.302 VFIO** (ELF `438fba56…`, QEMU pid **26381**, serial **131419 B**, stopped_how=**quit**): `version=0.1.302` MATCH. `main: rtl8168_udx skip GJ_RTL8168_UDX_LAUNCH=0 Dual_DoD_B=OPEN` present. **no** `udx: live elf name=rtl8168_udx`. `xhci_udx` live elf present. `sshd: live OpenSSH` `entry=0x4000000`. `net_l2: backend=virtio ip=10.0.2.15`. program PASS / linkok **absent**. Ping **skipped**. **Not DUT flash.** Dual DoD **A/B OPEN**. VFIO skip + T0 sshd ≠ interactive SSH login on **10.200.125.50**.

## Prior fly — **v0.1.301** · debug · spawn.c skip only (login OPEN)

**0.1.301.** Linux-named UDX headers + libudx netdev wrap + `spawn.c` skip. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved. VFIO QEMU. Monitor **`quit`**. Skip `nc` on `:22`.

**0.1.301 VFIO** (ELF `eb9190e3…`, QEMU pid **26043**, serial **124752 B**): `version=0.1.301` MATCH. `sshd: live` present. spawn skip **ABSENT**. `udx: live elf name=rtl8168_udx` **PRESENT** (kmain `main_udx_linux_elf_spawn` bypass). `backend=virtio ip=10.0.2.15`. program PASS / linkok absent. Ping skipped. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.300** · debug · READY apply_l2 + park program retry (login OPEN)

**0.1.300.** vs 299 VFIO: rtl ran, glass `INJ=0 TX=0 LNK=1`, STATUS IP **10.0.2.15**, ping **0/3**. kmain never returns so main apply_l2 never re-pins lab IP. `ETH_UDX_READY` now calls `net_eth_apply_l2_identity`. Park retries `program_try` once if OwnHandoff=0 so l2_poll can Own. Hang-cap: no third GARP / unique-MSS / post-LNK TNPDS / idle-skip. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved. VFIO QEMU. Monitor **`quit`**. Skip `nc` on `:22`. Score: glass `v0.1.300` hold4 TX/INJ/LNK / IP 10.200.125.50 / ping **10.200.125.50**. TX=/ping ≠ login.

**0.1.300 VFIO** (ELF `ea1691ba…`, QEMU pid **24635**, serial **124752 B**): `version=0.1.300` MATCH. `sshd: live` present. `after sshd yield` ABSENT. Glass **`INJ=0 TX=0 LNK=1`**. STATUS IP **10.0.2.15**. Ping **0/3** ARP FAILED. Same glass as 299. Hang-cap: stop stacking READY apply_l2 / park program retry. Guest still has **virtio-net user** so `net_l2_tx` never enqueues UDX. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.299** · debug · yield-after-sshd + rst no posted read (login OPEN)

**0.1.299.** vs 297/298: pre-sshd yields never scheduled rtl (kmain beat DRIVER; last `netstackd: live`). Restore 296 order: mint sshd then 8 yields (empty-waiter prefers rtl). Skip ChipCmd posted reads in `rst_self_clear` (x-no-mmap hang). `udx_printk` FAIL-gate: no `rtl8168_udx:` PASS lines. Hang-cap: no GARP / unique-MSS / post-LNK TNPDS / idle-skip / thread.c pick restack. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved. VFIO QEMU. Monitor **`quit`**. Skip `nc` on `:22`. Score: `version=0.1.299` / last line vs `after sshd yield` / glass hold4 / ping **10.200.125.50** if linkok. PASS/TX= ≠ login.

**0.1.299 VFIO** (ELF `4e57f4f2…`, QEMU pid **23581**, serial **124751 B**): `version=0.1.299` MATCH. `sshd: live` present. `after sshd yield` **ABSENT** (kmain did not return; rtl holds CPU). Glass title **v0.1.299**. Hold4 **`UDX INJ=0 TX=0 LNK=1`** (mint was lnk=0; `_start` ran). STATUS IP **10.0.2.15** (not lab .50). Host ping **0/3** ARP FAILED from `.214`. No `nc`/ssh `:22`. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.298** · debug · pre-sshd rtl beats kmain (login OPEN)

**0.1.298.** vs 297 VFIO: 8 yields before sshd were no-ops (`pick_next` kmain beats DRIVER UDX). `after sshd yield` present, **no** `rtl8168_udx:` userspace, last `netstackd: live`. Pre-sshd: rtl UDX over kmain; kmain still beats xhci. Keep 296 observe + 297 yield-before-sshd. Hang-cap: no GARP / unique-MSS / post-LNK TNPDS / sshd donate / idle-skip flip. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved. VFIO QEMU. Monitor **`quit`**. Skip `nc` on `:22`. Score: `version=0.1.298` / `freestanding main` / `product program` / ping **10.200.125.50**. PASS ≠ login.

**0.1.298 VFIO** (ELF `e13d670a…`, QEMU pid **22652**, serial **125577 B**): `version=0.1.298` MATCH. `after sshd yield n=8` present. `sshd: live` present. **`rtl8168_udx:` userspace 0**. **PASS absent**. last `netstackd: live elf` — **same last line and size as 297**. Hang-cap: stop stacking pre-sshd pick on thread.c. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.297** · debug · yield rtl before sshd tag (login OPEN)

**0.1.297.** vs 296 VFIO: last `sshd: live`, `product program PASS` absent, `after sshd yield` missing. Cause: sshd tag skipped kmain so post-sshd 8 yields never returned. Move short-yield **before** `main_openssh_sshd_spawn`. Keep 296 l2_poll observe. Hang-cap: do not stack GARP / unique-MSS / post-LNK TNPDS / sshd donate / more rtl observe. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved. VFIO QEMU. Monitor **`quit`**. Skip `nc` on `:22`. Score: `version=0.1.297` / `product program PASS` / `after sshd yield` / ping **10.200.125.50**. PASS/TX= ≠ login.

**0.1.297 VFIO** (ELF `d056f23b…`, QEMU pid **21617**, serial **125577 B**): `version=0.1.297` MATCH. `kmain: after sshd yield n=8` **present**. `sshd: live` present. **`product program PASS` absent** (no `rtl8168_udx:` userspace line). last `netstackd: live elf`. Pre-sshd kmain still beats DRIVER UDX so the 8 yields were no-ops. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.296** · debug · restore l2_poll observe (login OPEN)

**0.1.296.** vs 295 DUT: 291 VFIO `#if 0` l2_poll PHYSTATUS/ChipCmd/ISR/FOVW skip had shipped to silicon. Restore observe; keep TX Own. Hang-cap: do not stack GARP / unique-MSS / post-LNK TNPDS / sshd donate this cut. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved. VFIO QEMU. Monitor **`quit`**. Skip `nc` on `:22`. Score: glass `v0.1.296` / `product phy link` / ping **10.200.125.50**. TX=/EST/ACC ≠ login.

**0.1.296 VFIO** (ELF `b67f1556…`): boot1 QEMU pid **19352** serial **124856 B**; boot2 pid **20800** serial **124752 B**. Both: `main: image version=0.1.296` MATCH, last `sshd: live OpenSSH` `entry=0x4000000`, **`product program PASS` absent**, linkok absent, ping **skipped**. Hang-cap last-line same; ping class not taken (no linkok). Observe restore did not reach program PASS on VFIO x-no-mmap. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.295** · debug · hardware debug pack (login OPEN)

**0.1.295 DUT glass** (`docs/20260915_154027.JPG`, PHOTO 3 4 9, **no fast log**): title **`STATUS (STATIC) V0.1.295`**. Hold **4** **`INJ=0 TX=2 LNK=1`**. **`RST=1 MDIO=1 LNK=1 BAR=2`**. Hold **9** **`TCP22 SYN=0 EST=0 ACK=0 ACC=0 RTX=0 ID=0 SK=0`**. Hold **3** xHCI **`PASS RS=0 IMAN=1 IRQ-PASS CCS=1`**. **`DOD A=OPEN B=OPEN`**. STATE `GOP UP`. Idle after reboot (prior 13:46 still `INJ=1696 TX=19 EST=1 ACC=2`). This host ping **0/3** ARP FAILED. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved.

Prior 13:46 (`docs/20260915_134630.JPG`): **`INJ=1696 TX=19 LNK=1`** **`TCP22 EST=1 ACK=7 ACC=2 ID=3 SK=1`**. Host after banner/`ssh`: ping **0/3**. EST/ACC ≠ login.

Skip `nc` on `:22`. Dual DoD B **OPEN** until host **interactive SSH login**.

## Prior fly — **v0.1.294** · debug · TNPDS/RDSAR + BM CFG after LNK (login OPEN)

**0.1.294 VFIO** (ELF `268db1c1…`, QEMU pid 57959, serial 121201 B): last `sshd: live OpenSSH`. Glass **TX=2 LNK=1 INJ=0** (same as 293). ping **0/3**. TNPDS/BM CFG after LNK did not move INJ/ping. Hang-cap 293-294 same glass. Stop stacking post-LNK TNPDS/CFG on rtl. **Not DUT flash.** Dual DoD **A/B OPEN**.

Skip `nc` on `:22`. Dual DoD B **OPEN** until host **interactive SSH login**.

## Prior fly — **v0.1.293** · debug · second GARP after LNK; TE|RE kick (login OPEN)

**0.1.293 VFIO** (ELF `3d37f4d2…`, QEMU pid 56373, serial 121201 B): last `sshd: live OpenSSH`. Glass **TX=2 LNK=1 INJ=0**. ping **0/3**, `ip neigh` FAILED. Second GARP Own landed (TX 1→2). **Not DUT flash.** Dual DoD **A/B OPEN**.

Skip `nc` on `:22`. Dual DoD B **OPEN** until host **interactive SSH login**.

## Prior fly — **v0.1.292** · debug · RX reclaim after TX; PHYSTATUS after TX pin (login OPEN)

**0.1.292 VFIO** (ELF `b92af8b3…`, QEMU pid 55206, serial 121201 B): last `sshd: live OpenSSH`. Glass **TX=1 LNK=1 INJ=0**. ping **0/3**. PHYSTATUS after TX pin did not hang. **Not DUT flash.** Dual DoD **A/B OPEN**.

Skip `nc` on `:22`. Dual DoD B **OPEN** until host **interactive SSH login**.

## Prior fly — **v0.1.291** · debug · skip l2_poll observe MMIO (login OPEN)

**0.1.291 VFIO** (ELF `99f835bc…`, QEMU pid 53607, serial 121241 B): last `net_eth: ARP announce soft PASS (once)`. Glass **TX=1 INJ=0 LNK=0**. ping **0/3**. `after sshd yield` missing. Hang-cap 282-290 last=sshd **moved**. **Not DUT flash.** Dual DoD **A/B OPEN**.

Skip `nc` on `:22`. Dual DoD B **OPEN** until host **interactive SSH login**.

## Prior fly — **v0.1.290** · debug · skip TNPDS/ChipCmd posted reads (login OPEN)

**0.1.290.** vs 282-289 hang-cap (last serial `sshd: live OpenSSH`, 121184 B): kmain yields 8 after sshd so rtl `program_try` runs. Skip TNPDS/RDSAR/ChipCmd/TCR/RCR posted reads after grant (VFIO x-no-mmap). Keep the writes. rtl **CHANGED**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: glass `v0.1.290` hold4 `tx>=1` / `ARP announce` / ping **10.200.125.50**. TX= ≠ login. **0.2.0** reserved. VFIO QEMU. Monitor **`quit`**.

Skip `nc` on `:22`. Dual DoD B **OPEN** until host **interactive SSH login**.

## Prior fly — **v0.1.289** · debug · skip wbinvd before te_disarm (login OPEN)

**0.1.289 VFIO** (ELF `50087ef2…`, QEMU pid 50279, one kmain, 121184 B): last still `sshd: live OpenSSH`. ping **0/3**. Hang-cap 282-289. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.288** · debug · te_disarm no GSTS wait (login OPEN)

**0.1.288 VFIO** (ELF `fdba7428…`, QEMU pid 49566, one kmain, 121184 B): last still `sshd: live OpenSSH`. GSTS skip did not unstall. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.287** · debug · skip irq_bind_try after hold2 (login OPEN)

**0.1.287 VFIO** (ELF `5ebbcbfb…`, QEMU pid 49126, one kmain, 121184 B): last still `sshd: live OpenSSH`. ping **0/3**. irq_bind skip did not unstall. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.286** · debug · skip second te_disarm GSTS wait (login OPEN)

**0.1.286 VFIO** (ELF `d1972367…`, QEMU pid 48719, one kmain, 121184 B): last still `sshd: live OpenSSH`. ping not scored this row. Second te_disarm skip did not unstall. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.285** · debug · skip 9346 MMIO (login OPEN)

**0.1.285 VFIO** (ELF `0e4ceb44…`, QEMU pid 48265, one kmain, 121184 B): last still `sshd: live OpenSSH`. ping **0/3**. 9346 skip no reset. Hang is before 9346 after hold2. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.284** · debug · kprintf GOP off when COM1 live (login OPEN)

**0.1.284 VFIO** (ELF `37d4ba6c…`, one kmain, 121184 B same as 283): last still `sshd: live OpenSSH`. ping **0/3**. GOP-off did not grow serial — hang is after that kprintf returns. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.283** · debug · skip observe MMIO after TE_DISARM (login OPEN)

**0.1.283 VFIO** (ELF `e90ab5c9…`, QEMU pid 46840, one kmain, 121184 B): last serial still `sshd: live OpenSSH`. Glass **`STATUS (STATIC) V0.1.283`**. Hold **2** `TE_DISARM`. Hold **4** `INJ=0 TX=0 LNK=1`. ping **0/3**. Hang-cap 2 vs 282. Stop rtl observe/IMR. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.282** · debug · window cap kprintf_inv (login OPEN)

**0.1.282 VFIO** (ELF `d781606a…`, QEMU pid 46341, one kmain, 121181 B): last serial `sshd: live OpenSSH`. Glass **`STATUS (STATIC) V0.1.282`**. Hold **2** `TE_DISARM`. Hold **4** `INJ=0 TX=0 LNK=1`. ping **0/3**. Hang after te_disarm on observe MMIO. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.281** · debug · udx_printk FAIL-gate case-sensitive (login OPEN)

**0.1.281 VFIO** (ELF `d32abba5…`, QEMU pid 45882, one kmain, 123695 B): last serial `iommu: window cap soft update`. ping **0/3**. Grant PASS silenced. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.280** · debug · ring map notes kprintf_inv (login OPEN)

**0.1.280 VFIO** (ELF `93cb5c6d…`, QEMU pid 45432, one kmain, 125098 B): last serial `rtl8168_udx: product own_handoff iommu_grant result=PASS` (`fail_n` leaked FAIL-gate). ping **0/3**. Ring map notes inv moved last line. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.279** · debug · skip IMR MMIO after TE_DISARM (login OPEN)

**0.1.279 VFIO** (ELF `8e5d2aa1…`, QEMU pid 44925, one kmain): last serial still `net_door: ring map notes` (126720 B). ping **0/3**. Hang-cap 2 vs 278. IMR skip did not unstall. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.278** · debug · op7 bus3_te kprintf_inv (login OPEN)

**0.1.278 VFIO** (ELF `1d711e8c…`, QEMU pid 44262, one kmain): last serial `net_door: ring map notes` (126720 B). Glass **`STATUS (STATIC) V0.1.278`**. Hold **2** `TE_DISARM`. Hold **4** `INJ=0 TX=0 LNK=1`. ping **0/3**. GOP of last line painted — hang after te_disarm on IMR MMIO. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.277** · debug · te_disarm kprintf_inv so park runs (login OPEN)

**0.1.277.** vs 276 VFIO (ELF `441911da…`, two kmain, glass `INJ=0 TX=0 LNK=1`, ping **0/3**): early `return 1` after te_disarm reset the guest. Restore IMR path. `kprintf_inv` op8/op9 + TE disarm PASS/hold2 (GOP stall after serial). irq_bind still no DDI syscall. rtl + iommu_vtd + native **CHANGED**. net_door PULL apply_l2 kept. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: glass `v0.1.277` hold4 `tx>=1` / `ARP announce` / ping **10.200.125.50**. TX= ≠ login. **0.2.0** reserved. VFIO QEMU. Monitor **`quit`**.

GOP dash isolate stays. Skip `nc` on `:22`.

| Hold | Expect (277) |
|------|--------|
| title | `STATUS (static) v0.1.277` |
| 4 | `tx>=1` (276 was `INJ=0 TX=0 LNK=1`) |
| 8 | `DoD A=OPEN B=OPEN` |

Soft≠product. Dual DoD B **OPEN** until host **interactive SSH login**.

## Prior fly — **v0.1.276** · debug · return to park right after te_disarm (login OPEN)

**0.1.276.** vs 275 VFIO (ELF `4618b5f4…`, serial last still `te_disarm result=1`, 127388 B same as 274, ping **0/3**): skip irq_bind did not help; hang is IMR/9346 MMIO after op9. Return 1 immediately after te_disarm (TE|RE already armed). rtl **CHANGED**. net_door PULL apply_l2 kept. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: glass `v0.1.276` hold4 `tx>=1` / `ARP announce` / ping **10.200.125.50**. TX= ≠ login. **0.2.0** reserved. VFIO QEMU. Monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22`.

| Hold | Expect (276) |
|------|--------|
| title | `STATUS (static) v0.1.276` |
| 4 | `tx>=1` (275 was `INJ=0 TX=0 LNK=1`) |
| 8 | `DoD A=OPEN B=OPEN` |

Soft≠product. Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.276 VFIO VM (2026-09-15 · tester@10.200.125.214 · QEMU pid 42902 · ELF MATCH `441911da…`):** two `main: image version=0.1.276` in one serial (reset after te_disarm early-return). Glass **`STATUS (STATIC) V0.1.276`**. Hold **4** `UDX INJ=0 TX=0 LNK=1`. ping **0/3**. Early return after te_disarm is a reset, not park. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.275** · debug · skip irq_bind syscall so park runs (login OPEN)

**0.1.275.** vs 274 VFIO (ELF `6fcd007d…`, glass `V0.1.274` `INJ=0 TX=0 LNK=1`, serial last `te_disarm result=1`, ping **0/3**): `gj_ddi_irq_bind` after IMR never returned to park. Skip that syscall (`irq_bind=OPEN defer_park`); thr-poll `l2_poll` does not need Notification mint. rtl **CHANGED**. net_door PULL apply_l2 kept. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: glass `v0.1.275` hold4 `tx>=1` / `ARP announce` / ping **10.200.125.50**. TX= ≠ login. **0.2.0** reserved. VFIO QEMU. Monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (275 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.275` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE_DISARM` |
| 3 | `UDX xhci PASS rs=0` (VFIO: SKIP BIND ok) |
| 4 | live `UDX inj=` `tx=` `lnk=` (274 was `INJ=0 TX=0 LNK=1`; score `tx>=1`) |
| 7 | `IP 10.200.125.50 :22` |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN**. Dual DoD B **OPEN** until host **interactive SSH login**.

## Prior fly — **v0.1.274** · debug · irq_msix bind kprintf_inv (login OPEN)

**0.1.274.** vs 273 VFIO (ELF `c73e4675…`, glass `V0.1.273` `INJ=0 TX=0 LNK=1`, last log irq_msix `NOTIFY_WAIT`, ping **0/3**): dropped PASS udx_printk; stall moved to `irq_msix: soft user bind` kprintf. Those two bind lamps are now `kprintf_inv`. irq_msix **CHANGED**. rtl PASS drop kept. net_door PULL apply_l2 kept. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: glass `v0.1.274` hold4 `tx>=1` / `ARP announce` / ping **10.200.125.50**. TX= ≠ login. **0.2.0** reserved. VFIO QEMU this turn. Monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (274 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.274` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE_DISARM` |
| 3 | `UDX xhci PASS rs=0` (VFIO: SKIP BIND ok) |
| 4 | live `UDX inj=` `tx=` `lnk=` (273 was `INJ=0 TX=0 LNK=1`; score `tx>=1`) |
| 7 | `IP 10.200.125.50 :22` |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN**. Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.274 VFIO VM (2026-09-15 · tester@10.200.125.214 · QEMU pid 42099 · ELF MATCH `6fcd007d…`):** klog `main: image version=0.1.274` MATCH. No irq_msix user-bind kprintf (inv). Serial last `PLATFORM_INFO op9 te_disarm result=1`. Glass title **`STATUS (STATIC) V0.1.274`**. Hold **4** still `UDX INJ=0 TX=0 LNK=1`. No `ARP announce`. ping **0/3**. Park/PULL not proven. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.273** · debug · drop program PASS udx_printk FAIL-gate stall (login OPEN)

**0.1.273.** vs 272 VFIO (ELF `e54b1ec5…`, glass `V0.1.272` `INJ=0 TX=0 LNK=1`, last log `MAC ARMED`, ping **0/3**, hang cap **2** vs 271 same last line): `udx_printk` is FAIL-gated; `fail_closed=1` in the ~700B program PASS line leaked it to COM1/GOP and blocked park. Drop that lamp (PASS stays off log). rtl **CHANGED**. net_door PULL apply_l2 kept. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: glass `v0.1.273` hold4 `tx>=1` / kernel `ARP announce` / ping **10.200.125.50**. TX= / announce ≠ login. **0.2.0** reserved. This turn: laptop **VFIO QEMU** (not DUT flash). Stop QEMU with monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (273 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.273` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE_DISARM` |
| 3 | `UDX xhci PASS rs=0` (VFIO: SKIP BIND ok) |
| 4 | live `UDX inj=` `tx=` `lnk=` (272 was `INJ=0 TX=0 LNK=1`; score `tx>=1`) |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS-1). Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.273 VFIO VM (2026-09-15 · tester@10.200.125.214 · QEMU pid 41635 · ELF MATCH `c73e4675…`):** klog `main: image version=0.1.273` MATCH. No `product program PASS` (dropped). Serial last `irq_msix: soft user bind` rebind=1. Glass title **`STATUS (STATIC) V0.1.273`**. Hold **4** `UDX INJ=0 TX=0 LNK=1`. ping **0/3**. Park still not proven. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.272** · debug · no chain-residual printk after program PASS (login OPEN)

**0.1.272.** vs 271 VFIO (ELF `bafac191…`, `program PASS` `physt=0x85 linkok=0`, glass `INJ=0 TX=0 LNK=1`, last log `MAC ARMED. WIRE NEEDS LNK=1`, no announce, ping **0/3**): Cycle 2 PULL apply_l2 never ran because `product chain residual` `udx_printk` after PASS stalled GOP/UART (same class as omitted densify_obs). Drop that printk so park/`l2_poll`/PULL run. rtl **CHANGED** (stall lamp only). net_door PULL apply_l2 kept. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: announce from PULL / hold4 `tx>=1` / ping **10.200.125.50**. TX= / announce ≠ login. **0.2.0** reserved. This turn: laptop **VFIO QEMU** (not DUT flash). Stop QEMU with monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (272 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.272` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE_DISARM` |
| 3 | `UDX xhci PASS rs=0` (VFIO: SKIP BIND ok) |
| 4 | live `UDX inj=` `tx=` `lnk=` (271 was `INJ=0 TX=0 LNK=1`; score `tx>=1`) |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS-1). Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.272 VFIO VM (2026-09-15 · tester@10.200.125.214 · QEMU pid 40382 · ELF MATCH `e54b1ec5…`):** klog `main: image version=0.1.272` MATCH. Serial still ends `product program PASS` (134825 B, same class as 271). Glass title **`STATUS (STATIC) V0.1.272`**. Hold **4** `UDX INJ=0 TX=0 LNK=1`. Last log `MAC ARMED. WIRE NEEDS LNK=1`. ping **0/3**. Chain-residual drop did not unblock park. **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.271** · debug · ETH_TX_PULL apply_l2 when N==0 (login OPEN)

**0.1.271.** vs 270 VFIO (`ARP announce soft PASS`, glass `INJ=0 TX=0 LNK=1`, ping **0/3**, hang cap **2** vs 269): READY `apply_l2` consumed the net_eth once-flag before park PULL; copy FAULT dropped sole GARP. Stop **rtl**. Cycle 2: `net_door` apply_l2 from `ETH_TX_PULL` when `N==0`; do not drop `N==1` ARP on FAULT. net_door **CHANGED**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: glass hold4 `tx>=1` / announce from PULL / ping **10.200.125.50**. TX= / announce ≠ login. **0.2.0** reserved. This turn: laptop **VFIO QEMU** (not DUT flash). Stop QEMU with monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (271 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.271` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE_DISARM` |
| 3 | `UDX xhci PASS rs=0` (VFIO: SKIP BIND ok) |
| 4 | live `UDX inj=` `tx=` `lnk=` (270 was `INJ=0 TX=0 LNK=1`; score `tx>=1`) |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS-1). Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.271 VFIO VM (2026-09-15 · tester@10.200.125.214 · QEMU pid 38773 · ELF MATCH `bafac191…`):** klog `main: image version=0.1.271` MATCH. `product program PASS` `physt=0x85 linkok=0`. Glass title **`STATUS (STATIC) V0.1.271`**. Hold **4** `UDX INJ=0 TX=0 LNK=1`. Last log `MAC ARMED. WIRE NEEDS LNK=1` — no announce / no `product l2 poll TX`. ping **0/3**. PULL apply_l2 did not run (UART stall after PASS). **Not DUT flash.** Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.270** · debug · l2_poll program GARP Own (login OPEN)

**0.1.270.** vs 269 VFIO (`ARP announce soft PASS`, glass `INJ=0 TX=0 LNK=1`, ping **0/3**): enqueue worked; `u32TxPull` never incremented because `l2_poll` `tx_any_own` skip+break after CPU-zero stashed GARP in `aTxHold`. TX block: `hold_pull` first; do not break on stale OWN when `tx_pull==0`. rtl **CHANGED**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: glass hold4 `tx>=1` / `product l2 poll TX` / ping **10.200.125.50**. TX= / announce ≠ login. **0.2.0** reserved. This turn: laptop **VFIO QEMU** (not DUT flash). Stop QEMU with monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (270 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.270` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE_DISARM` |
| 3 | `UDX xhci PASS rs=0` (VFIO: SKIP BIND ok) |
| 4 | live `UDX inj=` `tx=` `lnk=` (269 was `INJ=0 TX=0 LNK=1`; score `tx>=1`) |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS-1). Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.270 VFIO VM (2026-09-15 · tester@10.200.125.214 · QEMU pid 38055 · ELF MATCH `784996e2…`):** klog `main: image version=0.1.270` MATCH. `ARP announce soft PASS (once)` `backend=udx` MAC `2c:56:dc:0b:6a:13`. Glass title **`STATUS (STATIC) V0.1.270`**. Hold **4** still `UDX INJ=0 TX=0 LNK=1`. No `product l2 poll TX`. ping **0/3**. Hang cap **2** vs 269 (same last line + tx=0). Stop rtl. **Not DUT flash.** Announce PASS ≠ TX DMA / login. Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.269** · debug · ARP announce at ETH_UDX_READY (login OPEN)

**0.1.269.** vs 268 VFIO (grant PASS, `TE_DISARM`, glass `INJ=0 TX=0 LNK=1`, ping **0/3**): kmain `net_eth_apply_l2_identity` announced SKIP (UDX not ready) and never ran again, so ETH_TX_PULL stayed empty (`tx=0` ≠ TX DMA fail). `net_door_udx_arm_soft` now calls apply_l2 so GARP enqueues after `ETH_UDX_READY`. net_door **CHANGED**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: hold4 `tx=` / `ARP announce` / ping **10.200.125.50**. Announce / tx= ≠ login. **0.2.0** reserved. This turn: laptop **VFIO QEMU** (not DUT flash). Stop QEMU with monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (269 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.269` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE_DISARM` |
| 3 | `UDX xhci PASS rs=0` (VFIO: SKIP BIND ok) |
| 4 | live `UDX inj=` `tx=` `lnk=` (268 was `INJ=0 TX=0 LNK=1`; score `tx>=1`) |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS-1). Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.269 VFIO VM (2026-09-15 · tester@10.200.125.214 · QEMU pid 37223 · monitor `quit` of 36893 then relaunch):** ELF `2402e6bde40ad776454fce97b2d46dc24c2fadbcfe949f72906fb26fe35217e4` MATCH. klog `main: image version=0.1.269` MATCH. `ARP announce soft PASS (once)` `backend=udx` MAC `2c:56:dc:0b:6a:13`. Glass title **`STATUS (STATIC) V0.1.269`**. Hold **4** still `UDX INJ=0 TX=0 LNK=1` (enqueue ≠ `u32TxPull`). PASS snapshot `physt=0x85 linkok=0` then glass `LNK=1`. ping **0/3**. **Not DUT flash.** Announce PASS ≠ TX DMA / login. Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.268** · debug · wbinvd + TE_DISARM after TE|RE (login OPEN)

**0.1.268.** vs 267 VFIO (`iommu_grant result=PASS grant_n=20 fail_n=0`; glass `INJ=0 TX=0 LNK=1`; ping **0/3**; `te=1 hw=0`; no FOVW so l2_poll never `te_disarm`; DUT **0.1.262** glass ended `TE_DISARM`): after TE|RE, `udx_dma_wbinvd` then `udx_dma_te_disarm` once. rtl **CHANGED**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: hold4 `inj=` `tx=` / `who-has` / ping **10.200.125.50**. Grant PASS / TE_DISARM ≠ login. **0.2.0** reserved. This turn: laptop **VFIO QEMU** (not DUT flash). Stop QEMU with monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (268 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.268` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE_DISARM` / `TE mode=none` |
| 3 | `UDX xhci PASS rs=0` (VFIO: SKIP BIND ok) |
| 4 | live `UDX inj=` `tx=` `lnk=` (267 was `INJ=0 TX=0 LNK=1`) |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS-1). Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.268 VFIO VM (2026-09-15 · tester@10.200.125.214 · QEMU pid 36893 · monitor `quit` of 36393 then relaunch):** ELF `69bb7c5ed7723da1858e002ec7dad1dc3478a4b4d689fc8267f262810aa21ad0` MATCH. klog `main: image version=0.1.268` MATCH. `iommu_grant result=PASS fail_n=0`. `PLATFORM_INFO op9 te_disarm result=1`. Glass title **`STATUS (STATIC) V0.1.268`**. Hold **2** `TE_DISARM`. Hold **4** still `UDX INJ=0 TX=0 LNK=1`. Serial last line PASS (134823 B). ping **10.200.125.50** **0/3**. **Not DUT flash.** TE_DISARM / grant PASS ≠ ARP / login. Dual DoD **A/B OPEN**. Hang cap: do not stack another TE/UART cut on inj=0.

## Prior fly — **v0.1.267** · debug · syscall4 r10 after ddi_prep (grant cb) (login OPEN)

**0.1.267.** vs 266 VFIO (glass `INJ=0 TX=0 LNK=1`; `own_handoff iommu_grant FAIL grant_n=20 fail_n=20`; `PLATFORM_INFO op5 cover_miss` `cb=0x6ff40ea8` stack VA; ping **0/3**): `udx_gj_syscall4` loads SYSCALL `r10` (arg3) **after** `udx_core_ddi_prep` so grant size is RING/RX page bytes, not a leftover caller-saved register. UDX **CHANGED**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: grant PASS / hold4 `inj=` `tx=` / `who-has` / ping **10.200.125.50**. Glass hold4 / program PASS ≠ login. **0.2.0** reserved. This turn: laptop **VFIO QEMU** (not DUT flash). Stop QEMU with monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (267 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.267` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` (VFIO: SKIP BIND ok) |
| 4 | live `UDX inj=` `tx=` `lnk=` (score `tx=` / ping; 266 was `INJ=0 TX=0 LNK=1`) |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS-1). Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.267 VFIO VM (2026-09-15 · tester@10.200.125.214 · QEMU pid 36393 · monitor `quit` of 35654 then relaunch):** ELF `aeb689e3ccd6c7e78e5597459e50008a1a13d3864772858c9d62725e5f9206dc` MATCH. klog `main: image version=0.1.267` MATCH. `sshd: live` `0x4000000`. `product program PASS` **`mdio=1` `linkok=1`**. `own_handoff iommu_grant result=PASS grant_n=20 fail_n=0 rx_ok=16`. **No** `cover_miss`. Glass title **`STATUS (STATIC) V0.1.267`**. Hold **4** still `UDX INJ=0 TX=0 LNK=1`. Serial last line PASS (134420 B). ping **0/3**. **Not DUT flash.** Grant PASS ≠ ARP / login. Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.266** · debug · skip fault_pin GOP after PASS; glass-on UC GOP (login OPEN)

**0.1.266.** vs 265 VFIO (`mdio=1` `physt=0x93` **`linkok=1`**; ping **0/3**; serial frozen on `product program PASS`; qemu ~15% after HLT): skip `rtl8168_product_fault_pin` GOP after PASS; DMA_NOTE no longer pulses `te_live_ready`; ETH inject/pull fail-closed until `ETH_UDX_READY`; MSI-X Enable only if table BAR mapped; GRUB MB2 FB + identity UC GOP; `fb_console` paints UC identity leaves. rtl + ddi_door + iommu_vtd + net_door/net_eth + pci_msix + identity_map/smep_maps + fb_console **CHANGED**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: `who-has PASS` / hold4 `tx=` / ping **10.200.125.50** (not silent park lamps). Banner / `linkok=1` / program PASS ≠ login. **0.2.0** reserved. This turn: laptop **VFIO QEMU** (not DUT flash). Stop QEMU with monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (266 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.266` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` |
| 4 | live `UDX inj=` `tx=` `lnk=` (VFIO: `mdio=1` `linkok=1`; score `tx=` / ping) |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS-1). Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.266 VFIO VM (2026-09-15 · tester@10.200.125.214 · QEMU pid 35654 · monitor `quit` of 33556 then relaunch · `-m 1G` `x-no-mmap=on` vfio `03:00.0`):** ELF `0c5bd2396f5c507a82244daf3d900a62585e3f95f2e01bd34f6f1912f4259eee` MATCH `build/greenjade.elf`. klog `main: image version=0.1.266` MATCH. `sshd: live` `0x4000000`. `product program PASS` **`mdio=1` `physt=0x93` `linkok=1`**. `smep: GOP fb=0xfd000000 mapped=2 skip=0`. Glass 1024×768 title **`STATUS (STATIC) V0.1.266`**. Hold **4** `UDX INJ=0 TX=0 LNK=1` (park reached on glass; serial last line still PASS, 139370 B, FAIL-gated park silent). `own_handoff iommu_grant FAIL` **grant_n=20 fail_n=20**. No `who-has`. ping **10.200.125.50** **0/3**. **Not DUT flash.** Glass hold4 / `linkok=1` / program PASS ≠ ARP / login. Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.265** · debug · drop densify_obs after PASS; YIELD HLT; brk 0x05000000 (login OPEN)

**0.1.265.** vs 264 VFIO (`mdio=1` `physt=0x93` **`linkok=1`**; ping **0/3**; qemu ~99% CPU; serial frozen on giant `product program PASS` — never reached park/`l2_poll`): delete densify_obs BAR2+printk after PASS so `main` can arm UDX and poll ETH_TX_PULL. `schedule()` self-pick `sti; hlt` when timer ready. Linux `brk` **`0x04600000`→`0x05000000`**. rtl + `thread.c` + `linux_hot.c` **CHANGED**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Score: `who-has PASS` / hold4 `tx=` / ping **10.200.125.50** (not silent `host park` lamps). Banner / `linkok=1` / program PASS ≠ login. **0.2.0** reserved. This turn: laptop **VFIO QEMU** (not DUT flash). Stop QEMU with monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (265 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.265` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` |
| 4 | live `UDX inj=` `tx=` `lnk=` (VFIO: `mdio=1` `linkok=1`; score `tx=` / ping) |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS-1). Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.265 VFIO VM (2026-09-15 · tester@10.200.125.214 · QEMU pid 33556 · monitor `quit` of 32082 then relaunch · `-m 1G` `x-no-mmap=on` vfio `03:00.0`):** ELF `f091009840ab197d76397d063d1d582fdad9018f3811aefa22112543098c1b8f` MATCH `build/greenjade.elf`. klog `main: image version=0.1.265` MATCH. `sshd: live` `0x4000000`. `product program PASS` **`mdio=1` `physt=0x93` `linkok=1`**. No densify_obs line (cut). qemu CPU **~15%** (264 was ~99%). Serial still last line PASS (134703 B, no `who-has PASS`). ping **10.200.125.50** **0/3**. **Not DUT flash.** `linkok=1` / CPU drop ≠ ARP / login. Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.264** · debug · PHY AN wait seconds; quiet iommu enforce UART (login OPEN)

**0.1.264.** vs 263 VFIO (`mdio=1` `physt=0x84` **`linkok=0`**; qemu ~99% CPU; serial froze after program PASS on `iommu: enforce=1/0` PIO storm): `phy_link_bringup` PHYStatus wait **200000→400000000** pause (sample every 4096; no MDIO-in-wait); latch `BMSR.LINK` / `ANEG_COMPLETE` on the existing bringup line. `iommu_enforce_set` UART **only on 0↔1** (`kprintf_inv`); window-update print once. rtl + `iommu_probe.c` **CHANGED**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Banner / KEX / `mdio=1` / program PASS ≠ login. **0.2.0** reserved. This turn: laptop **VFIO QEMU** (not DUT flash). Stop QEMU with monitor **`quit`**, never kill pid.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog).

| Hold | Expect (264 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.264` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` |
| 4 | live `UDX inj=` `tx=` `lnk=` (VFIO: score `mdio=` `linkok=` `bringup PASS\|WAIT`) |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS-1). Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.264 VFIO VM (2026-09-14 · tester@10.200.125.214 · QEMU pid 32082 · `-m 1G` `x-no-mmap=on` vfio `03:00.0`):** ELF `e02e9c8843bfb5892cc787d8a22cb26c7e314166ee44fb05df3d9268413649e9` MATCH `build/greenjade.elf`. klog `main: image version=0.1.264` MATCH. `sshd: live` `entry=0x4000000`. `rtl8168_udx: product program PASS` **`mdio=1` `physt=0x93` `linkok=1`**. No `phyar_recover FAIL`. `iommu: enforce=1 (policy armed)` flood **0** (263 serial storm gone). ping **10.200.125.50** **0/3** (Destination Host Unreachable). Guest qemu ~99% CPU; serial frozen at 134699 B after program PASS. **Not DUT flash.** `linkok=1` / program PASS / sshd live ≠ ARP / login. Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.263** · debug · PHYAR no writel-0; ident-wait owed-only; POLLOUT 512 (login OPEN)

**0.1.263.** vs 262 host (KEXINIT RX + type **30**, no ECDH_REPLY; L3 died after ssh2; glass RX `OWN=16 FOVW`) and VFIO `phyar_recover FAIL phyar=0x80001840` / `linkok=0`: PHYAR recover no longer `writel(0)` (BMCR read); posted-flush after PHYAR; `pick_next` ident-wait USER only while ident **owed**; POLLOUT probe **32→512**. kmain T0 smoke skips GPT LBA 0/1/3. rtl **CHANGED** (not KERNEL-only). `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Banner / KEX / ECDH_INIT / NEWKEYS / Authenticated / `true` / pwd ≠ login. **0.2.0** reserved. This turn: laptop **VFIO QEMU** (not DUT flash). VFIO program PASS / `linkok` ≠ Dual DoD B.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog). UDP :7/:9 OK. Photograph title + holds **3 4 9** if DUT-flashed later.

| Hold | Expect (263 — title dim `photo 3 4 9`; VFIO VM this turn) |
|------|--------|
| title | `STATUS (static) v0.1.263` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` |
| 4 | live `UDX inj=` `tx=` `lnk=` (VFIO 263: `mdio=1` `linkok=0`) |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS-1). Dual DoD B **OPEN** until host **interactive SSH login**.

**0.1.263 VFIO VM (2026-09-14 · tester@10.200.125.214 · QEMU pid 30877 · `-m 1G` `x-no-mmap=on` vfio `03:00.0` · serial `/home/tester/gj-qemu/serial-vfio.log`):** ELF `308af8d5231bad5a9fb1eb6e1c58213ec5aafbf7d651718276eaa021ed2126ef` MATCH `build/greenjade.elf`. klog `main: image version=0.1.263` MATCH. `sshd: live` `entry=0x4000000`. `rtl8168_udx: product program PASS` **`mdio=1`** `physt=0x84` **`linkok=0`**. No `phyar_recover FAIL phyar=0x80001840` (262 VFIO). Own/TNPDS/RDSAR FORCE32 `0x3ff0xxxx`. ping **10.200.125.50** **0/2**. Guest qemu ~99% CPU; serial froze after program PASS (same class as 262 VFIO). **Not DUT flash.** program PASS / `mdio=1` / sshd live ≠ login. Dual DoD **A/B OPEN**.

## Prior fly — **v0.1.262** · debug · revert unique-MSS second; POLLOUT probe 32 (login OPEN)

**0.1.262 pack.** vs 261 host (KEXINIT RX + type **30**, no ECDH_REPLY; L3 died after ssh1; glass RX `OWN=16 ROK=0 FOVW=1`): revert unique-MSS second (225 leftover; ECDH_REPLY waits for KEXINIT ACK). Keep `pollout_tiny` probe **32** so write_wait retries without a second MSS. Keep tagged `"sshd"` 271 RX snap. Keep ident owed/waiting → USER. Same-write MSS leftover still one-unacked. No `fTcpPollinWant`. KERNEL-only vs 261 (sshd/dash/rtl/xhci hashes **UNCHANGED**). Keep 247 glass `photo 3 4 9`. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / ECDH_INIT / NEWKEYS / Authenticated / `true` / pwd ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog). UDP :7/:9 OK. After flash prefer `./scripts/gj-lab-ssh-capture.sh` (klog immediately after ssh1). Then try `sftp` (not `nc`). Photograph title + holds **3 4 9**.

| Hold | Expect after flash (262 — title dim `photo 3 4 9`; photograph those three; UDP :9; try **two** `ssh true`; then `sftp -b` pwd/ls/get/put) |
|------|--------|
| title | `STATUS (static) v0.1.262` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` |
| 4 | live `UDX inj=` `tx=` `lnk=1` |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` (handshake glass; `id=` ident L2 TX) |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS=1). Dual DoD B **OPEN** until host **interactive SSH login**.

**Pack (262):** KERNEL `572c16bbb6a7adaa9dfee2e38b3022f33e456b032da22c613ae7b3b693bc8153` · sshd `b2963b67b7360ca1fd38a875415422a4df91653c3aff81f339237db3cba9c407` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `db5cbfb6b3595abf8eee538c55654a8d1dbb6b6f7962da4f52302d3fc04469bc`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39165232B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash/rtl/xhci hashes **UNCHANGED** vs 255–261 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.262 host (2026-09-14 · glass `/home/jay/Pictures/20260914_131749.JPG` + STATUS `20260914_131754.JPG` · `/tmp/gj262-lab-ssh-capture`):** klog `main: image version=0.1.262` MATCH. Glass title **`STATUS (STATIC) V0.1.262 PHOTO 3 4 9`**. Hold **1** `M0 OK`. Hold **2** `TE MODE=NONE … TE_DISARM`. Hold **3** `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold **4** `UDX INJ=766 TX=266 LNK=1`. Hold **7** `IP 10.200.125.50 :22`. Hold **8** `DOD A=OPEN B=OPEN`. Hold **9** `TCP22 SYN=0 EST=0 ACK=28 ACC=2 RTX=0 ID=33 SK=2` (`ACC=2` = two `true`; `ID=33` ident L2 TX; `SK=2`). Glass `OWN=16 ROK=0 FOVW=1 C=1` is **RX** Own-still (same class as 261). `MAC_RCLM RDS=1 TE-RE=1`. LOG: `SSHD-AUTH` handoff `PATH=/USR/LIBEXEC/SSHD-AUTH` `ENTRY=0X40000000 PASS`; `IDENT22 TX SLOT=3 CB=22 LAND=1 ID=6 SK=1 skip_copy`; `271 RET_LATER`. No `USER KILL`. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 1896 ms), arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 153792 B**. `sshd: live` `entry=0x4000000`, boot `LISTEN :22 fd=96`. First `ssh jay@ true`: DUT **OpenSSH_10.5** banner; **KEXINIT sent** and **KEXINIT received**; host **type 30** ECDH_INIT; expecting **KEX_ECDH_REPLY** timeout **rc=255** — **no** ECDH_REPLY / NEWKEYS / Authenticated / Exit 0. klog after-ssh1 **EOF 165283 B**: `ident22 tx slot=1 land=1 skip_copy`; `sshd-session` + `sshd-auth` handoff `0x4000000`; `LISTEN :22 fd=98`. Second `ssh`: same banner + KEXINIT RX + type 30, ECDH_REPLY hang **rc=255**. klog after-ssh2 **0 B** (UDP :9 timeout). ping-after **0/3** Destination Host Unreachable. `sftp` **No route to host** **rc=255**. **vs 261:** L3 survived ssh1 (after-ssh1 klog EOF; 261 died after ssh1); ssh2 still connected and got KEXINIT RX (261 ssh2 no route); glass FOVW after ssh2 (261 FOVW after ssh1). ECDH_REPLY still missing. **vs 260:** ssh2 also KEXINIT RX (260 ssh2 no server KEXINIT); ping-after still dead (260 ping-after **3/3**). vs 257: ssh1 still had NEWKEYS. File transfer OPEN. No `ssh -t`. Banner / ident / KEXINIT / type 30 ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.261** · debug · ECDH unique-second after MSS KEXINIT (login OPEN)

**0.1.261 pack.** vs 260 host (KEXINIT RX then ECDH_REPLY hang): unique next-seq after MSS last-seg; `pollout_tiny` without `RtxLen>=MSS` drop; tagged 271 RX snap. KERNEL-only vs 260. Dual DoD **A/B OPEN**.

**Pack (261):** KERNEL `84c6edfef21dcc08d3a1706e7f8fe5a657e1ad7978ca9e87eb909c3a9e19cc85` · sshd `b2963b67b7360ca1fd38a875415422a4df91653c3aff81f339237db3cba9c407` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `2f0c6592b024741aee601efec94d712d3425c990615b533a313c9c38062a4a8c`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/`. KERNEL staged 39165144B. sshd/dash/rtl/xhci hashes **UNCHANGED** vs 255–260. Dual DoD **A/B OPEN**.

**0.1.261 host (2026-09-14 · glass `/home/jay/Pictures/20260914_112239.JPG` + STATUS `20260914_112242.JPG` · `/tmp/gj261-lab-ssh-capture`):** klog `main: image version=0.1.261` MATCH. Glass title **`STATUS (STATIC) V0.1.261 PHOTO 3 4 9`**. Hold **1** `M0 OK`. Hold **2** `TE MODE=NONE … TE_DISARM`. Hold **3** `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold **4** `UDX INJ=1695 TX=127 LNK=1`. Hold **7** `IP 10.200.125.50 :22`. Hold **8** `DOD A=OPEN B=OPEN`. Hold **9** `TCP22 SYN=0 EST=0 ACK=8 ACC=1 RTX=0 ID=4 SK=1` (`ACC=1` = one `true`; `ID=4` ident L2 TX). Glass `OWN=16 ROK=0 FOVW=1` is **RX** Own-still. LOG: `SSHD-AUTH` handoff `0x4000000`; `IDENT22 TX … LAND=1`. No `USER KILL`. Host **10.200.125.103** `enp7s0`. Boot ping **2/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 153792 B**. First `ssh jay@ true`: OpenSSH_10.5 banner; **KEXINIT received**; type **30** ECDH_INIT; expecting **KEX_ECDH_REPLY** timeout **rc=255**. klog after-ssh1 **0 B**. ssh2/sftp **No route to host**. ping-after **0/3**. **L3 died after ssh1** (260 ping-after **3/3**). Unique-second did not land type 31. File transfer OPEN. No `ssh -t`. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.260** · debug · ident WAITING USER + sshd-auth over 271 (login OPEN)

**0.1.260 pack.** vs 259 host (OpenSSH_10.5 banner; host **KEXINIT sent** type **20**; **no** server KEXINIT): `pick_next` ident **WAITING** → USER. Keep ident owed → USER. Keep USER-vs-USER untagged sshd-auth over tagged 271. KERNEL-only vs 259. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**.

**Pack (260):** KERNEL `81a156d5928be67e0ee2212bc3e5ef4bbcc23c92adba309835206be0af512684` · sshd `b2963b67b7360ca1fd38a875415422a4df91653c3aff81f339237db3cba9c407` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `132b1eba6e18ea5442f2aa992b7144349e50cebfc1b153c2cc266854cbe82ba1`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39164984B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash/rtl/xhci hashes **UNCHANGED** vs 255–259 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.260 host (2026-09-13 · GOP not photographed · `/tmp/gj260-lab-ssh-capture`):** klog `main: image version=0.1.260` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **1/3** (seq1 2.54 ms), arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 153792 B**. `sshd: live` `entry=0x4000000`, boot `LISTEN :22 fd=96`. `xhci_udx` `rs=0` `never_rs=1` `need=usbcmd_rs`. First `ssh jay@ true`: DUT **OpenSSH_10.5** banner; host **KEXINIT sent** and **KEXINIT received**; then expecting **KEX_ECDH_REPLY** timeout **rc=255** — **no** ECDH_REPLY / NEWKEYS / Authenticated / Exit 0. Host **did send type 30** ECDH_INIT. klog after-ssh1 **EOF 165371 B**: `ident22 tx slot=1 cb=22 land=1 id=1 skip_copy`; `sshd-session` + `sshd-auth` handoff `0x4000000`; `LISTEN :22 fd=98`. Second `ssh`: banner + KEXINIT sent, **no** KEXINIT received, timeout **rc=255**. klog after-ssh2 **EOF 170403 B**: ident slot=3 id=6 land=1 skip_copy. ping-after **3/3**. Then `sftp -b`: banner + KEXINIT sent **and received**; expecting ECDH_REPLY hang **rc=124** — no Authenticated / pwd / ls / get / put. klog after-sftp **partial 15400 B** (UDP :9 stall). **vs 259:** server KEXINIT now lands on ssh1/sftp (259 died after host type 20 only). **vs 257:** 257 ssh1 still got ECDH_REPLY + NEWKEYS; 260 ssh1 dies expecting ECDH_REPLY. vs 255: both `true` Exit 0 still lost. File transfer OPEN. No `ssh -t`. Banner / ident / KEXINIT / ECDH_INIT ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.259** · debug · ident owed USER after accept (login OPEN)

**0.1.259 pack.** vs 258 host (TCP **Connection established**; **banner-exchange timeout rc=255**; klog **no ident22**; glass `ACC=2 ID=0 SK=0`; **REGRESSION vs 257** banner+NEWKEYS): `pick_next` **ident owed** (`net_tcp_ident22_owed`) → USER so `sshd-auth` can `write` `SSH-2.0`. First ident send no longer EAGAIN while ident waiting. Keep `protonrt_ppoll_need_rtl`. KERNEL-only vs 258 (sshd/dash/rtl/xhci hashes **UNCHANGED**). `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**.

**Pack (259):** KERNEL `a687cd329c2a31982d41d91d7fb5db9a367e7920d55351859816ba2097924fd8` · sshd `b2963b67b7360ca1fd38a875415422a4df91653c3aff81f339237db3cba9c407` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `ec175f6dc87de1f1d6a37e42b4b28283253801b94b3c21a919b6084cf4565bdc`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39163776B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash/rtl/xhci hashes **UNCHANGED** vs 255–258 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.259 host (2026-09-13 · GOP not photographed · `/tmp/gj259-lab-ssh-capture`):** klog `main: image version=0.1.259` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 65.5 ms), arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 153910 B**. `sshd: live` `entry=0x4000000`, boot `LISTEN :22 fd=96`. `xhci_udx` `rs=0` `never_rs=1` `need=usbcmd_rs`. First `ssh jay@ true`: DUT **OpenSSH_10.5** banner; host **KEXINIT sent** (type **20**); then timeout **rc=255** — **no** receive KEXINIT / KEX_ECDH_REPLY / NEWKEYS / Authenticated / Exit 0. klog after-ssh1 **EOF 165225 B**: `ident22 tx slot=1 cb=22 land=1 id=1 skip_copy`; `sshd-session` + `sshd-auth` handoff `0x4000000`. Second `ssh`: same banner + KEXINIT sent, timeout **rc=255**. klog after-ssh2 **EOF 169724 B**: ident slot=3 id=3 land=1 skip_copy; `LISTEN :22 fd=98`. ping-after **2/3**. Then `sftp -b`: banner + KEXINIT sent, timeout **rc=255** — no Authenticated / pwd / ls / get / put. klog after-sftp **partial 22400 B** (UDP :9 stall). ping-after-sftp **3/3**. **vs 258:** ident TX restored (`ident22 land=1`, host sees OpenSSH_10.5). **vs 257:** 257 ssh1 still got KEXINIT RX + ECDH_REPLY + NEWKEYS; 259 dies after host KEXINIT. vs 255: both `true` Exit 0 still lost. File transfer OPEN. No `ssh -t`. Banner / ident / KEXINIT sent ≠ login. **login OPEN**. Soft≠product.

**0.1.259 host again (2026-09-13 · GOP not photographed · `/tmp/gj259b-lab-ssh-capture`):** same packed media — klog `main: image version=0.1.259` MATCH. Tree KEXINIT-after-ident `pick_next` (sshd-auth over tagged listener) was **not** on that flash. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 1990 ms), arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 153910 B**. `sshd: live` `entry=0x4000000`, boot `LISTEN :22 fd=96`. `xhci_udx` `rs=0` `never_rs=1` `need=usbcmd_rs`. First `ssh jay@ true`: DUT **OpenSSH_10.5** banner; host **KEXINIT sent** (type **20**); timeout **rc=255** — **no** receive KEXINIT / KEX_ECDH_REPLY / NEWKEYS / Authenticated / Exit 0. klog after-ssh1 **EOF 165313 B**: `ident22 tx slot=1 cb=22 land=1 id=1 skip_copy`; `sshd-session` + `sshd-auth` handoff `0x4000000`. Second `ssh`: same banner + KEXINIT sent, timeout **rc=255**. klog after-ssh2 **EOF 171123 B**: ident slot=3 id=4 land=1 skip_copy; `LISTEN :22 fd=98`. ping-after **3/3**. Then `sftp -b`: banner + KEXINIT sent, timeout **rc=124** — no Authenticated / pwd / ls / get / put. klog after-sftp **partial 12600 B** (UDP :9 stall). **Same class as first 259 host.** File transfer OPEN. No `ssh -t`. Banner / ident / KEXINIT sent ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.258** · debug · UDX poll owner + ident unique SEND (login OPEN)

**0.1.258 pack.** vs 257 host (ssh1 **NEWKEYS**+**EXT_INFO** then type **5** SERVICE_REQUEST timeout **rc=255**; ssh2/sftp expecting **KEX_ECDH_REPLY** **rc=255**; revert 256 `fTcpPollinWant` did **not** restore 255 Exit 0): `protonrt_ppoll_need_rtl` (listed-empty POLLIN yield at ready-break so leftover ESTAB POLLOUT is not drain; POLLOUT-only write_wait returns for SERVICE_ACCEPT; keep mixed pre-store skip). `pick_next` generation-independent: door pending → UDX; AcceptQ or new TCP RX → USER; empty waiter → UDX. Ident enqueue allows unique next-seq SEND (KEX / SERVICE_ACCEPT). Door PULL drops leftover copies of pulled payload seq; keep pulled-seq pending (not 255 keep-count). Keep pipe POLLIN only if readable, park-then-yield pipe-only `poll(-1)`. No 253 pipe-write yield. No `fTcpPollinWant`. KERNEL-only vs 257 (sshd/dash/rtl/xhci hashes **UNCHANGED**). Keep 247 glass `photo 3 4 9`. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / NEWKEYS / Authenticated / `true` / pwd / LSTAT ATTRS / STAT hang ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog). UDP :7/:9 OK. After flash prefer `./scripts/gj-lab-ssh-capture.sh` (klog immediately after ssh1). Then try `sftp` (not `nc`). Photograph title + holds **3 4 9**.

| Hold | Expect after flash (258 — title dim `photo 3 4 9`; photograph those three; UDP :9; try **two** `ssh true`; then `sftp -b` pwd/ls/get/put) |
|------|--------|
| title | `STATUS (static) v0.1.258` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` |
| 4 | live `UDX inj=` `tx=` `lnk=1` |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` (handshake glass; `id=` ident L2 TX) |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS=1). Dual DoD B **OPEN** until host **interactive SSH login**.

**Pack (258):** KERNEL `e9469b6ea1be3514cef720ce2d849b61a1f2b6f9c83e96464d7e52e3da315b94` · sshd `b2963b67b7360ca1fd38a875415422a4df91653c3aff81f339237db3cba9c407` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `b3be45e0b4feff4f1d0df3974038779ad5b51d325bde758cffb8205f1046065e`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39161080B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash/rtl/xhci hashes **UNCHANGED** vs 255–257 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.258 host (2026-09-13 · glass `/home/jay/Pictures/20260913_155539.JPG` + LOG `20260913_155546.JPG` · `/tmp/gj258-lab-ssh-capture`):** klog `main: image version=0.1.258` MATCH. Glass title **`STATUS (STATIC) V0.1.258 PHOTO 3 4 9`**. Hold **1** `M0 OK`. Hold **2** `TE MODE=NONE TES=0 … TE_DISARM`. Hold **3** `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold **4** `UDX INJ=2662 TX=550 LNK=1`. Hold **7** `IP 10.200.125.50 :22`. Hold **8** `DOD A=OPEN B=OPEN`. Hold **9** `TCP22 SYN=0 EST=0 ACK=31 ACC=2 RTX=0 ID=0 SK=0` (`ID=0` = no ident L2 TX; `ACC=2` matches two `true`). LOG: `SSHD SYS NR=271` ppoll; `ELF HANDOFF … PATH=/USR/LIBEXEC/SSHD-SESSION … ENTRY=0X4000000 PASS`. No `USER KILL`. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 1032 ms), arping **4/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 153910 B**. `sshd: live` `entry=0x4000000`, boot `LISTEN :22 fd=96`. `xhci_udx` `rs=0` `never_rs=1` `need=usbcmd_rs`. First `ssh jay@ true`: TCP **Connection established**; **timed out during banner exchange** **rc=255** — **no** OpenSSH_10.5 banner / KEX / NEWKEYS / Authenticated / Exit 0. klog after-ssh1 **EOF 162880 B**: **no** `ident22`. Second `ssh`: same banner-exchange timeout **rc=255**. klog after-ssh2 **EOF 168915 B**: `LISTEN :22 fd=98` backlog=8; `sshd-session` handoff; **no** `ident22`. ping-after **2/3**. Then `sftp -b`: same banner-exchange timeout **rc=255** — no Authenticated / pwd / ls / get / put. klog after-sftp **EOF 166508 B**: **no** `ident22`. ping-after-sftp **3/3**. **REGRESSION vs 257:** 257 ssh1 reached banner + NEWKEYS+EXT_INFO; 258 never TXes ident (klog `ident22` absent; glass `ID=0 SK=0`). vs 255: both `true` Exit 0 lost. File transfer OPEN. No `ssh -t`. Banner timeout ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.257** · debug · revert 256 fTcpPollinWant KEX hang (login OPEN)

**0.1.257 pack.** vs 256 host (both `ssh true` **rc=255** after banner + KEXINIT + **KEX_ECDH_REPLY** + **NEWKEYS** + **EXT_INFO** — no Authenticated / Exit 0; sftp hung expecting ECDH_REPLY; **REGRESSION vs 255** both `true` Exit 0): **revert** 256 after-store `fTcpPollinWant` listed-and-empty TCP POLLIN yield (248-class SERVICE_ACCEPT starve). Restore 255 ready-break (`fPipePollin` or `fTcpPollin` ready skip; leftover ESTAB POLLOUT wanted-and-clear still yields). Keep mixed pre-store skip (255 LSTAT ATTRS). Keep pipe POLLIN only if readable, park-then-yield pipe-only `poll(-1)`. No 253 pipe-write yield. KERNEL-only vs 256 (sshd/dash/rtl/xhci hashes **UNCHANGED**). Keep 247 glass `photo 3 4 9`. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / NEWKEYS / Authenticated / `true` / pwd / LSTAT ATTRS / STAT hang ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog). UDP :7/:9 OK. After flash prefer `./scripts/gj-lab-ssh-capture.sh` (klog immediately after ssh1). Then try `sftp` (not `nc`). Photograph title + holds **3 4 9**.

| Hold | Expect after flash (257 — title dim `photo 3 4 9`; photograph those three; UDP :9; try **two** `ssh true`; then `sftp -b` pwd/ls/get/put) |
|------|--------|
| title | `STATUS (static) v0.1.257` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` |
| 4 | live `UDX inj=` `tx=` `lnk=1` |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` (handshake glass; `id=` ident L2 TX) |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS=1). Dual DoD B **OPEN** until host **interactive SSH login**.

**Pack (257):** KERNEL `ecd5ec58e7fd379ef3af911eea8ae693fb67a7afaa759aa7fcae0bdd14ab2821` · sshd `b2963b67b7360ca1fd38a875415422a4df91653c3aff81f339237db3cba9c407` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `f7e875f64ac295bec264d35cd7c76da4717bbfbfb395925e497c06f591551d47`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39160408B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash/rtl/xhci hashes **UNCHANGED** vs 255–256 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.257 host (2026-09-13 · GOP not photographed · `/tmp/gj257-lab-ssh-capture`):** klog `main: image version=0.1.257` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 3.84 ms), arping **1/4** `2C:56:DC:0B:6A:13`, UDP :7 **FAIL** timed out. UDP :9 boot **EOF 160939 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. `xhci_udx` `rs=0` `never_rs=1` `need=usbcmd_rs`. First `ssh jay@ true`: DUT **OpenSSH_10.5** banner + KEXINIT + **KEX_ECDH_REPLY** + **NEWKEYS** + **EXT_INFO**; sent type **5** SERVICE_REQUEST; then timeout **rc=255** — **no** Authenticated / `Sending command: true` / Exit 0. klog after-ssh1 **EOF 167900 B**: ident slot=2 id=1 skip_copy; zombies 157/158 **code=255**. Second `ssh`: KEXINIT then **expecting SSH2_MSG_KEX_ECDH_REPLY** hang **rc=255**. klog after-ssh2 **EOF 171580 B**: ident slot=3 id=68 skip_copy; zombies 159/160 **code=255**. ping-after **2/3** (seq1 1004 ms). Then `sftp -b`: banner + KEXINIT + **expecting SSH2_MSG_KEX_ECDH_REPLY** hang **rc=255** — no Authenticated / pwd / ls / get / put. klog after-sftp **EOF 174642 B**: ident slot=4 id=285 skip_copy; zombies 161/162 **code=255**. ping-after-sftp **1/3**. **REGRESSION vs 255 remains:** 255 both `true` Exit 0 + sftp CLOSE STATUS 0 + LSTAT ATTRS; 257 revert of 256 `fTcpPollinWant` did **not** restore Exit 0 (ssh1 still dies after NEWKEYS+EXT_INFO; ssh2/sftp die expecting ECDH_REPLY). Remaining KERNEL delta vs 255: `net_door` pulled-seq skip. File transfer OPEN. No `ssh -t`. Banner / KEX / NEWKEYS ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.256** · debug · STAT POLLIN after-store yield (login OPEN)

**0.1.256 pack.** vs 255 host (both `ssh true` **Exit status 0**; sftp **pwd** `/home/jay` then READDIR I:4 **3 NAME** + I:5 STATUS 1 EOF + **CLOSE I:6 STATUS 0**; GET **LSTAT T:7 I:8 ATTRS T:105 M:100600** then **STAT T:17 I:9 hang 124** — no STAT ATTRS / OPEN / get / put): mixed ppoll after-store **yields rtl** when TCP POLLIN is listed-and-empty (`fTcpPollinWant`) so leftover ESTAB POLLOUT + pipe POLLOUT cannot skip ETH_INJECT of GET STAT. Keep mixed pre-store skip (255 LSTAT). Keep `fTcpPollin` ready skip, pipe POLLIN only if readable, park-then-yield pipe-only `poll(-1)`. No 253 pipe-write yield. `net_door` pending **skips pulled keep seq** (ATTRS RTX copy not sticky). libcgj `GLOB_MARK` reuses leaf lstat (not packed in DUT sshd). KERNEL-only vs 255 (sshd/dash/rtl/xhci hashes **UNCHANGED**). Keep 247 glass `photo 3 4 9`. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / pwd / ls CLOSE / LSTAT ATTRS / STAT hang ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog). UDP :7/:9 OK. After flash prefer `./scripts/gj-lab-ssh-capture.sh` (klog immediately after ssh1). Then try `sftp` (not `nc`). Photograph title + holds **3 4 9**.

| Hold | Expect after flash (256 — title dim `photo 3 4 9`; photograph those three; UDP :9; try **two** `ssh true`; then `sftp -b` pwd/ls/get/put) |
|------|--------|
| title | `STATUS (static) v0.1.256` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` |
| 4 | live `UDX inj=` `tx=` `lnk=1` |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` (handshake glass; `id=` ident L2 TX) |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS=1). Dual DoD B **OPEN** until host **interactive SSH login**.

**Pack (256):** KERNEL `613ff0e116a7ab99b587089591996f0ada2f6e008b0fc95a1c0dfd88a1985357` · sshd `b2963b67b7360ca1fd38a875415422a4df91653c3aff81f339237db3cba9c407` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `481e9cddbe354f5e77e523e015145acccaae629b236770b7523932f473dcea6e`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39161304B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash/rtl/xhci hashes **UNCHANGED** vs 255 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.256 host (2026-09-12 · GOP not photographed · `/tmp/gj256-lab-ssh-capture`):** klog `main: image version=0.1.256` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 1025 ms), arping **2/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 160937 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. `xhci_udx` `rs=0` `never_rs=1` `need=usbcmd_rs`. First `ssh jay@ true`: DUT **OpenSSH_10.5** banner + KEXINIT + **KEX_ECDH_REPLY** + **NEWKEYS** + **EXT_INFO**; then timeout **rc=255** — **no** Authenticated / `Sending command: true` / Exit 0. klog after-ssh1 **EOF 167898 B**: ident slot=2 id=1 skip_copy. Second `ssh`: same banner then timeout **rc=255**. klog after-ssh2 **EOF 171580 B**: ident slot=3 id=220. ping-after **2/3**. Then `sftp -b`: banner + **expecting SSH2_MSG_KEX_ECDH_REPLY** hang **rc=255** — no Authenticated / pwd / ls / get / put. **REGRESSION vs 255:** 255 both `true` Exit 0 + sftp CLOSE STATUS 0 + LSTAT ATTRS; 256 dies after banner/KEX (248-class after-store `fTcpPollinWant` yield). klog after-sftp **EOF 174642 B**. ping-after-sftp **3/3**. File transfer OPEN. No `ssh -t`. Banner / KEX / NEWKEYS ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.255** · debug · mixed pre-store skip GET LSTAT (login OPEN)

**0.1.255 pack.** vs 254 host (both `ssh true` **Exit status 0**; sftp **pwd** `/home/jay` then READDIR I:4 **3 NAME** + I:5 STATUS 1 EOF + **CLOSE I:6 STATUS 0** then GET **LSTAT T:7 I:8 hang 124** — no ATTRS / OPEN / get / put): mixed `ppoll(-1)` **skips pre-store rtl yield** when the set is mixed (parkable pipe **and** cold-net) so ESTAB POLLIN for FXP_LSTAT can store this pass (`protonrt_ppoll_mixed`). Keep after-store skip when `fPipePollin` **or** `fTcpPollin`. Pipe POLLIN only if `bytes_readable>0`. Park-then-yield pipe-only `poll(-1)`. No 253 pipe-write yield. `net_door_udx_tx_pending` is **:22 keep-count** (pure ACK/ARP/UDP not sticky after CLOSE ACK). KERNEL + sshd **RELINK** (libcgj `syscall_linux` lstat NULL/`stat` 144). dash/rtl/xhci hashes **UNCHANGED**. Keep 247 glass `photo 3 4 9`. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / pwd / ls CLOSE / GET hang ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog). UDP :7/:9 OK. After flash prefer `./scripts/gj-lab-ssh-capture.sh` (klog immediately after ssh1). Then try `sftp` (not `nc`). Photograph title + holds **3 4 9**.

| Hold | Expect after flash (255 — title dim `photo 3 4 9`; photograph those three; UDP :9; try **two** `ssh true`; then `sftp -b` pwd/ls/get/put) |
|------|--------|
| title | `STATUS (static) v0.1.255` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` |
| 4 | live `UDX inj=` `tx=` `lnk=1` |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` (handshake glass; `id=` ident L2 TX) |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS=1). Dual DoD B **OPEN** until host **interactive SSH login**.

**Pack (255):** KERNEL `d6800f2e92933d48b7dacc86ba3eba0cffbd7153660b570f52285cd01af3dd2c` · sshd `b2963b67b7360ca1fd38a875415422a4df91653c3aff81f339237db3cba9c407` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `8d378057ef3f2e8f1e0a0dc93dfe6ec0e974195c16bfef240754ca0b1d6ca907`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39154864B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd **RELINKED** vs 254 `5b96b1bb…`. dash/rtl/xhci hashes **UNCHANGED**. Dual DoD **A/B OPEN**.

**0.1.255 host (2026-09-12 · GOP not photographed · `/tmp/gj255-lab-ssh-capture`):** klog `main: image version=0.1.255` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 2.52 ms), arping **2/4** `2C:56:DC:0B:6A:13`, UDP :7 **FAIL** timed out. UDP :9 boot **EOF 160937 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. `xhci_udx` `rs=0` `never_rs=1` `need=usbcmd_rs`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + **Sending command: true** + **Exit status 0**. klog after-ssh1 **EOF 167175 B**. Second `ssh`: same **Authenticated** + **Exit status 0**. klog after-ssh2 **EOF 172909 B**: ident slot=3 id=27; `/bin/true` `0x3000080`. ping-after **2/3**. Then `sftp -b` (`pwd` / `ls` / get / put): **Authenticated** + **Remote version: 3** + limits T:201 + **`SSH2_FXP_REALPATH . -> /home/jay`** + **`sftp> pwd`** **`Remote working directory: /home/jay`** + **`sftp> ls`** + READDIR I:4 **3 NAME** + I:5 **STATUS 1 EOF** + **`SSH2_FXP_CLOSE I:6`** + **STATUS 0** + `users-groups-by-id` uid 1000⇒jay; then **`sftp> get …authorized_keys`** **Looking up** **LSTAT T:7 I:8** **ATTRS T:105 F:0x000f M:100600** then **STAT T:17 I:9** hang **124** — no STAT ATTRS / OPEN / got-ak / put. **vs 254:** LSTAT ATTRS landed (254 hung at LSTAT I:8 no ATTRS). Named hole: GET **STAT** of `authorized_keys` never replied. klog after-sftp **EOF 177807 B**: ident slot=5 id=108. ping-after-sftp **3/3**. File transfer still OPEN. No `ssh -t`. `true` / pwd / ls CLOSE / LSTAT ATTRS / STAT hang ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.254** · debug · revert 253 I:5 yield; CLOSE POLLIN drain (login OPEN)

**0.1.254 pack.** vs 253 host (both `ssh true` **Exit status 0**; sftp **pwd** `/home/jay` then READDIR I:4 **3 NAME** then **READDIR I:5 hang 124** — **REGRESSION vs 252** EOF+CLOSE): **revert** 253 parkable-pipe write rtl yield. Mixed ppoll ready-break **skips rtl yield** when `pout[0]` has pipe data (`fPipePollin`) so parent can return POLLIN and TX FXP_CLOSE STATUS. Pipe POLLIN only if `bytes_readable>0` (empty perr[0] is not progress). `fchdir` USER-binds. Keep park-then-yield `poll(-1)`, vfs-first close, `*at` dirfd, fd-1 overlay. **Not** 248 global unacked-OR. KERNEL + sshd **RELINK** (libcgj pwd_grp/syslog/glob/fnmatch). dash/rtl/xhci hashes **UNCHANGED**. Keep 247 glass `photo 3 4 9`. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / pwd / READDIR / CLOSE hang ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog). UDP :7/:9 OK. After flash prefer `./scripts/gj-lab-ssh-capture.sh` (klog immediately after ssh1). Then try `sftp` (not `nc`). Photograph title + holds **3 4 9**.

| Hold | Expect after flash (254 — title dim `photo 3 4 9`; photograph those three; UDP :9; try **two** `ssh true`; then `sftp -b` pwd/ls/get/put) |
|------|--------|
| title | `STATUS (static) v0.1.254` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` |
| 4 | live `UDX inj=` `tx=` `lnk=1` |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` (handshake glass; `id=` ident L2 TX) |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS=1). Dual DoD B **OPEN** until host **interactive SSH login**.

**Pack (254):** KERNEL `994c3e73e0494369d6ca5c5c0566ef168b1b4edf83fe91278e48cfaa988f54df` · sshd `5b96b1bbfacde4c1525823ed53c835296362f21463b936cc4dea821c736056c4` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `88d3e3835fa7e3372eadaefa9f69af8f1e031850e3e264f18ec27ea978e5e211`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39150936B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd **RELINKED** vs 249–253 `3bb7fbf6…`. dash/rtl/xhci hashes **UNCHANGED**. Dual DoD **A/B OPEN**.

**0.1.254 host (2026-09-12 · GOP not photographed · `/tmp/gj254-lab-ssh-capture`):** klog `main: image version=0.1.254` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 6.69 ms), arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 160819 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + type **99** + type **98**×2 + type **96** + type **97** + **Exit status 0**. klog after-ssh1 **EOF 167057 B**. Second `ssh`: same **Authenticated** + **Exit status 0**. klog after-ssh2 **EOF 172791 B**: ident slot=3 id=26; `/bin/true` `0x3000080`. ping-after **2/3**. Then `sftp -b` (`pwd` / `ls` / get / put): **Authenticated** + **Remote version: 3** + limits T:201 + **`SSH2_FXP_REALPATH . -> /home/jay`** + **`sftp> pwd`** **`Remote working directory: /home/jay`** + **`sftp> ls`** + READDIR I:4 **3 NAME** + I:5 **STATUS 1 EOF** + **`SSH2_FXP_CLOSE I:6`** + **STATUS 0** + `users-groups-by-id` uid 1000⇒jay / 0⇒root; then **`sftp> get …authorized_keys`** **LSTAT T:7 I:8** hang **124** — no ATTRS / OPEN / got-ak / put. **vs 253:** restored EOF STATUS (253 I:5 hang). **vs 252:** CLOSE STATUS **0** (252 hung at CLOSE I:6). Named hole: GET **LSTAT** of `authorized_keys` never replied. klog after-sftp **EOF 176306 B**: ident slot=4 id=52. ping-after-sftp **3/3** (slow ~0.6–1.0 s). File transfer still OPEN. No `ssh -t`. `true` / pwd / ls CLOSE ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.253** · debug · 252 sftp CLOSE hang (login OPEN)

**0.1.253 pack.** vs 252 host (both `ssh true` **Exit status 0**; sftp **pwd** `/home/jay` then **`ls`**: HANDLE + READDIR I:4 **3 NAME** + I:5 STATUS 1 EOF then **`SSH2_FXP_CLOSE I:6` hang 124** — no CLOSE reply / listing / get / put; ping-after-sftp **3/3**; glass **PHOTO 3 4 9**): after a successful **parkable-pipe** `write` (`i64Total > 0 && fPark`), **rtl yield** so parent `server_loop2` can `read(pout[0])` → type 94 → TCP POLLOUT (CLOSE STATUS). Ram-file GET/PUT does not yield. Keep park-then-yield on empty `poll(-1)`, vfs-first close, `fPipePollin` readable-bytes, fd-1 overlay, `*at` dirfd join, 250 ready-break yield. **Not** 248 global unacked-OR. KERNEL-only vs 252 (sshd/dash hashes **UNCHANGED**). Keep 247 glass `photo 3 4 9`. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / pwd / READDIR / CLOSE hang ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` on `:22` (hog). UDP :7/:9 OK. After flash prefer `./scripts/gj-lab-ssh-capture.sh` (klog immediately after ssh1). Then try `sftp` (not `nc`).

| Hold | Expect after flash (253 — title dim `photo 3 4 9`; photograph those three; UDP :9; try **two** `ssh true`; then `sftp -b` pwd/ls/get/put) |
|------|--------|
| title | `STATUS (static) v0.1.253` · dim `photo 3 4 9` |
| 1 | `M0 OK` · **no** `USER KILL #GP` |
| 2 | `TE mode=…` (193/197 later `TE_DISARM`) |
| 3 | `UDX xhci PASS rs=0` |
| 4 | live `UDX inj=` `tx=` `lnk=1` |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |
| 9 | `TCP22 syn= est= ack= acc= rtx= id= sk=` (handshake glass; `id=` ident L2 TX) |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS=1). Dual DoD B **OPEN** until host **interactive SSH login**.

**Pack (253):** KERNEL `e12c3599223e77752fd78674f47f4ef99075527a67ad5d252ac0f50e8dfb8497` · sshd `3bb7fbf615b339faa27c87bfd0b930e9fa99b4ee4ec9a60ed492823c4bcc2d25` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `4cae6531ae1302f7d00fe1cb7e910586796544eefcd2a92f3d6253b7639e5918`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39054208B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash/rtl/xhci hashes **UNCHANGED** vs 249–252 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.253 host (2026-09-12 · GOP not photographed · `/tmp/gj253-lab-ssh-capture`):** klog `main: image version=0.1.253` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 3.83 ms), arping **2/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 156380 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **98** eow + type **96** eof + type **97** close + **Exit status 0**. klog after-ssh1 **EOF 162615 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0. Second `ssh`: same **Authenticated** + type **91** + type **99** + type **98**×2 + type **96** + type **97** + **Exit status 0**. klog after-ssh2 **EOF 169749 B**: `ident22 tx slot=3 cb=22 land=1 id=27`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0. ping-after **2/3**. Then `sftp -b` (`pwd` / `ls` / get / put): **Authenticated** + type **91** + **Remote version: 3** + **Received limits reply T:201** + **`SSH2_FXP_REALPATH . -> /home/jay`** + **`sftp> pwd`** **`Remote working directory: /home/jay`** + **`sftp> ls`** + **`Sending SSH2_FXP_READDIR I:4`** + **Received 3 SSH2_FXP_NAME** + **`Sending SSH2_FXP_READDIR I:5`**; hang **124** (SIGTERM 15) — **no** I:5 STATUS / EOF / **CLOSE I:6** / printed listing / get / put / `got-ak`. **REGRESSION vs 252:** 252 landed READDIR I:5 STATUS 1 EOF then CLOSE I:6 hang; 253 never returned EOF STATUS. Pipe-write rtl yield starved the next FXP reply (248-class). klog after-sftp **EOF 171686 B**: `ident22 tx slot=4 cb=22 land=1 id=53`, wait4 166 status=0 then 167 **0xff00**, zombies 168/166 **code=0** 167/165 **255**. ping-after-sftp **3/3** (slow ~1–1.8 s). File transfer still OPEN. No `ssh -t`. `true` / pwd / READDIR ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.252** · debug · 252 sftp CLOSE hang (login OPEN)

**0.1.252 pack.** vs 251 host (both `ssh true` **Exit status 0**; sftp **pwd** `/home/jay` then **`ls`**: HANDLE + READDIR I:4 **3 NAME** + I:5 STATUS 1 EOF then **`SSH2_FXP_CLOSE I:6` hang 124** — no CLOSE reply / listing / get / put; ping-after-sftp **3/3**): pipe-only `poll(-1)` **parks then rtl yield** (yield-before-park lost FXP_INIT; park with no rtl left UDX :22 ACKs unrun so CLOSE STATUS never TX). Relative `openat` / `newfstatat` / `unlinkat` / `mkdirat` join live dirfd path. Keep vfs-first close, `fPipePollin` readable-bytes, fd-1 overlay, 250 ready-break yield. **Not** 248 global unacked-OR. KERNEL-only vs 251 (sshd/dash hashes **UNCHANGED**). Keep 247 glass `photo 3 4 9`. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / pwd / READDIR / CLOSE hang ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

**Pack (252):** KERNEL `86a05a8e75384fa2eb645e548eb8294dfa290dbb685a573813fef5abaa279668` · sshd `3bb7fbf615b339faa27c87bfd0b930e9fa99b4ee4ec9a60ed492823c4bcc2d25` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `21e4abde9ffa9c6835cdf30c7c17412e6bac4b90964abba54f6c5f34bb584c0f`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39053944B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash/rtl/xhci hashes **UNCHANGED** vs 249–251 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.252 host (2026-09-12 · glass `/home/jay/Pictures/20260912_105421.JPG` · `/tmp/gj252-lab-ssh-capture`):** klog `main: image version=0.1.252` MATCH. Glass title **`STATUS (static) v0.1.252 PHOTO 3 4 9`**. Hold **3** `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold **4** `UDX INJ=4796 TX=665 LNK=1`. Hold **9** `TCP22 SYN=0 EST=0 ACK=180 ACC=3 RTX=0 ID=104 SK=3` (post-ssh; `ACC=3` matches two `true` + sftp). `M0 OK` · `TE_DISARM` · `IP 10.200.125.50 :22` · `DOD A=OPEN B=OPEN`. No `USER KILL`. Host **10.200.125.103** `enp7s0`. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 908 ms), arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 156380 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0**. klog after-ssh1 **EOF 162618 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0**. klog after-ssh2 **EOF 168352 B**: `ident22 tx slot=3 cb=22 land=1 id=31`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0. ping-after **3/3**. Then `sftp -b` (`pwd` / `ls` / get / put): **Authenticated** + type **91** + **rcvd adjust** + type **99** + **Remote version: 3** + **Received limits reply T:201** + **`SSH2_FXP_REALPATH . -> /home/jay`** + **`sftp> pwd`** **`Remote working directory: /home/jay`** + **`sftp> ls`** + **`Sending SSH2_FXP_READDIR I:4`** + **Received 3 SSH2_FXP_NAME** + **READDIR I:5** + **SSH2_FXP_STATUS 1** (EOF) + **`SSH2_FXP_CLOSE I:6`**; hang **124** (SIGTERM 15) — **no** CLOSE reply / printed listing / `ls /home/jay` / get / put / `got-ak`. **vs 251:** same named hole (HANDLE+READDIR+EOF then CLOSE hang). Pipe-only `poll(-1)` park-then-rtl-yield **did not** return FXP_CLOSE status. klog after-sftp **EOF 171689 B**: `ident22 tx slot=4 cb=22 land=1 id=60`, wait4 166 status=0 then 167 **0xff00**, zombies 168/166 **code=0** 167/165 **255**. ping-after-sftp **3/3**. File transfer still OPEN. No `ssh -t`. `true` / pwd / READDIR ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.251** · debug · 251 sftp CLOSE hang (login OPEN)

**0.1.251 pack.** vs 250 host (both `ssh true` **Exit status 0**; sftp **pwd** `/home/jay` then **`ls`**: HANDLE + READDIR I:4 **3 NAME** + I:5 STATUS 1 EOF then **`SSH2_FXP_CLOSE I:6` hang 124** — no CLOSE reply / listing / get / put; ping-after-sftp **2/3**): `LINUX_NR_close` / `close_range` **vfs_ram first** if the calling USER tab owns the fd (OPENDIR dirfd not stolen by leftover ESTAB alias); `fPipePollin` latches only when a parkable listed POLLIN has `vfs_ram_bytes_readable > 0` (idle perr[0] must not skip ESTAB POLLOUT rtl for CLOSE status after NAME/EOF). Keep fd-1 overlay and 250 ready-break yield. **Not** 248 global unacked-OR. KERNEL-only vs 250 (sshd/dash hashes **UNCHANGED**). Keep 247 glass `photo 3 4 9`. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / pwd / READDIR / CLOSE hang ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

**Pack (251):** KERNEL `c049c676c8df814f41953cbbb524abb9cd8f6d590758fd594198d77958395e16` · sshd `3bb7fbf615b339faa27c87bfd0b930e9fa99b4ee4ec9a60ed492823c4bcc2d25` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `11b71583bc3d3abc8ab87d3720857ae8e4ac21620fd41ac7eff00ab9a913136c`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39043816B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash/rtl/xhci hashes **UNCHANGED** vs 249–250 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.251 host (2026-09-11 · GOP not photographed · `/tmp/gj251-lab-ssh-capture`):** klog `main: image version=0.1.251` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 514 ms), arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 156380 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0**. klog after-ssh1 **EOF 162615 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0**. klog after-ssh2 **EOF 168349 B**: `ident22 tx slot=3 cb=22 land=1 id=30`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0. ping-after **2/3**. Then `sftp -b` (`pwd` / `ls` / get / put): **Authenticated** + type **91** + **rcvd adjust** + type **99** + **Remote version: 3** + **Received limits reply T:201** + **`SSH2_FXP_REALPATH . -> /home/jay`** + **`sftp> pwd`** **`Remote working directory: /home/jay`** + **`sftp> ls`** + **`Sending SSH2_FXP_READDIR I:4`** + **Received 3 SSH2_FXP_NAME** + **READDIR I:5** + **SSH2_FXP_STATUS 1** (EOF) + **`SSH2_FXP_CLOSE I:6`**; hang **124** (SIGTERM 15) — **no** CLOSE reply / printed listing / `ls /home/jay` / get / put / `got-ak`. **vs 250:** same named hole (HANDLE+READDIR+EOF then CLOSE hang). vfs-first `close` + `fPipePollin` readable-bytes **did not** return FXP_CLOSE status. klog after-sftp **EOF 171686 B**: `ident22 tx slot=4 cb=22 land=1 id=59`, wait4 166 status=0 then 167 **0xff00**, zombies 168/166 **code=0** 167/165 **255**. ping-after-sftp **3/3**. File transfer still OPEN. No `ssh -t`. `true` / pwd / READDIR ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.250** · debug · 250 sftp READDIR then CLOSE hang (login OPEN)

**0.1.250 pack.** vs 249 host (both `ssh true` **Exit status 0**; sftp **pwd** `/home/jay` then **`ls` hang 124** — **no** `Sending SSH2_FXP_READDIR`; OPENDIR HANDLE never returned; ping-after-sftp **3/3**): mixed ppoll **yields rtl** when ESTAB POLLOUT is wanted-and-clear **and** `pout[0]` has no POLLIN (HANDLE TX after NAME) even if some pipe is POLLOUT-ready; keep fd-1 overlay; child pipe-only NAME drain still skips rtl (**not** 248 global unacked-OR). vfs open stores CLOEXEC/NONBLOCK/WRONLY/RDWR; `O_CREAT|O_EXCL` → `-EEXIST`; `F_GETFL` reports ram ACCMODE. KERNEL-only vs 249 (sshd/dash hashes **UNCHANGED**). Keep 247 glass `photo 3 4 9`. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / pwd / ls ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

**Pack (250):** KERNEL `e030c9c58a633330f1fd9a6baadd7ca93406e13c40cc1cc12dbc005df487e59e` · sshd `3bb7fbf615b339faa27c87bfd0b930e9fa99b4ee4ec9a60ed492823c4bcc2d25` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `7ff30fe54a6461f933b6eae4f94249bb34e687a3ecf29b14f37a49f061bbc42d`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39043456B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash/rtl/xhci hashes **UNCHANGED** vs 249 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.250 host (2026-09-11 · GOP not photographed · `/tmp/gj250-lab-ssh-capture`):** klog `main: image version=0.1.250` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq1 1807 ms), arping **2/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 156498 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **98** eow + type **96** eof + type **97** close + **Exit status 0** (13.2s). klog after-ssh1 **EOF 162733 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0** (18.8s). klog after-ssh2 **EOF 168467 B**: `ident22 tx slot=3 cb=22 land=1 id=27`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0. ping-after **3/3**. Then `sftp -b` (`pwd` / `ls` / get / put): **Authenticated** + type **91** + **rcvd adjust** + type **99** + **Remote version: 3** + **Received limits reply T:201** + **`SSH2_FXP_REALPATH . -> /home/jay`** + **`sftp> pwd`** **`Remote working directory: /home/jay`** + **`sftp> ls`** + **`Sending SSH2_FXP_READDIR I:4`** + **Received 3 SSH2_FXP_NAME** + **READDIR I:5** + **SSH2_FXP_STATUS 1** (EOF) + **`SSH2_FXP_CLOSE I:6`**; hang **124** (SIGTERM 15) — **no** CLOSE reply / printed listing / `ls /home/jay` / get / put / `got-ak`. **Past 249:** 249 hung before READDIR (HANDLE never returned); 250 HANDLE+READDIR+EOF landed, then CLOSE hang. Named hole: FXP_CLOSE status never returned. klog after-sftp **EOF 171686 B**: `ident22 tx slot=4 cb=22 land=1 id=55`, wait4 166 status=0 then 167 **0xff00**, zombies 168/166 **code=0** 167/165 **255**. ping-after-sftp **2/3**. File transfer still OPEN. No `ssh -t`. `true` / pwd / READDIR ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.249** · debug · 249 sftp pwd then ls OPENDIR hang (login OPEN)

**0.1.249 pack.** vs 248 host (both `ssh true` **Exit status 0**; sftp hang **124** at **`Sending SSH2_FXP_REALPATH "."`** — **no** Connected / pwd; **REGRESSION vs 247** pwd then ls): mixed ppoll **no longer rtl-yields** when a parkable pipe is POLLOUT-ready (restore 247 REALPATH); keep fd-1 POLLOUT overlay (`send_handle`); `truncate` / `futimesat` wired; `statfs` namelen/frsize at Linux offsets 64/72. libcgj **RELINK** (statfs/statvfs 120-byte kernel layout; `readdir` bounded by `d_reclen`; `fdopendir` `fstat`+CLOEXEC). Keep 247 glass `photo 3 4 9`, 246 ABI. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / pwd / ls ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

**Pack (249):** KERNEL `76371b97b516e3fb093b6392b91c6fa607844103d707d21fe1e2a3622f96586e` · sshd `3bb7fbf615b339faa27c87bfd0b930e9fa99b4ee4ec9a60ed492823c4bcc2d25` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `512018adb66c50bbb4d209d610fd6c19fb3b4debdd9afd1d4fd90ac3edd5a5e1`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39040144B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd **RELINKED** vs 246–248 `0fc4e14d…`. dash/rtl/xhci hashes **UNCHANGED**. Dual DoD **A/B OPEN**.

**0.1.249 host (2026-09-11 · GOP not photographed · `/tmp/gj249-lab-ssh-capture`):** klog `main: image version=0.1.249` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 156498 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **98** eow + type **96** eof + type **97** close + **Exit status 0** (7.2s). klog after-ssh1 **EOF 162733 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0** (10.7s). klog after-ssh2 **EOF 168467 B**: `ident22 tx slot=3 cb=22 land=1 id=26`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0. ping-after **3/3**. Then `sftp -b` (`pwd` / `ls` / get / put): **Authenticated** + type **91** + **rcvd adjust** + type **99** + **Remote version: 3** + **Received limits reply T:201** + **`SSH2_FXP_REALPATH . -> /home/jay`** + **`sftp> pwd`** **`Remote working directory: /home/jay`** + **`sftp> ls`**; hang **124** (SIGTERM 15) — **no** `Sending SSH2_FXP_READDIR` / FXP_NAME / listing / get / put / `got-ak`. **Restored vs 248:** 248 hung at Sending REALPATH (no pwd); 249 matches **247** (pwd then ls OPENDIR hang). Named hole: OPENDIR `send_handle` never returned. klog after-sftp **EOF 171686 B**: `ident22 tx slot=4 cb=22 land=1 id=54`, wait4 166 status=0 then 167 **0xff00**, zombies 168/166 **code=0** 167/165 **255**. ping-after-sftp **3/3**. File transfer still OPEN. No `ssh -t`. `true` / pwd / ls ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.248** · debug · 248 sftp REALPATH hang (login OPEN; vs 247 REGRESSION)

**0.1.248 pack.** vs 247 host (both `ssh true` **Exit status 0**; sftp **pwd** `/home/jay` then **`ls` hang 124** — **no** `Sending SSH2_FXP_READDIR`; OPENDIR handle never returned; ping-after-sftp **3/3**): leftover ESTAB overlay force-POLLOUT now covers **any parkable pipe** (internal-sftp **fd 1** `send_handle`, not only pin[1] fd 5–20); mixed ppoll still **yields rtl** if ESTAB is unacked even when pipe POLLOUT is ready. KERNEL-only vs 247 (sshd/dash hashes **UNCHANGED**). Keep 247 glass `photo 3 4 9`, 246 ABI (getdents no-bind, `O_DIRECTORY`, ram read loop). POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / pwd / ls ≠ login. **0.2.0** reserved (Linux-ABI net + SSH login + file transfer + USB write).

**Pack (248):** KERNEL `0f67e7c6fff572a9ea2a38ccf3448831baddcd7cc2376a7623276ccc12b10a56` · sshd `0fc4e14d5bf5fdb2543b329ad122a66b09d4b46c45a4c773bf887fd00d246b95` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `dc7adc736285b82d8535f825588e53d2b31e8028ab74b2d590051f530d867479`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39030488B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash hashes **UNCHANGED** vs 246–247 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.248 host (2026-09-10 · GOP not photographed · `/tmp/gj248-lab-ssh-capture`):** klog `main: image version=0.1.248` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **3/3** (seq3 2010 ms), arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **FAIL timed out**. UDP :9 boot **EOF 156498 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0** (11.1s). klog after-ssh1 **EOF 162647 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **98** eow + type **96** + type **97** + **Exit status 0**. klog after-ssh2 **EOF 168381 B**: `ident22 tx slot=3 cb=22 land=1 id=30`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0. ping-after **3/3**. Then `sftp -b` (`pwd` / `ls` / get / put): **Authenticated** + type **91** + **rcvd adjust** + type **99** + **Remote version: 3** + **Received limits reply T:201** + **`Sending SSH2_FXP_REALPATH "."`**; hang **124** (SIGTERM 15) — **no** `SSH2_FXP_REALPATH . -> /home/jay` / `Connected` / `sftp> pwd` / READDIR / FXP_NAME / listing / get / put / `got-ak`. **REGRESSION vs 247:** 247 completed REALPATH + **pwd** `/home/jay` then hung on **ls** (no READDIR); 248 never returned REALPATH. Named hole: mixed ppoll **yields rtl** on unacked ESTAB even when pipe POLLOUT is ready — starves the REALPATH reply path. klog after-sftp **EOF 171600 B**: `ident22 tx slot=4 cb=22 land=1 id=56`, wait4 166 status=0 then 167 **0xff00**, zombies 168/166 **code=0** 167/165 **255**. ping-after-sftp **3/3**. File transfer still OPEN. No `ssh -t`. `true` / REALPATH hang ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.247** · debug · 246 ABI + glass photo 3 4 9 (login OPEN)

**0.1.247 pack.** vs 246 pack (246 **not** host-probed; 245 host both `ssh true` **Exit status 0**; sftp **pwd** then **READDIR hang 124**): STATUS title stays `STATUS (static) v0.1.247` (stamp grep unchanged) plus dim **`photo 3 4 9`**; holds **3 / 4 / 9** paint a dim `3 ` `4 ` `9 ` prefix. KERNEL-only vs 246 (sshd/dash hashes **UNCHANGED**). Keep 246 ABI (getdents no-bind, `O_DIRECTORY`, ram read loop, `utimensat(fd,NULL)`, SCM recv, TIOCNOTTY vfs, unique-slave ENXIO, setsid clear ctty). POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / pwd / READDIR ≠ login. **0.2.0** reserved.

**Pack (247):** KERNEL `1170e950a0f75a2d1696893eac94433431220b4507498e7a4b175047464e9f2d` · sshd `0fc4e14d5bf5fdb2543b329ad122a66b09d4b46c45a4c773bf887fd00d246b95` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `25c33761bfca369a28092af1180ea7072a03942f7e819e99ce083232d11b16aa`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39028768B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd/dash hashes **UNCHANGED** vs 246 (KERNEL-only). Dual DoD **A/B OPEN**.

**0.1.247 host (2026-09-10 · glass `/home/jay/Pictures/20260910_191519.JPG` · `/tmp/gj247-lab-ssh-capture`):** klog `main: image version=0.1.247` MATCH. Host **10.200.125.103** `enp7s0`. Glass title **`STATUS (static) v0.1.247 photo 3 4 9`**. Hold **3** `UDX xhci PASS rs=0 iman=1 irq=PASS ccs=1`. Hold **4** `UDX inj=79 tx=0 lnk=1` (boot photo; TX later). Hold **9** `TCP22 syn=0 est=0 ack=0 acc=0 rtx=0 id=0 sk=0` (pre-ssh). `M0 OK` · `TE_DISARM` · `IP 10.200.125.50 :22` · `DoD A=OPEN B=OPEN`. No `USER KILL`. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 156498 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0**. klog after-ssh1 **EOF 162825 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** + type **96** + type **97** + **Exit status 0**. klog after-ssh2 **EOF 168559 B**: `ident22 tx slot=3 cb=22 land=1 id=29`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0. ping-after **3/3**. Then `sftp -b` (`pwd` / `ls` / get / put): **Authenticated** + type **91** + **rcvd adjust** + type **99** + **Remote version: 3** + **Received limits reply T:201** + **`SSH2_FXP_REALPATH . -> /home/jay`** + **`sftp> pwd`** **`Remote working directory: /home/jay`** + **`sftp> ls`**; hang **124** (SIGTERM 15) — **no** `Sending SSH2_FXP_READDIR` / FXP_NAME / listing / get / put / `got-ak`. vs 245: 245 sent **READDIR I:4** then hung; 247 hangs on **ls** before READDIR (OPENDIR handle never returned). klog after-sftp **EOF 171778 B**: `ident22 tx slot=4 cb=22 land=1 id=57`, wait4 166 status=0 then 167 **0xff00**, zombies 168/166 **code=0** 167/165 **255**. ping-after-sftp **3/3**. File transfer still OPEN. No `ssh -t`. `true` / pwd / ls ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.246** · debug · 245 sftp pwd then ls READDIR hang (login OPEN)

**0.1.246 pack.** vs 245 host (both `ssh true` **Exit status 0**; `sftp` **pwd** `/home/jay` then **`SSH2_FXP_READDIR I:4` hang 124** no FXP_NAME / listing / get / put): `getdents64` no USER bind (242-class); `O_DIRECTORY` decoded; ram `read()` loops like write; `utimensat(fd, NULL)` not EFAULT; SCM_RIGHTS recv writes a cmsg; `TIOCGSID`/`TIOCGDEV` forwarded; `TIOCNOTTY` reaches vfs; `TIOCSCTTY` stores `TIOCGDEV` rdev (not dummy 1); `/dev/tty` no unique-slave fallback; `setsid` clears PCB ctty; `truncate`/`futimesat` `set_cold`; pgrp wait-table walk (no sigframe); libcgj `opendir` via `openat` (sshd **RELINK**). Keep 244 `pin[1]` POLLOUT/poll-kick, 243 getcwd no-bind, 241 poll-tab, 239 238-revert. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / pwd / READDIR ≠ login. **0.2.0** reserved.

**Pack (246):** KERNEL `6f4bb367bb25749b20ede6b0131fe5e7973c7501b3475c7070701e7b836f04f8` · sshd `0fc4e14d5bf5fdb2543b329ad122a66b09d4b46c45a4c773bf887fd00d246b95` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `b0719e1b56bf4fe00e4d064875c93a019c7f2ddcabcbd8e58c4c612b0159853a`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39026592B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). sshd **RELINKED** vs 243–245 `db7fb3b3…`. Dual DoD **A/B OPEN**. 246 **not** host-probed.

## Prior fly — **v0.1.245** · debug · 244 sftp Connected + REALPATH /home/jay (login OPEN)

**0.1.245 pack.** vs 244 host (both `ssh true` **Exit status 0**; `sftp` **Connected** + **limits T:201** + **REALPATH `.` → `/home/jay`**; no `sftp>` / get / put): `vfs_ram_open_flags` honors **O_TRUNC** (0x200) for sftp put; ram `write()` loops so a 32 KiB chunk is not a 256-byte bounce; `/dev/tty` with no ctty is **`-ENXIO`**; getdents `.` `..` `/home/jay` kept; TIOCGPGRP/TIOCSPGRP vfs-first. Keep 244 `pin[1]` POLLOUT/poll-kick, 243 getcwd no-bind, 241 poll-tab, 239 238-revert. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Packed sshd/dash hashes **UNCHANGED** vs 244 (KERNEL-only). Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / Connected / REALPATH ≠ login. **0.2.0** reserved.

**Pack (245):** KERNEL `c9cde49ee522ca0ecd44a1b8a86f041b504a0b1d671f128abfae30d80921ca4e` · sshd `db7fb3b3ddd991b839da3b76acb74231e5801685b003bc403237692bc5abaa53` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `c24dc191b36ba59c2ba17316a921c59ba408ef5f5db58ca9775a9ab7e1c42698`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39016576B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.245 host (2026-09-10 · GOP not photographed · `/tmp/gj245-lab-ssh-capture`):** klog `main: image version=0.1.245` MATCH. Host **10.200.125.103** `enp7s0`. Boot ping **2/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 156555 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0**. klog after-ssh1 **EOF 162790 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **98** eow + type **96** + type **97** + **Exit status 0**. klog after-ssh2 **EOF 168524 B**: `ident22 tx slot=3 cb=22 land=1 id=29`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0, zombies 164/162 **code=0** 163/161 **255**. ping-after **2/3** (1503–1606 ms). Then `sftp -b` (`pwd` / `ls` / `ls /home/jay` / get `authorized_keys` / put `gj245-put.txt`): **Authenticated** + type **91** + **rcvd adjust** + type **99** + **Remote version: 3** + **Received limits reply T:201** (handle 1019) + **`SSH2_FXP_REALPATH . -> /home/jay`** + **`sftp> pwd`** **`Remote working directory: /home/jay`** + **`sftp> ls`** **`Sending SSH2_FXP_READDIR I:4`**; hang **124** (SIGTERM 15) — **no** FXP_NAME / directory listing / get / put / `got-ak`. Batch `-b` does not print `Connected to` (VERSION+limits+REALPATH still landed). klog after-sftp **EOF 171683 B**: `ident22 tx slot=4 cb=22 land=1 id=54`, wait4 166 status=0 then 167 **0xff00**, zombies 168/166 **code=0** 167/165 **255**. ping-after-sftp **0/3** (100% loss); UDP :9 still pulled — not 238-class klog death. Later ping **3/3** recovered. vs 244 stdin-EOF after REALPATH (no `sftp>`): 245 batch **lands `sftp>` + pwd** then hangs on **ls READDIR** (OPENDIR handle returned; no READDIR reply). File transfer still OPEN. No `ssh -t`. `true` / pwd / READDIR ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.244** · debug · 243 sftp VERSION then limits@ hang (login OPEN)

**0.1.244 pack.** vs 243 host (both `ssh true` **Exit status 0**; `sftp` **Remote version: 3** then **limits@ hang 124** no `Received limits reply` / `Connected`): leftover ESTAB overlay on fd 5–20 zeroed POLLOUT on `pin[1]` after VERSION ~356 B unacked; vfs pipe write now kicks **poll** waiters (not only `read()`); one-slot wake no longer lets `PIPE_TAG_RD` steal POLL pending; `getrlimit` HOT COW-break copy-out, NOFILE 1024. Keep 243 getcwd no-bind, 241 poll-tab, 240 lost-wake, 239 238-revert. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Packed sshd/dash hashes **UNCHANGED** vs 243 (KERNEL-only). Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / VERSION / limits@ / Connected ≠ login. **0.2.0** reserved.

**Pack (244):** KERNEL `4efe798866555edf33a99a9b0943873ed33f820b3d67f680a7992a183fc6a18d` · sshd `db7fb3b3ddd991b839da3b76acb74231e5801685b003bc403237692bc5abaa53` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `f0a4d2303519a5d6778a83226c90541ffc48bce1d6cafe143b5ceb5d037e23c1`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39005944B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.244 host (2026-09-10 · GOP not photographed · `/tmp/gj244-lab-ssh-capture`):** klog `main: image version=0.1.244` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 156550 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0**. klog after-ssh1 **EOF 164097 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** eow + type **96** + type **97** + **Exit status 0**. klog after-ssh2 **EOF 168431 B**: `ident22 tx slot=3 cb=22 land=1 id=29`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0, zombies 164/162 **code=0** 163/161 **255**. ping-after **3/3**. Then `sftp jay@` (`</dev/null`): **Authenticated** + type **91** + **rcvd adjust** + type **99** + **Remote version: 3** + **Received limits reply T:201** (handle 1019) + **`Connected to 10.200.125.50.`** + **`SSH2_FXP_REALPATH . -> /home/jay`**; then host rfd 4 **Broken pipe** (stdin EOF, not 225) + type **96** + type **98** exit-status; hang **124** (SIGTERM 15) — **no** `sftp>` / get / put. klog after-sftp **EOF 171723 B**: `ident22 tx slot=4 cb=22 land=1 id=55`, wait4 166 status=0 then **168 status=0** then 167 **0xff00**, zombies 168/166 **code=0** 167/165 **255**. ping-after-sftp **3/3** (slow ~2.2–2.8 s). vs 243 VERSION then limits@ hang: 244 **lands limits reply + Connected + REALPATH `/home/jay`**. vs 241 Connected then REALPATH hang (no path back): 244 returns the name. File transfer still OPEN. No `ssh -t`. `true` / Connected / REALPATH ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.243** · debug · 242 sftp 99 hang lost Connected (login OPEN)

**0.1.243 pack.** vs 242 host (both `ssh true` **Exit status 0**; `sftp` **91+93+99** hang **124** no INIT/VERSION/`Connected`; ping-after-sftp **2/3**): SSH/sFTP Linux ABI — `chown`/`lchown`/`fchownat` `set_cold` + `vfs_ram_chown` (were PATH_NONE **ENOSYS**); `chmod` stores mode; getcwd/chdir/lstat **no USER bind** (242 bind lost Connected); vfs getdents `.` `..` `/home/jay` + inode uid/gid; PTY ISIG/`TIOCSIG`/SIGWINCH via `except_send_sig_pgrp`; TCSETS/winsz persist `vfs_ram_ioctl`; `setsid`/`getsid`/`getpgid` per-PCB; PCB `u32CttyRdev`; libcgj `grantpt` calls `chown`; sshd **RELINKED**. Keep 241 poll-tab, 240 lost-wake, 239 238-revert. POLLOUT still probe **32**. `linux_cold_net.c` NO-EDIT. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / Connected / REALPATH ≠ login. **0.2.0** reserved.

**Pack (243):** KERNEL `fe563feb759d6b7528cc34340e4a630cec012cefbc679fcef36e56ebfdbd6cb3` · sshd `db7fb3b3ddd991b839da3b76acb74231e5801685b003bc403237692bc5abaa53` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bcd9c4322a6601816d022fb077e0ab0b3f6f15bf376a957ecf89b55c75f01c6e` · img `5a310d8afffa628cdfdb68f03aac4db4996c16bea46bd589e4a9eb89aa6972ce`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39004912B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.243 host (2026-09-10 · GOP not photographed · `/tmp/gj243-lab-ssh-capture`):** klog `main: image version=0.1.243` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 156550 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **98** eow + type **96** eof + type **97** close + **Exit status 0**. klog after-ssh1 **EOF 162788 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0**. klog after-ssh2 **EOF 168522 B**: `ident22 tx slot=3 cb=22 land=1 id=27`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0, zombies 164/162 **code=0** 163/161 **255**. ping-after **3/3**. Then `sftp jay@`: **Authenticated** + type **91** + **rcvd adjust** + type **99** subsystem accepted + **Remote version: 3** + extension list + **Sent message limits@openssh.com**; hang **124** (SIGTERM 15) — **no** `Received limits reply` / `Connected to` / `FXP_REALPATH` / `sftp>`; **not** 225 Bad packet length. klog after-sftp **EOF 171681 B**: `ident22 tx slot=4 cb=22 land=1 id=53`, `skip_copy`, wait4 166 status=0 then 167 **0xff00**, zombies 168 **code=0** 167/165 **255**; no `/bin/true`. ping-after-sftp **1/3** (seq1 1292 ms; not 238 L3 FAIL). vs 242 sftp 99 hang no VERSION: 243 **lands FXP_INIT/VERSION** (getcwd no-bind recovered 241-class VERSION) then hangs on **limits@** (241 got limits reply + Connected then REALPATH). L3 still answers. No `ssh -t`. `true` / VERSION / limits@ ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.242** · debug · 241 sftp Connected then REALPATH hang (login OPEN)

**0.1.242 pack.** vs 241 host (both `ssh true` **Exit status 0**; `sftp` INIT/VERSION/`Connected to` then **FXP_REALPATH "."** hang **124** no `sftp>`): REALPATH `"."` is `getcwd` then skip `"."`; child re-parks on `poll(0,-1)` for the second `pin[1]` write. `lstat` now `vfs_ram_lstat`; USER bind on getcwd/chdir/stat; `chdir` any `vfs_ram_access` dir (seeded `/home/jay`); fast `S_IFDIR` for `/` `.` `/home` `/home/jay`; libc `lstat` NR 6 and `PATH_MAX` ≥4096. Keep 241 poll-tab, 240 lost-wake, 239 238-revert. POLLOUT still probe **32**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / Connected / REALPATH ≠ login. **0.2.0** reserved.

**Pack (242):** KERNEL `eb79b702f2225a2cc41f69333101e83ea86dac64f1941a74262c3cfe393142c6` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `3498a186d62cb242f68a69fd4a6effb11ce6155810fe724319db83afa9050f23`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39098984B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.242 host (2026-09-09 · GOP not photographed · `/tmp/gj242-lab-ssh-capture`):** klog `main: image version=0.1.242` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163477 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **98** eow + type **96** eof + type **97** close + **Exit status 0** (10.2s). klog after-ssh1 **EOF 169715 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0** (8.8s). klog after-ssh2 **EOF 175449 B**: `ident22 tx slot=3 cb=22 land=1 id=26`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0, zombies 164/162 **code=0** 163/161 **255**. ping-after **3/3**. Then `sftp jay@`: **Authenticated** + type **91** + **rcvd adjust** + type **99** subsystem accepted; hang **124** (SIGTERM 15) — **no** `Remote version` / `Connected to` / FXP_INIT / VERSION / `FXP_REALPATH` / `sftp>`; **not** 225 Bad packet length. klog after-sftp **EOF 178490 B**: `ident22 tx slot=4 cb=22 land=1 id=53`, `skip_copy`, wait4 166 status=0 then 167 **0xff00**, zombies 168 **code=0** 167/165 **255**; no `/bin/true`. ping-after-sftp **2/3** (seq1–2 ~513–522 ms; not 238 L3 FAIL). vs 241 sftp Connected then REALPATH hang: getcwd/lstat/chdir cut **did not land NAME** and **lost Connected** (back to 237-class 99 hang). Packed sshd/dash hashes unchanged vs 241 (KERNEL-only). L3 still answers. No `ssh -t`. `true` / 99 / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.241** · debug · 240 sftp 99 hang (parent never write pin[1]) (login OPEN)

**0.1.241 pack.** vs 240 host (both `ssh true` **Exit status 0**; `sftp` **91+93+99** then keepalive **80/82** hang **124** no INIT/VERSION; L3 **3/3** after sftp): lost-wake did not land INIT — child `poll(0,-1)` on an empty pipe means parent never `write(pin[1])`. Nested `vfs_ram_fd_ok`/`fd_select_tab` inside `epoll_ready_mask` could zero POLLOUT on `pin[1]`; USER poll door-client bind could steal the session tab; wait-registered fork child no longer `fd_inh_keep`s the parent tab; session `pipe()` rings are not Unix98 pty. Keep 240 lost-wake, 237 park-first, 239 238-revert. POLLOUT still probe **32**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (241):** KERNEL `06401f7f98fb82f33d6cc1066edb960069406c6cc7abb87339f96b5a6af3438b` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `a16187138dced3d3393c21a1ca148cb341370310c337d267b523778cac1334e3`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39098336B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.241 host (2026-09-09 · GOP not photographed · `/tmp/gj241-lab-ssh-capture`):** klog `main: image version=0.1.241` MATCH. Host **10.200.125.103**. Boot ping **2/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163477 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **98** eow + type **96** eof + type **97** close + **Exit status 0** (3.9s). klog after-ssh1 **EOF 169712 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0** (8.2s). klog after-ssh2 **EOF 175446 B**: `ident22 tx slot=3 cb=22 land=1 id=26`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0, zombies 164/162 **code=0** 163/161 **255**. ping-after **3/3**. Then `sftp jay@`: **Authenticated** + type **91** + **rcvd adjust** + type **99** subsystem accepted + **Remote version: 3** + extension list + `limits@openssh.com` reply + **`Connected to 10.200.125.50.`** + **Sending SSH2_FXP_REALPATH "."**; then keepalive **80/82**, hang **124** (SIGTERM 15) — **no** `sftp>` prompt. klog after-sftp **EOF 178487 B**: `ident22 tx slot=4 cb=22 land=1 id=52`, `skip_copy`, wait4 166 status=0 then 167 **0xff00**, zombies 168 **code=0** 167/165 **255**; no `/bin/true`. ping-after-sftp **3/3**. vs 240 sftp 99 hang no INIT: 241 **lands FXP_INIT/VERSION/Connected** then hangs on REALPATH. L3 still answers. No `ssh -t`. `true` / Connected / REALPATH ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.240** · debug · 239 sftp 99 hang keepalives (lost-wake) (login OPEN)

**0.1.240 pack.** vs 239 host (both `ssh true` **Exit status 0**; `sftp` **91+93+99** then keepalive **80/82** hang **124** no INIT/VERSION; L3 **3/3** after sftp): pipe-only `poll(-1)` skipped pre-walk yield so the parent cannot `write(pin[1])`+kick while internal-sftp is still RUNNING; one-slot `thread_wake` pend so a kick before `thread_block` is not lost; `vfs_ram_poll_park` `schedule()`s only if still BLOCKED. Keep 237 park-first, `dup2(pipe)` not ESTAB steal, 239 238-revert (no parent-tab `fd_ok`, no privsep skip stdio-pipe, POLLOUT needs peer, LCN-before-vfs write). POLLOUT still probe **32**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (240):** KERNEL `b78160a99517fd029bd059107eed6c16d2a02e6ef06768c569129380a42bcf67` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `f3b32007f73169af9ffba5bbe2af553559822f32f429e610b5f347fe1e625cca`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39101008B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.240 host (2026-09-09 · GOP not photographed · `/tmp/gj240-lab-ssh-capture`):** klog `main: image version=0.1.240` MATCH. Host **10.200.125.103**. Boot ping **3/3** (3.8 ms), arping **2/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163477 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0** (14.6s). klog after-ssh1 **EOF 171115 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0** (12.1s). klog after-ssh2 **EOF 175449 B**: `ident22 tx slot=3 cb=22 land=1 id=29`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0, zombies 164/162 **code=0** 163/161 **255**. ping-after **3/3**. Then `sftp jay@`: **Authenticated** + type **91** + **rcvd adjust** + type **99** subsystem accepted; keepalive **80/82**; hang **124** (SIGTERM 15) — **no** `Connected to` / FXP_INIT / VERSION / `sftp>`; **not** 225 Bad packet length. klog after-sftp **EOF 178490 B**: `ident22 tx slot=4 cb=22 land=1 id=57`, `skip_copy`, wait4 166 status=0 then 167 **0xff00**, zombies 168 **code=0** 167/165 **255**; no `/bin/true`. ping-after-sftp **3/3** (slow ~2.1–2.4 s). vs 239 both `true` Exit 0 and sftp 99 then keepalives: **same class** (lost-wake cut did not land INIT). L3 still answers. No `ssh -t`. `true` / 99 / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.239** · debug · 238 ssh1 99 no 98 + L3 FAIL (login OPEN)

**0.1.239 pack.** vs 238 host (first `ssh true` **91+93+99** then hang **124** no type **98**; DUT `/bin/true` code=0; ssh2 **banner timeout** **255**; **L3 FAIL**): `fd_ok` parent-tab retarget and privsep skip of the stdio-pipe child put kthread vfs on the sshd-session tab; pipe **POLLOUT** without a peer armed `channel_handle_wfd` into EPIPE; `write` vfs-before-LCN could swallow ident/98. Revert those three; restore LCN-before-vfs write. Keep 237 park-first, `dup2(pipe)` not ESTAB steal, fork tab split, PIPEPIN. POLLOUT still probe **32**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (239):** KERNEL `8228d2058fda58b656dc8a0efee716eeebc9d6ad55436d36f8b26f4a65e85acf` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `77a73ae6f67e3b55223ec7d8a001d9e032376ee6be920ef3558af7edb67a8b26`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39098248B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.239 host (2026-09-09 · GOP not photographed · `/tmp/gj239-lab-ssh-capture`):** klog `main: image version=0.1.239` MATCH. Host **10.200.125.103**. Boot ping **1/3** (66% loss, seq2 657 ms), arping **2/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163359 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0** (8.0s). klog after-ssh1 **EOF 170997 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=158 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0** (13.9s). klog after-ssh2 **EOF 175331 B**: `ident22 tx slot=3 cb=22 land=1 id=28`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0, zombies 164/162 **code=0** 163/161 **255**. ping-after **3/3** (276–374 ms). Then `sftp jay@`: **Authenticated** + type **91** + **rcvd adjust** + type **99** subsystem accepted; keepalive **80/82**; hang **124** (SIGTERM 15) — **no** `Connected to` / FXP_INIT / VERSION / `sftp>`; **not** 225 Bad packet length. klog after-sftp **EOF 178490 B**: `ident22 tx slot=4 cb=22 land=1 id=57`, `skip_copy`, wait4 166 status=0 then 167 **0xff00**, zombies 168 **code=0** 167/165 **255**; no `/bin/true`. ping-after-sftp **3/3** (slow 736–1996 ms). vs 238 ssh1 99 no 98 hang 124 / ssh2 banner timeout / **L3 FAIL**: 239 revert recovers **both** `true` Exit 0 and L3. vs 237 both `true` Exit 0 and sftp 99 then keepalives: **same class** (INIT still never lands). L3 still answers. No `ssh -t`. `true` / 99 / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.238** · debug · 237 sftp 99 hang keepalives (pipe POLLOUT) (login OPEN)

**0.1.238 pack.** vs 237 host (both `ssh true` **Exit status 0**; `sftp` **91+93+99** then keepalive **80/82** hang **124** no INIT/VERSION; L3 **3/3** after sftp): parent `write(pin[1])` only if poll **POLLOUT** on wfd; kthread privsep pick could sit on the stdio-pipe child tab (`pin[1]` already closed); `fcntl` `set_nonblock` missed the USER tab; `write` could skip vfs. `fcntl` binds USER; `write` vfs before LCN/newsock; poll does not treat a vfs pipe as cold-net; skip stdio-pipe in privsep pick; pipe **POLLOUT** if the ring has space; `fd_ok` retargets the parent tab for a closed high fd on the child. POLLOUT still probe **32**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (238):** KERNEL `a4613ea121b7a902aec84fc72251f343016d76285f0ce7a50756726f1ae34aa4` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `41cffe458f27012be99231b2350a702e0bf68b026863c2d1fa3676c2ad09959f`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39089736B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.238 host (2026-09-09 · GOP not photographed · `/tmp/gj238-lab-ssh-capture`):** klog `main: image version=0.1.238` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **2/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163360 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** exec accepted; then **Broken pipe** on rfd 4, send type **96**, **no** type **98** exit-status, **no** `Exit status 0`, timeout **124** (SIGTERM 15). klog after-ssh1 **EOF 168471 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 pid=158 status=0x0, zombie 160 **code=0**. Second `ssh`: TCP **Connection established**, **banner timeout** **255** (no DUT `SSH-2.0`). klog after-ssh2 **0 B** (UDP :9 timeout). ping-after **0/3** Destination Host Unreachable — **L3 FAIL**. No `sftp` (wire dead). vs 237 both `true` Exit 0 and L3 **3/3** after sftp: 238 **regresses** first `true` (99 then no 98) and kills L3. Pipe POLLOUT / `fd_ok` parent retarget / vfs-before-LCN write did not land INIT and lost the close ladder. No `ssh -t`. Authenticated / 99 / DUT `true` / L3 FAIL ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.237** · debug · 236 sftp 99 hang keepalives (pipe pump) (login OPEN)

**0.1.237 pack.** vs 236 host (both `ssh true` **Exit status 0**; `sftp` **91+93+99** then keepalive **80/82** hang **124** no INIT/VERSION; L3 **3/3** after sftp): yield-before-park dropped FXP_INIT kick on pipe-only `poll(-1)`; `dup2(pipe, 0/1/2)` could skip vfs (ESTAB steal / shared fd tab). Pipe-only poll parks then schedule; `dup2(pipe)` reaches `vfs_ram_dup2`; fork child gets its own fd tab; kthread does not steal stdio-pipe tab. POLLOUT still probe **32**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (237):** KERNEL `486d045d1cb029bc23a52b382684e5e4c9912062aee0af6f795b2fa2b40886f6` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `f7327a2acb9c9047b01c1dab6fe9e1327505666966ca79cc417d50d6dabdf305`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39096864B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.237 host (2026-09-08 · GOP not photographed · `/tmp/gj237-lab-ssh-capture`):** klog `main: image version=0.1.237` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 164759 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **98** eow + type **96** eof + type **97** close + **Exit status 0** (9.3s). klog after-ssh1 **EOF 170997 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 reaped pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0** (10.0s). klog after-ssh2 **EOF 175331 B**: `ident22 tx slot=3 cb=22 land=1 id=26`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0, zombies 164/162 **code=0** 163/161 **255**. ping-after **3/3**. Then `sftp jay@`: **Authenticated** + type **91** + **rcvd adjust** + type **99** subsystem accepted; keepalive **80/82**; hang **124** (SIGTERM 15) — **no** `Connected to` / FXP_INIT / VERSION / `sftp>`; **not** 225 Bad packet length. klog after-sftp **EOF 178490 B**: `ident22 tx slot=4 cb=22 land=1 id=53`, `skip_copy`, wait4 166 status=0 then 167 **0xff00**, zombies 168 **code=0** 167/165 **255**; no `/bin/true`. ping-after-sftp **3/3** (slow ~1.1–2.1 s). vs 236 both `true` Exit 0 and sftp 99 then keepalives: pipe-pump cut same class (INIT still never lands). L3 still answers. No `ssh -t`. `true` / 99 / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.236** · debug · 235 sftp 99 hang keepalives (login OPEN)

**0.1.236 pack.** vs 235 host (both `ssh true` **Exit status 0**; `sftp` **91+93+99** then keepalive **80/82** ×3 hang **124** no INIT/VERSION; L3 **3/3** after sftp): 235 extra-hold drop + VERSION **>128** extra did not land INIT. DUT still TX **82** after 99 (ESTAB live); `167` **255** is teardown after SIGTERM, not a fatal at 99. Stamp-only fly of that object (no new TCP/LCN cut). Next named hole is DUT `do_exec_no_pty` pipe pump while keepalives work. POLLOUT still probe **32**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (236):** KERNEL `b96ca71d4ffa0af198bb2182cc980eac8ea188a7c17af3197ce4d9ab20806727` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `70c1c957107ac65d5c300ecfbf835b8e750d2d6dad41b4195dd53559fcf8ebca`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39094272B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.236 host (2026-09-08 · GOP not photographed · `/tmp/gj236-lab-ssh-capture`):** klog `main: image version=0.1.236` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163360 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **98** eow + type **96** eof + type **97** close + **Exit status 0** (14.0s). klog after-ssh1 **EOF 169509 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 reaped pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0** (20.1s). klog after-ssh2 **EOF 175243 B**: `ident22 tx slot=3 cb=22 land=1 id=25`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0, zombies 164/162 **code=0** 163/161 **255**. ping-after **3/3**. Then `sftp jay@`: **Authenticated** + type **91** + **rcvd adjust** + type **99** subsystem accepted; keepalive **80/82** ×2; hang **124** (SIGTERM 15) — **no** `Connected to` / FXP_INIT / VERSION / `sftp>`; **not** 225 Bad packet length. klog after-sftp **EOF 179802 B**: `ident22 tx slot=4 cb=22 land=1 id=52`, `skip_copy`, wait4 166 status=0 then 167 **0xff00**, zombies 168 **code=0** 167/165 **255**; no `/bin/true`. ping-after-sftp **3/3** (slow ~1.1–2.0 s). vs 235 both `true` Exit 0 and sftp 99 then keepalives: stamp-only 236 same class. Pipe pump still OPEN. L3 still answers. No `ssh -t`. `true` / 99 / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.235** · debug · 234 sftp 99 no INIT (login OPEN)

**0.1.235 pack.** vs 234 host (both `ssh true` **Exit status 0**; `sftp` **91+93+99** then hang **124** no FXP_INIT/VERSION; L3 **1/3** after sftp): internal-sftp never `open(/bin/true)` so `exec_fds` does not drop extra-hold; child `closefrom` of sole leftover identity left the session as a second ESTAB holder and then **167** `fatal` 255. Sole leftover identity drops extra-hold to **one** and vacates (closefrom skip); do not snap extras while 0/1/2 still hold (234 true **98**). FXP_VERSION is **~356 B** (`>128`, `<MSS`); one extra UDX :22 record in that window may enqueue while 99 is in ETH_TX_PULL. POLLOUT still probe **32**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (235):** KERNEL `ae4b798b67b3424dfc3c0e06b726f97b4def021503ff411406730af3c8e39677` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `a5238c6c2c0657f5d94cde25f215a80a5883e95962ae03083e8970d78e2a2a42`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39094272B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.235 host (2026-09-07 · GOP not photographed · `/tmp/gj235-lab-ssh-capture`):** klog `main: image version=0.1.235` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163360 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0** (12.6s). klog after-ssh1 **EOF 169598 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 reaped pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0** (16.6s). klog after-ssh2 **EOF 176732 B**: `ident22 tx slot=3 cb=22 land=1 id=28`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0, zombies 164/162 **code=0** 163/161 **255**. ping-after **3/3**. Then `sftp jay@`: **Authenticated** + type **91** + **rcvd adjust** + type **99** subsystem accepted; keepalive **80/82** ×3; hang **124** (SIGTERM 15) — **no** `Connected to` / FXP_INIT / VERSION / `sftp>`; **not** 225 Bad packet length. klog after-sftp **EOF 178491 B**: `ident22 tx slot=4 cb=22 land=1 id=56`, `skip_copy`, wait4 166 status=0 then 167 **0xff00**, zombies 168 **code=0** 167/165 **255**; no `/bin/true`. ping-after-sftp **3/3**. vs 234 both `true` Exit 0 and sftp 99 no INIT: 235 keeps both `true`; sftp still 99 then hang (same 167 **255** first, 168 stdin-EOF **0**). LCN extra-hold drop + VERSION **>128** extra did not land INIT. L3 still answers. No `ssh -t`. `true` / 99 / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.234** · debug · 233 ssh1 99 no 98; ssh2 no 91 (login OPEN)

**0.1.234 pack.** vs 233 host (first `ssh true` **91+93+99** then hang **124** no type **98**; DUT `/bin/true` code=0; ssh2 **52** then hang **124** no type **91**; `sftp` **91+93+99** then hang **124** no FXP_INIT; L3 **3/3** after sftp): identity `closefrom` snapped extra-hold to live names on the global LCN table and stole the sshd-session hold 232 used for **98/91**. Vacate leftover identity only when another name already holds ESTAB; do not snap remaining extras. Unique-small follow-up is `past ≤256` plus **one** extra record (not the **384** window). POLLOUT still probe **32**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (234):** KERNEL `d66d6f6f31409f37f1512522eed23b2c8600366cd62729bf0e1353cee80aa6a2` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `347f52083786374759b3d11423f7eaccda194f6a533592f6b889f79a3e3bc187`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39093296B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.234 host (2026-09-07 · GOP not photographed · `/tmp/gj234-lab-ssh-capture`):** klog `main: image version=0.1.234` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163360 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **98** eow + type **96** eof + type **97** close + **Exit status 0** (15.7s). klog after-ssh1 **EOF 169598 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 reaped pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: same **Authenticated** + type **91** + **rcvd adjust** + type **99** + type **98** exit-status + type **96** + type **97** + **Exit status 0** (16.8s). klog after-ssh2 **EOF 175332 B**: `ident22 tx slot=3 cb=22 land=1 id=29`, second `/bin/true` `0x3000080`, wait4 pid=164 status=0x0, zombies 164/162 **code=0** 163/161 **255**. ping-after **2/3**. Then `sftp jay@`: **Authenticated** + type **91** + **rcvd adjust** + type **99** subsystem accepted; hang **124** (SIGTERM 15) — **no** type **94**/FXP_INIT/`sftp>`; **not** 225 Bad packet length. klog after-sftp **EOF 178490 B**: `ident22 tx slot=2 cb=22 land=1 id=59`, `skip_copy`, zombies 166/168 **code=0** 167/165 **255**; no `/bin/true`. ping-after-sftp **1/3**. vs 233 first `true` 99 no 98 hang 124 and ssh2 no 91: 234 recovers **both** `true` Exit 0 (ssh2 also past 232 hang-124-no-98). sftp still 99 no INIT. L3 still answers. No `ssh -t`. `true` / 99 / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.233** · debug · 232 ssh2 99 no 98; sftp 99 no INIT (login OPEN)

**0.1.233 pack.** vs 232 host (first `ssh true` **Exit status 0**; ssh2 **52+91+93+99** then hang **124** no type **98**; DUT `/bin/true` code=0; `sftp` **91+93+99** then hang **124** no FXP_INIT; L3 **3/3** after sftp): unique-small follow-up after coalesced 93+99 was capped at **256**, so type **98** EAGAIN'd. Follow-up cap **384** (`3×128`) so 98/96/97 can enqueue; POLLOUT still probe **32**. sftp never `open(/bin/true)`: identity `closefrom` clamps leftover extra-hold to live names, no last-ref FIN. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (233):** KERNEL `65b78a16436a80c05f126f3487a463f45554c62c8d2460884ed4ef889768dcd2` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `47b39de8bab0b773ea6f8468474fcb5940ae82c91567c910b7e95770f679c690`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39092872B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.233 host (2026-09-07 · GOP not photographed · `/tmp/gj233-lab-ssh-capture`):** klog `main: image version=0.1.233` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **2/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163360 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** exec accepted; then Broken pipe, send type **96**, **no** type **98** exit-status, **no** `Exit status 0`, timeout **124** (SIGTERM 15). klog after-ssh1 **EOF 170998 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, wait4 reaped pid=160 status=0x0, zombie 160 **code=0** 159/157 **255**. Second `ssh`: **Authenticated** (type **52**), send type **90**, receive type **80**+**4**, then hang — **no** type **91**, **no** **93/99**, timeout **124**. klog after-ssh2 **EOF 174652 B**: `ident22 tx slot=3 cb=22 land=1 id=30`, sshd-session/auth `0x4000000`, wait4 pid=162 status=0 then pid=163 status=0xff00, zombies 162 **code=0** 163/161 **255**; **no** `/bin/true`. ping-after **3/3**. Then `sftp jay@`: **Authenticated** + type **91** + **rcvd adjust** + type **99** subsystem accepted; keepalive **80/82**; hang **124** (SIGTERM 15) — **no** type **94**/FXP_INIT/`sftp>`; **not** 225 Bad packet length. klog after-sftp **EOF 177811 B**: `ident22 tx slot=4 cb=22 land=1 id=54`, `skip_copy`, zombies 165/167 **code=0** 166/164 **255**; no `/bin/true`. ping-after-sftp **3/3**. vs 232 first `true` **Exit status 0** and ssh2 **52+91+93+99**: 233 first `true` **regresses** (99 then no 98); ssh2 **regresses** (no 91); sftp same class (99, no INIT). Follow-up cap **384** did not land type **98**. L3 still answers. No `ssh -t`. `true` / 99 / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.232** · debug · 231 ssh2 PK_OK hang no 52; sftp 91 no 93/99 (login OPEN)

**0.1.232 pack.** vs 231 host (first `ssh true` **Exit status 0**; ssh2 type **60** PK_OK then hang **124** no type **52**; `sftp` **91** then hang **124** no **93/99**; L3 **2/3** after sftp): after a last-seg **>128** (KEX / coalesced 91) POLLOUT stayed **off**, so OpenSSH `write_wait` / `write_poll` never called `send()` even though `small_second` would enqueue **52** and **93/99**. Keep POLLOUT when unique-small probe **32** would send; MSS leftover still off (not 229 remainder spin; not probe 0). Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (232):** KERNEL `642cb4ca23f4044c23a42ed7182b38b40af8b4d0b52fda06160b3cbbe1d1fae8` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `e4108be18322d6b51aed91c70d8e36bcd2bfe138651484b18408d288e8dea4c4`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39091960B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.232 host (2026-09-07 · GOP not photographed · `/tmp/gj232-lab-ssh-capture`):** klog `main: image version=0.1.232` MATCH. Host **10.200.125.103**. Boot ping **2/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163360 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0** (15.4s). klog after-ssh1 **EOF 169509 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, zombie 160 **code=0** 159/157 **255**. Second `ssh`: **Authenticated** (type **52**) + type **91** + **rcvd adjust** + type **99** exec accepted + DUT `/bin/true` zombie 164 **code=0**; then Broken pipe, **no** type **98** exit-status, timeout **124** (SIGTERM 15). klog after-ssh2 **EOF 176510 B**: `ident22 tx slot=3 cb=22 land=1 id=29`, `/bin/true` `0x3000080`, zombies 164/162 **code=0** 163/161 **255**. ping-after **1/3**. Then `sftp jay@`: **Authenticated** + type **91** + **rcvd adjust** + type **99** subsystem accepted; hang **124** (SIGTERM 15) — **no** type **94**/FXP_INIT/`sftp>`; **not** 225 Bad packet length. klog after-sftp **EOF 179668 B**: `ident22 tx slot=2 cb=22 land=1 id=57`, `skip_copy`, zombies 166/168 **code=0** 167/165 **255**; no `/bin/true`. ping-after-sftp **3/3**. vs 231 ssh2 hung at PK_OK (no 52); sftp 91 then no 93/99. 232 POLLOUT probe recovers **52+91+93+99** on ssh2 and sftp; ssh2 still no Exit 0; sftp still not a session. L3 still answers. No `ssh -t`. `true` / 99 / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.231** · debug · 230 true/sftp 91+93+99 then remote close rc 255 (login OPEN)

**0.1.231 pack.** vs 230 host (two `ssh true` **91+93+99** then DUT remote close **Exit status -1** rc **255**; DUT `/bin/true` code=0; `sftp` **91+93+99** then remote close; L3 **2/3**): `vfs_ram_dup2` onto fd 2 called `gj_linux_cold_exec_fds` before child `closefrom` so extra-hold dropped; close_range of vacated accept last-ref FINed ESTAB the parent still uses. Extra-hold until closefrom; LCN unseeded vacated close not last-ref FIN; TCP `small_second` follow-up unique-small after coalesced 93+99 so type **98** can TX; `u8Hold` close does not FIN after payload; close_range skip vacated ESTAB only (not all live net_tcp). Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (231):** KERNEL `39479ae92daf9da2e56f0cfe6ebc0f6f492510cb92c83ba3cf74e422234eb90d` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `12c5ce9c8300c378a81a083d2b30064fb414f6fd7c1e44ef6498d140bd349047`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39091960B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.231 host (2026-09-07 · GOP not photographed · `/tmp/gj231-lab-ssh-capture`):** klog `main: image version=0.1.231` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163361 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** exec accepted + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0** (20.5s). klog after-ssh1 **EOF 170999 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, zombie 160 **code=0** 159/157 **255**. Second `ssh`: banner + KEX + type **60** PK_OK then hang — **no** type **52**/Authenticated, **no** type **91**, timeout **124**. klog after-ssh2 **EOF 174653 B**: `ident22 tx slot=3 cb=22 land=1 id=31`, sshd-session/auth `0x4000000`, zombies 162 **code=0** 163/161 **255**; **no** `/bin/true`. ping-after **3/3**. Then `sftp jay@`: **Authenticated** + type **91** + **Sending subsystem: sftp** (type 98) hang **124** — **no** type **93**/`rcvd adjust`, **no** type **99**, **no** sftp INIT/`sftp>`; **not** 225 Bad packet length. klog after-sftp **EOF 177811 B**: `ident22 tx slot=2 cb=22 land=1 id=49`, `skip_copy`, zombies 165/167 **code=0** 166/164 **255**; no `/bin/true`. ping-after-sftp **2/3** (~1.0–1.3 s). vs 230 both sessions **91+99** then remote close rc **255**. 231 first `true` recovers the 228 close ladder (Exit 0); ssh2 hangs at PK_OK; sftp same class as 228 (91, no 93/99). L3 still answers. No `ssh -t`. `true` / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.230** · debug · 229 true hang 124 (ssh1 no 91; ssh2 no 99) + sftp 93+99 then L3 FAIL (login OPEN)

**0.1.230 pack.** vs 229 host (two `ssh true` timeout **124**: ssh1 no type **91**; ssh2 DUT `/bin/true` no type **99**/Exit 0; `sftp` **93+99** then hang, no INIT **94**; ping-after-sftp **L3 FAIL**): POLLOUT stayed set after a coalesced last-seg >128 so `write_wait` spun and 91 never left; odd-gen rtl occupancy (`skip_copy`); empty non-PTY pipes always EAGAIN; second OWN DMA then L3 death; UDP :9 hold sat in front of ICMP/ARP. Blocking pipes park again; POLLOUT clear while large last-seg unacked (second tiny send still allowed); even-gen rtl only; one-frame OWN; no door-empty send EAGAIN yield; live same-flow **91** not evicted; ICMP/ARP replies not behind :9 hold; l2 retry cap 5; `wait4` reaps finished `true`; exec extra-hold drop. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (230):** KERNEL `271754e6c956692d3d62faa1a595618d0341cc06b090f0e30cbf12af6452e577` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `b5c9a2e7c4447272bcb35719a3fd6a44e7884ea23b91eaabe745c58bc29274d7` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `9d4ff25c73fa103f8caa3616a13c7b2bc80a1953eacf96d2ffa698fa7f324c42`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39091088B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.230 host (2026-09-06 · GOP not photographed · `/tmp/gj230-lab-ssh-capture`):** klog `main: image version=0.1.230` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **2/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 163478 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** + type **91** + **Sending command: true** + **rcvd adjust 2097152** + type **99** exec accepted; then client EOF **96**, **Connection closed by remote host**, **Exit status -1** (rc **255**). klog after-ssh1 **EOF 169627 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, zombies 160/158/156 **code=0** 159/157 **255**. Second `ssh`: same **91** + **99** exec accepted + DUT `/bin/true`; remote close, **Exit status -1**. klog after-ssh2 **EOF 175361 B**: `ident22 tx slot=2 cb=22 land=1 id=29`, `/bin/true` `0x3000080`, zombies 164/162 **code=0** 163/161 **255**. ping-after **3/3** (~2 s). Then `sftp jay@`: **91** + **rcvd adjust** + type **99** subsystem accepted; then **Connection closed by remote host**, rc **255** — **not** 225 Bad packet length; **no** sftp INIT/`sftp>`. klog after-sftp **EOF 179801 B**: `ident22 tx slot=2 cb=22 land=1 id=58`, `skip_copy`, sshd-session/auth `0x4000000`, zombies 166/168 **code=0** 167/165 **255**; no `/bin/true`; **no** `#PF`. ping-after-sftp **2/3**. vs 229 ssh1 no 91 / ssh2 no 99 / sftp 99 then **L3 FAIL**. 230 restores **91+93+99** on both `true` and sftp; DUT then **RST/close** before exit-status / sftp INIT. L3 still answers. No `ssh -t`. Authenticated / 99 / DUT `true` / remote close ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.229** · debug · 228 sftp hang 124 (do_exec 255, no 93/99 after subsystem) (login OPEN)

**0.1.229 pack.** vs 228 host (two `ssh true` **Exit status 0**; `sftp` Authenticated then type **91** `rwindow 0` then `Sending subsystem: sftp` hang **124**, no type **93**/`rcvd adjust`, no type **99**; klog sshd-session **165/167 code=255**, no `/bin/true`; 93+99 never queued): internal-sftp never execs; child `closefrom` unmapped the parent ESTAB name; last-seg of 91 coalesced **>128** so second-small refused WINDOW_ADJUST; `do_exec_no_pty` pipes did not move bytes; LastUser dropped the live sshd-session parent; `writev` still hot VFS-first. Extra-hold close keeps canon while refs remain; second tiny `:22` enqueue even if last-seg >128; `writev` cold; LCN before VFS; odd-gen rtl while live `:22` unacked; unique-small ahead of leftover ident/UDP :9; pipes transfer + empty non-PTY EAGAIN; LastUser restores live LINUX parent. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (229):** KERNEL `d16a6b802703892e59b75af242cd0ce60038f83467b468087f07dab5d7a25643` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `f2986a2bfa7a4eb87e2f08f80f851e6a671074723efc1ff44d24101b5726a150` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `09c287fffef0c8e440bb63637de5e4d27ec56c76d659badd5978c9dfe0c64547`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39081328B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.229 host (glass 153325 / 153334 · 2026-09-06 · `/tmp/gj229-lab-ssh-capture`):** title **`STATUS (STATIC) V0.1.229`** MATCH. **Not** `FAULT PINNED`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=3898 TX=538 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 **`TCP22 SYN=0 EST=0 ACK=140 ACC=3 RTX=0 ID=85 SK=3`**. LOG (153334): `SSHD-SESSION`/`SSHD-AUTH` `ENTRY=0x4000000`; `IDENT22 TX SLOT=2 CB=22 LAND=1 ID=54`; `SKIP_COPY CB=22 ID=54 SK=3`; zombie **165 code=0** then **166/164 code=255**; `WAIT4 … STATUS=0xFF00`; **no** `/BIN/TRUE` `0x3000080`; **no** `#PF` in frame. klog `main: image version=0.1.229` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **2/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 164878 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com**; send type **90** then hang — **no** type **91**, **no** `Sending command: true`, timeout **124** (SIGTERM 15). klog after-ssh1 **EOF 169010 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, sshd-session/auth `0x4000000`, zombies 158/156 **code=0** 159/157 **255**; **no** `/bin/true`. Second `ssh`: **Authenticated** + type **91** + **Sending command: true** + type **98**; **no** rcvd adjust, **no** type **99**, **no** `Exit status 0`; timeout **124**. klog after-ssh2 **EOF 174697 B**: `ident22 tx slot=3 cb=22 land=1 id=24`, `/bin/true` `0x3000080`, zombies 161/163 **code=0** 162/160 **255**. ping-after **3/3**. Then `sftp jay@`: **Authenticated**, type **91**, `Sending subsystem: sftp`, **rcvd adjust 2097152** + type **99** subsystem accepted — then hang **124** (no sftp INIT/`sftp>`); **not** 225 Bad packet length. klog after-sftp **0 B** (UDP :9 timeout). ping-after-sftp **0/3** Destination Host Unreachable — **L3 FAIL**. vs 228 two `true` Exit status 0 then sftp hang 124 no 93/99. 229 **true regresses** (ssh1 no 91; ssh2 DUT true, host 124); sftp first time host saw **93+99**, still not a session; L3 died after sftp. No `ssh -t`. Authenticated / `true` DUT / sftp 99 ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.228** · debug · 227 sftp hang 124 (no CHANNEL_SUCCESS after subsystem) (login OPEN)

**0.1.228 pack.** vs 227 host (two `ssh true` **Exit status 0**; `sftp` Authenticated then `Sending subsystem: sftp` hang **124**, no type **99**, not 225 Bad packet length): internal-sftp never execs so extra-hold left the child on ESTAB; one-unacked parked WINDOW_ADJUST so SUCCESS never left; `close_range` skipped all live `net_tcp` so `closefrom` kept the child’s holder; HOT `write(2)` after `dup2(newsock,0/1)` had no TX yield; UDP :9/ARP filled ETH_TX_PULL ahead of unique small :22. One close unmaps LCN user name; second small (≤128 B) enqueue once last-seg is in ETH_TX_PULL; `close_range` skip LISTEN only; `set_cold(write)`; latch UDX live + retry enqueue; unique-small door first; even-gen rtl-over-USER only. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (228):** KERNEL `302cd02b5c0231581e27c7f96a353daac7c3daa026bd09b9a5500b2f3c04c90e` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `bfbb64b71ce81ac9d68505e191faefc285dc0595d1b577a7bb402a81aabc81f8` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `7f7aa72242b54cbe2618508a9eddd537fd30e0db2ff3ab419f91e3b0a0a37d48`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39053424B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.228 host (2026-09-06 · GOP not photographed · `/tmp/gj228-lab-ssh-capture`):** klog `main: image version=0.1.228` MATCH. Host **10.200.125.103**. Boot ping **2/3**, arping **1/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 157857 B**. `sshd: live` `entry=0x4000000`, `LISTEN :22 fd=97`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** (server KEXINIT no GCM) + **Sending command: true** + **rcvd adjust 2097152** + type **99** exec accepted + type **98** exit-status + type **96** eof + type **97** close + **Exit status 0** (18.3s). klog after-ssh1 **EOF 162606 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `/bin/true` `0x3000080`, zombie 160 **code=0**. Second `ssh`: same **Authenticated** + **Exit status 0** (20.1s). klog after-ssh2 **EOF 169740 B**: `ident22 tx slot=3 cb=22 land=1 id=25`, `skip_copy cb=22`, `/bin/true` `0x3000080`, zombie 164 **code=0**. ping-after **3/3** (~1.0–2.0 s). Then `sftp jay@`: **Authenticated**, cipher chacha20, `Sending subsystem: sftp` (type 98), type **91** open confirm `rwindow 0`, hang timeout **124** (SIGTERM 15) — **no** type **99**, **no** rcvd adjust; **not** 225 Bad packet length. klog after-sftp **EOF 172780 B**: `ident22 tx slot=2 cb=22 land=1 id=49`, `skip_copy cb=22`, sshd-session/auth `0x4000000`, zombies 166/168 **code=0** 167/165 **255**; no `/bin/true`; **no** `Connection closed`; **no** `#PF`. ping-after-sftp **3/3**. vs 227 two `true` Exit status 0 then sftp hang 124 no CHANNEL_SUCCESS. 228 same class: true recovered, sftp still not a session. No `ssh -t`. `true` / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.227** · debug · 226 true hang 124 (LCN last-ref on child close) (login OPEN)

**0.1.227 pack.** vs 226 host (two `ssh true` **Authenticated** + type 99 exec accepted + DUT `/bin/true` code=0, host timeout **124** no `Exit status 0`; `sftp` hang **124** not 225 Bad packet length): LCN is a global name table; stub→stub skipped `fork_dup_names` so `true` `child_close_fds` last-ref’d ESTAB and sshd-session could not TX eow/eof/close; `fork_dup_names` reseated vacated ESTAB (225 sftp dual-writer); infinite send park; both-gen rtl-over-USER; `F_SETFD` CLOEXEC ram-only. Stub→stub extra-hold live LCN names; no vacated reseed; `LCN_SEND_PARK_MAX=2` then EAGAIN; even-gen rtl-over-USER only; net/LCN CLOEXEC; `vfs_ram_exec_fds`; `g_lockT` dropped around `net_l2_tx`; 225 one-unacked `send()` restored. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (227):** KERNEL `100104821da4ca30f68b4be21b24744514a51b90cc4d09df5ea907f7075f55a9` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `630da2ae00e517f3427eaec0d950d90fd84c4b273a65747267e0fc2b621c38d1` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `6bbf2073814a17778e8df2d74bb79ae93b6a905e9c488704e827f21cd85a0d62`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39041728B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.227 host (2026-09-06 · GOP not photographed · `/tmp/gj227-lab-ssh-capture`):** klog `main: image version=0.1.227` MATCH. Host **10.200.125.103**. Boot ping **1/3**, arping **0/4**, UDP :7 **timeout**; UDP :9 boot **EOF 151836 B** still landed. `sshd: live` `entry=0x4000000`, `Server listening`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + cipher **chacha20-poly1305@openssh.com** (server KEXINIT no GCM) + **Sending command: true** + type **99** + type **98** exit-status + **eow** + type **96** eof + type **97** close + **Exit status 0**. klog after-ssh1 **EOF 165265 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `Accepted publickey … port 44434`, `/bin/true` `0x3000080`, zombie 160 **code=0**. Second `ssh`: same **Authenticated** + **Exit status 0**. klog after-ssh2 **EOF 171065 B**: `ident22 tx slot=3 cb=22 land=1 id=25`, `Accepted … port 58860`, `/bin/true` `0x3000080`, zombie 164 **code=0**. ping-after **1/3**. Then `sftp jay@`: **Authenticated**, cipher chacha20, `Sending subsystem: sftp`, hang timeout **124** (SIGTERM 15) — **not** 225 Bad packet length; **not** 226 true hang (true recovered). klog after-sftp **EOF 174904 B**: `ident22 tx slot=4 cb=22 land=1 id=51`, `Accepted … port 56306`, zombies 166/168 **code=0** 167/165 **255**; no `/bin/true`; **no** `Connection closed`; **no** `#PF`. ping-after-sftp **3/3**. vs 226 two `true` host 124 (DUT true code=0). 227 restores host **Exit status 0** on both `true`; sftp still not a session. No `ssh -t`. `true` / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.226** · debug · 225 sftp Connection corrupted (stream desync after subsystem) (login OPEN)

**0.1.226 pack.** vs 225 host (two `ssh true` exit 0 chacha20; `sftp` Authenticated then `Sending subsystem: sftp` then **Bad packet length 3010605395** / **Connection corrupted**): host decrypted DUT TX after subsystem as garbage length (WINDOW_ADJUST + CHANNEL_SUCCESS stream desync, not 224 GCM). Unique SEND counted as last-seg rtx; poll rtx replayed new `aRtx` at old seq; `in_flight` only in `send()`; `drop_extra` evicted live sftp vs leftover dead `:22`; stub→stub LCN dup dual-writer; bounce PA reused while OWN; even-gen rtl-over-USER only while `fDoorPend`; POLLIN-only ppoll skipped rtl yield; hot recv EAGAIN no yield; short write park-2 resubmitted bounce; UDP :9 klog TX before `:22` ACK. Unique overlap coalesce only if payload matches; no `aRtx` replace while other seq unacked; UDX `:22` gate in `tcp_tx`; `g_lockT`; leftover ident drop only; LCN names listener hop only; OWN double-sample; rtl over USER both gens when door pending; session POLLIN always yields; send suffix + TX_PULL; TCP copy+trim. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp ≠ login. **0.2.0** reserved.

**Pack (226):** KERNEL `65d27ce275ccf9aa1109b4bb0b7f4f9b776e768173810e948bbe9b7542abfe12` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `126014bb11c78724a8021e20a9d5bd99ffacd4169d1e3353fe9348847f6eb04f` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `872262c76cb6c08abde723514daf379d52ef5bea1f5b4353b8b0c66148ce30cb`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39029536B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.226 host (2026-09-05 · GOP not photographed · `/tmp/gj226-lab-ssh-capture`):** klog `main: image version=0.1.226` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **2/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 151836 B**. `sshd: live` `entry=0x4000000`, `Server listening`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + KEXINIT type 20 both ways + type 31 + NEWKEYS + **Authenticated** + cipher **chacha20-poly1305@openssh.com** (server KEXINIT no GCM) + **Sending command: true** + WINDOW_ADJUST 2097152 + type **99** exec accepted; then local rfd Broken pipe; **no** `Exit status 0`; timeout **124** (SIGTERM 15). klog after-ssh1 **EOF 165038 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `Accepted publickey … port 52838`, `/bin/true` `0x3000080`, zombie 160 **code=0** (DUT ran true; host did not collect status). Second `ssh`: same **Authenticated** + exec accepted + type 98 **exit-status** seen; still **no** `Exit status 0`; timeout **124**. klog after-ssh2 **EOF 170932 B**: `ident22 tx slot=3 cb=22 land=1 id=25`, `Accepted … port 45084`, `/bin/true` `0x3000080`, zombie 164 **code=0**. ping-after **2/3**. Then `sftp jay@`: **Authenticated**, cipher chacha20, `Sending subsystem: sftp`, hang then timeout **124** — **not** 225 Bad packet length / Connection corrupted. klog after-sftp **EOF 174771 B**: `ident22 tx slot=4 cb=22 land=1 id=50`, `Accepted … port 57686`, zombies 166/168 **code=0** 167/165 **255**; no `/bin/true`; **no** `Connection closed`; **no** `#PF`. ping-after-sftp **3/3**. vs 225 two `true` exit 0 then sftp garbage length. 226 true is a **regression** (exec accepted, DUT `true` code=0, host 124); sftp no longer decrypt-corrupt, still not a session. No `ssh -t`. Authenticated / exec / `true` DUT / sftp hang ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.225** · debug · 224 sftp GCM MAC (one unacked MSS, no GCM ciphers) (login OPEN)

**0.1.225 pack.** vs 224 host (two `ssh true` exit 0 both boots; `sftp` Authenticated then `Sending subsystem: sftp` then **padding error** / **MAC incorrect** aes256-gcm): `aRtx` is one segment while send() could emit a second chunk before ACK, overwriting last-seg rtx; POLLOUT stayed set while unacked; OpenSSH 10.5 picked GCM. UDX `:22` one unacked segment (`in_flight != 0` → short/`EAGAIN`); POLLOUT clear while `SndNxt != SndUna`; `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM); door `drop_extra` keeps unique live same-flow :22. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` / sftp MAC ≠ login. **0.2.0** reserved.

**Pack (225):** KERNEL `74a15bec7598bebf33cca6c67e5f40b924f6286487b572fcabdb324408018d06` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `a5eef99963da744af1699f41633b7083e08d5e9d30340ac9a1cc23cc43d817aa` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `28db6821d7e5505d86116a76ecd781cc814d23260185220c2a79ba3dae8fc680`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39006200B. Packed `sshd_config` `Ciphers chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` (no GCM). Dual DoD **A/B OPEN**.

**0.1.225 host (2026-09-05 · GOP not photographed · `/tmp/gj225-lab-ssh-capture`):** klog `main: image version=0.1.225` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 151836 B**. `sshd: live` `entry=0x4000000`, `Server listening`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + KEXINIT type 20 both ways + type 31 ECDH_REPLY + NEWKEYS + **Authenticated** + **Exit status 0**; cipher **chacha20-poly1305@openssh.com** (server KEXINIT `chacha20-poly1305@openssh.com,aes256-ctr,aes128-ctr` — **no GCM**). klog after-ssh1 **EOF 166665 B**: `ident22 tx slot=2 cb=22 land=1 rtxc=0 id=1 sk=0`, `skip_copy slot=2 cb=22 land=0 rtxc=0 id=1 sk=1`, `Accepted publickey for jay … port 57478` `SHA256:4u+bZG2pIf2eUQ0f/yS4Bjq7x5l1WmRySXUGXhwiXhA`, `/bin/true` `entry=0x3000080`, zombie 158/160 **code=0**. Second `ssh`: same DUT **OpenSSH_10.5** + **Authenticated** + **Exit status 0**; cipher chacha20. klog after-ssh2 **EOF 171065 B**: `ident22 tx slot=3 cb=22 land=1 id=24`, `skip_copy slot=3 cb=22 id=24 sk=2`, `Accepted publickey … port 42788`, `/bin/true` `0x3000080`, zombie 162/164 **code=0**. ping-after **3/3** (1054 / 771 / 0.159 ms). Then `sftp jay@`: banner + KEX + **Authenticated**, cipher chacha20, `Sending subsystem: sftp`, **Bad packet length 3010605395** / **Connection corrupted** (not 224 GCM padding/MAC). klog after-sftp **EOF 174814 B**: `ident22 tx slot=4 cb=22 land=1 id=48`, `skip_copy slot=4 cb=22 id=48 sk=3`, `Accepted publickey … port 34098`, `sshd-session`/`sshd-auth` `0x4000000`, `Connection closed … port 34098`, zombies 166/167/165/168 **code=0**; no `/bin/true` (internal-sftp); no `#PF`. ping-after-sftp **3/3**. vs 224 two `true` + sftp GCM MAC. 225 Ciphers pin held; sftp still dies after subsystem. No `ssh -t`. `true` / sftp ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.224** · debug · 223 occupancy (SYN-ACK keep, even-gen rtl, copy_queued) (login OPEN)

**0.1.224 pack.** vs 223 host (first boot no ident, SYN-ACK rtx; reboot glass `ACC=1` `SK=1` `skip_copy cb=960`; operator `root@` host-key then known_hosts fail; capture first `true` exit 0, second banner timeout): SYN-ACK was not a door keep (`cbPay==0`); rtl-over-USER on `fDoorPend` ran both gens; after first enqueue ident skipped only at cap so KEXINIT flooded the door; empty ppoll skip-break starved rtl; leftover ESTAB unbounded recv park; LastUser NULLed on `true` death; kthread silent tab 0; last-OWN `break` left door unpulled. Even-gen rtl-while-pending only; TCP :22 SYN is keep; post-enqueue occupancy is any pending (SYN-ACK rtx too); empty ppoll always yields; recv parks latest accept gen; LastUser restores live LINUX parent; kthread never tab 0; one-frame CPU hold while bounce OWN. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` ≠ login. **0.2.0** reserved.

**Pack (224):** KERNEL `8eb412cb21d136a468a691b16a5650cd0a727c84c8b09a4a15f6b25adba7b8fa` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `a5eef99963da744af1699f41633b7083e08d5e9d30340ac9a1cc23cc43d817aa` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `ace72049f496813d9e34b2ade8c0a8fc630b7e8581d26fbc00380da25e2d8511`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39005552B.

**0.1.224 host (2026-09-05 · GOP not photographed · `/tmp/gj224-lab-ssh-capture`):** klog `main: image version=0.1.224` MATCH. Host **10.200.125.103**. Boot ping **2/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 151836 B**. `sshd: live` `entry=0x4000000`, `Server listening`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + KEXINIT type 20 both ways + type 31 ECDH_REPLY + NEWKEYS + **Authenticated** + **Exit status 0**. klog after-ssh1 **EOF 165176 B**: `ident22 tx slot=2 cb=22 land=1 rtxc=0 id=1 sk=0`, `skip_copy slot=2 cb=22 land=0 rtxc=0 id=2 sk=1`, `Accepted publickey for jay … SHA256:4u+bZG2pIf2eUQ0f/yS4Bjq7x5l1WmRySXUGXhwiXhA`, `/bin/true` `entry=0x3000080`, zombie 158/160 **code=0**. Second `ssh`: same DUT **OpenSSH_10.5** + KEXINIT both ways + type 31 + **Authenticated** + **Exit status 0**. klog after-ssh2 **EOF 170976 B**: `ident22 tx slot=3 cb=22 land=1 id=19`, `skip_copy slot=3 cb=22 id=19 sk=2`, `Accepted publickey … port 59696`, `/bin/true` `entry=0x3000080`, zombie 162/164 **code=0**. ping-after **3/3**. vs 223 first boot no ident / SYN-ACK rtx; reboot first `true` then second banner timeout (`skip_copy cb=960`). 224 both sessions `true` exit 0; occupancy skip is ident `cb=22` not KEXINIT `cb=960`. No interactive `ssh -t`. Banner / KEX / Authenticated / `true` ≠ login. **login OPEN**. Soft≠product.

**0.1.224 host (2026-09-05 · GOP not photographed · reboot `/tmp/gj224b-lab-ssh-capture`):** klog `main: image version=0.1.224` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 151836 B**. `sshd: live` `entry=0x4000000`, `Server listening`. First and second `ssh jay@ true`: DUT **OpenSSH_10.5** + **Authenticated** + **Exit status 0**. klog after-ssh1 **EOF 165265 B**: `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy cb=22`, `Accepted publickey … port 52710`, `/bin/true` `0x3000080`, zombie 158/160 **code=0**. after-ssh2 **EOF 171065 B**: `ident22 tx slot=3 cb=22 land=1 id=19`, `skip_copy cb=22 id=20`, `Accepted publickey … port 36482`, zombie 162/164 **code=0**. ping-after **3/3** ~1.5 ms. Same class as first 224 capture (both `true`). Then `sftp jay@`: banner + KEX + **Authenticated**, `Sending subsystem: sftp`, **padding error** / **message authentication code incorrect** (aes256-gcm). Packed 224 media; tree in-flight-MSS / drop_extra residual is **not** this stamp. No `ssh -t`. `true` / sftp MAC ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.223** · debug · ident skip_copy vs pull (222 first banner timeout, second `true`) (login OPEN)

**0.1.223 pack.** vs 222 host (reboot first `ssh true` **banner timeout**; klog `ident22 tx land=1` then `skip_copy`; second **Authenticated** + **Exit status 0**): occupancy skip used ANY door pending so the first ident copy blocked its own RTX; odd-gen USER>rtl while ETH_TX_PULL still had frames so rtl did not DMA that copy; last TX OWN skipped pull; UDP :9 from the capture could sit in front of ident; ppoll skipped yield while AcceptQ ESTAB; recv park used POLLOUT as live ESTAB. Waiting ident after enqueue skips only at door cap; odd-gen USER>rtl only when the door is empty; incoming :22 drops oldest UDP/ARP even if N<32; pull FAULT does not drop a :22 head; last-OWN extra kick+Own sample before skip; POLLOUT wait always yields; recv parks empty ESTAB. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` ≠ login. **0.2.0** reserved.

**Pack (223):** KERNEL `854e59c3f33dad101ad5eb1231d099f551c6192172a7b58b00584e798ec3a176` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `2293fa7aae69b3012a3d088ad56624225629612a1ac1c6e036c3cb34a18732ae` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `8e7a3b47b5ead1f7f1bf00021bb736ad9d5c2c425a8ab304bdab84cfedfa67e0`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 39003616B.

**0.1.223 host (2026-09-05 · GOP not photographed · `/tmp/gj223-lab-ssh-capture`):** klog `main: image version=0.1.223` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 151836 B**. `sshd: live` `entry=0x4000000`, `Server listening`. First `ssh true`: TCP **Connection established**, **banner timeout** 255 (no DUT `SSH-2.0`). klog after-ssh1 **EOF 153844 B**: `synack :22 nTx=0 … state=2`, `tcp soft poll rtx=1` `total_rtx=1..6`; **no** ident22, **no** skip_copy, **no** sshd-session/auth, **no** `271 ret=1`, **no** accept. Second `ssh`: **connect timeout** 255. klog after-ssh2 **EOF 152444 B**: same synack + rtx 1..6; still **no** ident22. ping-after **3/3** rtt mixed ~1 s. vs 222 first banner timeout with ident22 `skip_copy`, second `true` exit 0. 223 neither session ident; hung at SYN-ACK RTX / accept never took. No interactive `ssh -t`. Banner / SYN-ACK ≠ login. **login OPEN**. Soft≠product.

**0.1.223 host (2026-09-05 · glass 121742 / 121747 · host 121759 · reboot then `/tmp/gj223b-lab-ssh-capture`):** title **`STATUS (STATIC) V0.1.223`** MATCH. **Not** `FAULT PINNED`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=156 TX=17 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 **`TCP22 SYN=0 EST=0 ACK=20 ACC=1 RTX=0 ID=36 SK=1`**. LOG (121742): `IDENT22 SKIP_COPY SLOT=2 CB=960 LAND=0 RTXC=1 ID=3 SK=1`; `271 RET=1`; zombies **158/157 code=255**; `SIGCHLD POLL PID=157`. Host photo (121759): ping **1/1** 150 ms then `ssh root@10.200.125.50` **WARNING: REMOTE HOST IDENTIFICATION HAS CHANGED** (DUT ED25519 `SHA256:PxmAus9VE20BEHSbxNviHfWWXQ7zHGclfLheYokMDr0`); **Host key verification failed** — DUT sent a host key (banner+KEX); operator used strict `known_hosts`, not the capture script. Same-boot capture (`/tmp/gj223b-lab-ssh-capture`): ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **timeout**. UDP :9 boot **EOF 164568 B** (already includes that `root@` abort): `ident22 tx slot=2 cb=22 land=1 id=1`, `skip_copy slot=2 cb=960 id=33 sk=1`, `Connection closed … port 56762 [preauth]`. First `ssh jay@ true`: DUT **OpenSSH_10.5** + KEXINIT type 20 both ways + type 31 ECDH_REPLY + NEWKEYS + **Authenticated** + **Exit status 0**. klog after-ssh1 **EOF 171769 B**: `ident22 tx slot=3 cb=22 land=1 id=37`, `skip_copy slot=3 cb=960 id=70 sk=2`, `Accepted publickey for jay … SHA256:4u+bZG2pIf2eUQ0f/yS4Bjq7x5l1WmRySXUGXhwiXhA`, `/bin/true` `entry=0x3000080`, zombie 160 **code=0**. Second `ssh`: TCP up, **banner timeout** 255; klog still **171769 B** (no new ident22). ping-after **3/3** ~0.4–0.6 s. vs first 223 boot (no ident, SYN-ACK rtx). Occupancy skip of KEXINIT (`cb=960`) on both sessions this boot; one `true` still completed. No interactive `ssh -t`. Host-key warning / `true` ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.222** · debug · KEXINIT after ident (221 banner then hung after client type 20) (login OPEN)

**0.1.222 pack.** vs 221 host (reboot both `ssh true` DUT **OpenSSH_10.5** banner, client KEXINIT type 20 sent, **no** server type 20, timeout 255; klog `ident22 land=1 id=1` then `id=219`): ident RTX flooded ETH_TX_PULL; ESTAB always **POLLOUT** so OpenSSH `write_wait` busy-looped `-EAGAIN` with no yield; KEXINIT (~960 B) is :22 payload but not identical to ident so dup-drop did not free a slot; live sshd-auth counted leftover 161. After first ident enqueue, occupancy-skip further copies and skip_full at cap; clear POLLOUT when door full; send EAGAIN poll+yield (max 2); at cap drop leftover last-seg (not head ident) so KEXINIT can enqueue; leftover 161 = wait-registered and no live session child; even-gen rtl only while door pending. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` ≠ login. **0.2.0** reserved.

**Pack (222):** KERNEL `1b9002df18076c84aae2159fa56b5b1ac0c8e15461f12ce4d0f80fe04089f80a` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `53437bbeadaea997b93e59cac64220f7e8bcef3100c5352cb87f52caed4ed843` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `67c548d60f0efca714faef87c5375c44623a099a319bc3bb488cd2465c550487`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 38999296B.

**0.1.222 host (2026-09-05 · GOP not photographed · reboot `/tmp/gj222-lab-ssh-capture`):** klog `main: image version=0.1.222` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 151836 B**. `sshd: live` `entry=0x4000000`, `Server listening`. First `ssh true`: TCP up, **banner timeout** 255 (no DUT `SSH-2.0` on client). klog after-ssh1 **EOF 164747 B**: `sshd-session`+`sshd-auth`, `ident22 tx slot=2 cb=22 land=1 rtxc=0 id=1 sk=0`, then `ident22 skip_copy slot=2 cb=22 land=0 rtxc=0 id=2 sk=1`, zombies 158/157 **code=255**, `Connection closed … port 50498 [preauth]`. Second `ssh`: DUT **OpenSSH_10.5** + **Authenticated** + **Exit status 0**. klog after-ssh2 **EOF 170545 B**: `ident22 tx slot=3` + `skip_copy`, `Accepted publickey … SHA256:4u+bZG2pIf2eUQ0f/yS4Bjq7x5l1WmRySXUGXhwiXhA`, `/bin/true` `entry=0x3000080`, zombie 160 **code=0**. ping-after **3/3** ~1.5 ms. vs 221 both sessions banner then hung after client KEXINIT (`id=219`, no skip_copy). 222 occupancy skip fired on first ident (`skip_copy`); first session no host banner; second `true` exit 0. No interactive `ssh -t`. Banner / `true` ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.221** · debug · ident enqueue != ACK (220 reboot banner timeout) (login OPEN)

**0.1.221 pack.** vs 220 host (reboot both `ssh true` **banner timeout**; klog `ident22 land=1 rtxc=0`, no host `SSH-2.0`; earlier same-stamp boot hung **ECDH_REPLY** then one `true` exit 0): `land=1` is ETH_TX_PULL enqueue, not peer ACK. Enqueue bumped `RtxCount` so ident RTX stopped; occupancy skip / `TCP_RTX_MAX` giveup; KEX fail-arm could replace ident `aRtx`; :22 head refuse-`drop_head` plus last-OWN skip starved pull (UDP :9 4× timeout). Ident RTX until `SndUna` past ident; no occupancy skip / no ident giveup; keep ident `aRtx` on KEX fail-arm; at door cap evict oldest non-:22, drop stale ident head if no pull; even-gen rtl over live sshd-auth / ESTAB :22; last-OWN wait TOK then pull ident. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` ≠ login. **0.2.0** reserved.

**Pack (221):** KERNEL `37f53bd6960f12c04d7a9511d681ca3ec22359cc9759e266f3adc55f255c939c` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `9c2c762459c6c26f017e09b3e64f7325cdadc962f6b30362d91c0b6ed99a424c` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `e2484ee276ce406a61c9928ce1809529998e2b666f8b453b25cd37726811e9bc`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 38990736B.

**0.1.221 host (2026-09-05 · GOP not photographed · reboot `/tmp/gj221-lab-ssh-capture`):** klog `main: image version=0.1.221` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. UDP :9 boot **EOF 151836 B**. `sshd: live` `entry=0x4000000`, `Server listening`. First `ssh true`: TCP up, DUT **OpenSSH_10.5** banner, client **SSH2_MSG_KEXINIT** type 20 sent, **no** receive type 20, timeout **255**. klog after-ssh1 **EOF 167213 B**: `sshd-session`+`sshd-auth`, `ident22 tx slot=2 cb=22 land=1 rtxc=0 id=1 sk=0`, zombies 158/157 **code=255**, `Connection closed … port 54832 [preauth]`; **no** skip_copy. Second `ssh`: same DUT **OpenSSH_10.5** banner + client type 20 sent, timeout **255**. klog after-ssh2 **EOF 172098 B**: `ident22 tx slot=3 cb=22 land=1 rtxc=0 id=219 sk=0`, zombies 160/159 **code=255**, port 59274 `[preauth]`. ping-after **3/3** (rtt mixed ~1 s). vs 220 reboot: both sessions **banner timeout** (no host `SSH-2.0`). 221 ident hit the wire both sessions (`id=` climbed); hung before server KEXINIT. No interactive `ssh -t`. Banner / client KEXINIT ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.220** · debug · 2nd-session ident-in-door (219 first `true` exit 0, banner timeout) (login OPEN)

**0.1.220 pack.** vs 219 host (first `ssh true` **Exit status 0**; second TCP up then **banner timeout**; klog `ident22 tx slot=3 land=1 rtxc=32` then `[preauth]` close; L3 stayed PASS): `land=1` is ETH_TX_PULL enqueue, not host `SSH-2.0`. Ident waiting dropped at first land so leftover session-1 last-seg filled the 32-slot door (`drop_head`); even-gen USER>rtl starved `l2_poll`; last TX OWN skip starved pull. Keep ident waiting until peer ACK; ESTAB zeros SYN-ACK `RtxCount`; unacked ident skips only at door cap; do not replace ident `aRtx` with KEX; even-gen rtl drain when leftover 161 or door pending; last-OWN reclaim once then retry pull; refuse `drop_head` if FIFO head is TCP :22 payload. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` ≠ login. **0.2.0** reserved.

**Pack (220):** KERNEL `155e819b58fba26f4e78f70e8e86fb8cbf0b5c395233e8eb996d93d7d64ed85e` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `a1721708ec9c51936cc950220a01fd8612a1bc57cd79bd4838998dc2b5e9523d` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `98fb277439949267c4d7ba69af9143b38a907e0b7f49c091409bf8de4ab91449`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 38986960B.

**0.1.220 host (2026-09-04 · GOP not photographed):** klog `main: image version=0.1.220` MATCH. Host **10.200.125.103**. Three captures.

Capture 1 (`/tmp/gj220-lab-ssh-capture`, first boot, UDP :9 boot **EOF 153236 B**): ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`, UDP :7 **OK**. `sshd: live` `entry=0x4000000`, `Server listening`. First `ssh true`: **OpenSSH_10.5** + KEXINIT type 20 both ways + type 30, hung **expecting SSH2_MSG_KEX_ECDH_REPLY**, SIGTERM **143**. klog after-ssh1 **EOF 164479 B**: `ident22 tx slot=2 cb=22 land=1 rtxc=0`, `Connection closed by 10.200.125.103 port 36466 [preauth]`; later `ident22 skip_copy slot=2 cb=452`. Second `ssh`: **Authenticated** + **Exit status 0**. klog after-ssh2 **EOF 170280 B**: `ident22 tx slot=3`, `Accepted publickey … SHA256:4u+bZG2pIf2eUQ0f/yS4Bjq7x5l1WmRySXUGXhwiXhA`, `/bin/true` `entry=0x3000080`, zombie 160 **code=0**. ping-after **3/3**.

Capture 2 (`/tmp/gj220b-lab-ssh-capture`, **same boot**, boot klog still **EOF 170280 B**): first `ssh` banner+KEXINIT then **ECDH_REPLY** timeout **255**. klog **EOF 177873 B**: `ident22 tx slot=4 land=1`, zombies 163/164 **code=255**, port 34640 `[preauth]`. Second `ssh`: TCP up, **banner timeout** 255. klog **EOF 179086 B**: `ident22 tx slot=5 land=1 rtxc=0`, zombies 165/166 **code=255**, port 44304 `[preauth]`; **no** skip_copy on slot=5. ping-after **2/3** rtt ~1 s.

Capture 3 this turn (`/tmp/gj220c-lab-ssh-capture`, **reboot**, boot klog **EOF 151836 B**): ping **3/3**, arping **3/4**, UDP :7 **OK**. `sshd: live`, `Server listening`, `LISTEN :22 fd=97`. First `ssh`: TCP **Connection established**, **banner timeout** 255 (no DUT `SSH-2.0` on client). klog after-ssh1 **EOF 170277 B**: `sshd-session`+`sshd-auth`, `ident22 tx slot=2 cb=22 land=1 rtxc=0`, zombies 158/157 **code=255**, `Connection closed … port 45618 [preauth]`; **no** skip_copy. Second `ssh`: same **banner timeout** 255. klog after-ssh2 **EOF 173761 B**: `ident22 tx slot=3 cb=22 land=1 rtxc=0 id=10 sk=0`, zombies 160/159 **code=255**, port 56650 `[preauth]`; **no** skip_copy. ping-after **1/3** rtt 2.7 s (L3 still answering). No interactive `ssh -t`. Clean-boot first session is banner timeout (`land=1` ≠ host ident), vs 219 first `true` exit 0. Earlier-boot `true` exit 0 ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.219** · debug · fd-tab LastUser skip UDX (218 first ssh pid 157 exit 255) (login OPEN)

**0.1.219 pack.** vs 218 host (glass 174453/174457: first `ssh true` TCP up then **banner timeout**; GOP `ACC=1`, zombie **157 code=255** at `0x4000000`, SIGCHLD flood, then L3 FAIL `OWN=16`): 218 private fd tabs left listener on tab 0; laptop `rtl8168_udx`/`xhci_udx` vfs stomped `g_u8FdTabLastUser`; kthread fallback used tab 0 so `sshd-auth` monitor fd 3/4 was not the unix pair → `cleanup_exit(255)` before `SSH-2.0`. QEMU 218 two `true` exit 0 (virtio TX on the sshd thread). Guard: do not record UDX as LastUser; kthread picks wait-registered session/auth pipe fd 3/4; never silent tab 0. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` ≠ login. **0.2.0** reserved.

**Pack (219):** KERNEL `699870c6064bbce20138f5ffe04734fba838e10a484a86c7f66782d7ddd4c13c` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `a842b0efbf47bc441661b86bc4c97aa1fa430a8f9d33af72b6c1c38db7ea5780` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `e213fd4bcd3345454c1693de09bbba0e8bf29794322ea38695f4973ec01c09a8`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 38983744B.

**0.1.219 host (2026-09-03 · GOP not photographed):** klog `main: image version=0.1.219` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **3/4** `2C:56:DC:0B:6A:13`. UDP :7 **OK**. UDP :9 boot **EOF 153236 B**. `sshd: live` `entry=0x4000000`, `Server listening`. First `ssh` (`~/.ssh/id_ed25519` `jay@` `true`): **OpenSSH_10.5** + **Authenticated** + **Exit status 0** (6.5s). klog after-ssh1 **EOF 166666 B**: `sshd-session`+`sshd-auth` handoff, `net_tcp: ident22 tx slot=2 cb=22 land=1`, `Accepted publickey for jay … SHA256:4u+bZG2pIf2eUQ0f/yS4Bjq7x5l1WmRySXUGXhwiXhA`, `/bin/true` `entry=0x3000080` loaded, zombie 160 **code=0**. Second `ssh`: TCP **Connection established**, then **banner timeout** 255. klog after-ssh2 **EOF 171617 B**: second `sshd-session`+`sshd-auth`, `ident22 tx slot=3 cb=22 land=1 rtxc=32`, then `Connection closed by 10.200.125.103 port 42514 [preauth]`; zombies 162/161 **code=255**. After that L3 still **PASS** (ping **3/3**, rtt up to ~1 s). No interactive `ssh -t`. First `true` exit 0 ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.218** · debug · 2nd-session fd tab + leftover ESTAB (217 `true` exit 0, banner timeout) (login OPEN)

**0.1.218 pack.** vs 217 host (first `ssh true` **exit 0**; second TCP connect then **banner timeout**; DUT accept `ret=99`, `sshd-auth` zombie 255 `[preauth]`): `SSH-2.0` is written only by `sshd-auth` after exec; second session shared the parent fd tab (unreaped zombie) so monitor fd 3/4 died before ident; leftover ESTAB fd 98 vs accept 99. Private fd tabs (32); accept reseats leftover alias; completed `true` leftover must not zero new AcceptQ. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` ≠ login. **0.2.0** reserved.

**Pack (218):** KERNEL `b4dbcaf135249df3341fa94835281bae10a52a8f6fdcdd450066d56404e0dc29` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `a842b0efbf47bc441661b86bc4c97aa1fa430a8f9d33af72b6c1c38db7ea5780` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `83170691db82441d7b1f34478415e5fc3946e524b6ea10e0cdc2cbfe14233735`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 38975984B.

**0.1.218 host (glass 174453 / 174457 · 2026-09-03):** title **`STATUS (STATIC) V0.1.218`** MATCH. **Not** `FAULT PINNED`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=4050 TX=201 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 **`UDX WIRE OWN=16 INJ=9 C=0`** (own-all wire_dig pin; `inj=` here is the 1-digit clamp, not hold4). Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 **`TCP22 SYN=0 EST=0 ACK=24 ACC=1 RTX=0`**. LOG (174457): elf `PHDR=0x40 ENTRY=0x4000000` (sshd-session/auth, **not** `/bin/true` `0x3000080`); `process: zombie pid=157 code=255` `status=0xFF00`; `protonrt: SIGCHLD POLL PID=157 Z=1 PEND=1 H=0x0 MASK=0` flood; `271` `RET=1` / `RET_LATER`; tail `NIC RX DMA SILENT, ARP 0` `LNK=1 OWN-`. Host **10.200.125.103** (earlier this stamp): boot ping **3/3**, arping **5/5**, UDP :7 **OK**, UDP :9 boot **EOF 151831 B**. First `ssh`: TCP **Connection established**, then **banner timeout** 255. Second `ssh`: **connect timeout** 255, then L3 **FAIL**. After-ssh klog **not pulled**. Vs **217** first `true` **exit 0**. No interactive `ssh -t`. ACC=1 + child **255** ≠ ident. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.217** · debug · true stub `0x3000000` + GS RIP (216 `#PF` rip=0) (login OPEN)

**0.1.217 pack.** vs 216 host (glass 131447/131453: PK_OK + Authenticated + `/bin/true` stub handoff `entry=0x2000080` then user `#PF` rip=0; 2nd ssh killed `rtl8168_udx`; L3 died): stub VA `0x2000000` is inside kernel identity (`kernel_end≈0x2b11aa0`) so `vmm_map_page` USER → `GJ_ERR_PERM` (no `elf: loaded`, GS RIP never set). Plant stub at `0x3000000`; stamp GS+TCB RIP on exec replace; CR3 restore after stub install. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` ≠ login. **0.2.0** reserved.

**Pack (217):** KERNEL `c2f119604022ba7aa91153590b6d660cfc0d3e8d6d5906358c6434e7721da0ee` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `a842b0efbf47bc441661b86bc4c97aa1fa430a8f9d33af72b6c1c38db7ea5780` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `8ea347a9634acfe399803795290372b3c5242654ae9c612ce3a8e2602cd9319d`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 38966624B.

**0.1.217 host (2026-09-03 · GOP not photographed):** klog `main: image version=0.1.217` MATCH. Host **10.200.125.103**. Boot ping **3/3**, arping **2/5** `2C:56:DC:0B:6A:13`. UDP :7 **OK**. UDP :9 boot **EOF 151834 B** (after first ssh **166453 B**). `sshd: live` `entry=0x4000000`, `Server listening`, LISTEN :22 fd=97. First `ssh` (`~/.ssh/id_ed25519` `true`): **OpenSSH_10.5** + **PK_OK** + **Authenticated** + exec request accepted + **exit-status 0** (11.5s, host `ssh_exit=0`). klog: `Accepted publickey` `…authorized_keys:2`, `elf: handoff … entry=0x3000080 path=/bin/true PASS`, stub probe, **`elf: loaded phdrs=1 entry=0x3000080 range=0x3000000-0x3000090`**, zombie pid=160 code=0; **no** `#PF` rip=0; **no** rtl/xhci kill. After first ssh L3 still **PASS** (ping/UDP :7). Second `ssh`: TCP connect then **banner timeout** exit 255. Later UDP :9 (**EOF 169879 B**): accept `ret=99`, `sshd-session` + `sshd-auth` handoff, then `Connection closed by 10.200.125.103 port 58728 [preauth]`; sshd-auth zombie 162 code=255. After that ping slow (**3/3** at ~5 s RTT with `-W 5`; earlier `-W 3` **0/2**), UDP :7 **OK**. No interactive `ssh -t`. `true` exit 0 ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.216** · debug · load `true` stub not dash (215 exec hung, L3 died) (login OPEN)

**0.1.216 pack.** vs 215 host (boot L3 **PASS**, PK_OK + Authenticated + exec `true` accepted then hung; keepalives 80/82 ~2 min then L3 died): OpenSSH `do_child` is `execve(/bin/sh,{sh,-c,true})` — dash embed must not isolate-SKIP; load planted `exit_group(0)` stub at `0x2000000` not dash; live sshd-session ESTAB must not beat rtl even-gen; leftover ESTAB must not `tcp_flush` ICMP/UDP. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / KEX / PK_OK / Authenticated / `true` ≠ login. **0.2.0** reserved.

**Pack (216):** KERNEL `d898c4747acd5cbd2e41e1ca963752eaf9a9c18fa781c43393f773c3c5699193` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `a842b0efbf47bc441661b86bc4c97aa1fa430a8f9d33af72b6c1c38db7ea5780` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `bb24a0b4d312d2dc89224f16f81d6a1ae8da097d91c167c6f88a937d51b8e094`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 38964072B.

**0.1.216 host (glass 131447 / 131453 · 2026-09-03):** title **`STATUS (STATIC) V0.1.216`** MATCH. **Not** `FAULT PINNED`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=1522 TX=334 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 **`TCP22 SYN=0 EST=0 ACK=65 ACC=2 RTX=0`**. LOG (131453, 2nd `true`): `ELF: HANDOFF … ENTRY=0x2000080 PATH=/BIN/TRUE`, stub probe `ENTRY=0x2000080`, then `#PF` `RIP=0x0` `RAX=0xFFFFFFFF` `RSP=0x6FF3FA50` thr=81 ring3 `ENTRY=0x432996F`; then `#PF` `RIP=0x18D0000` **kills `RTL8168_UDX`** thr=70. Host **10.200.125.103**. Boot ping **3/3**, arping **4/5** `2C:56:DC:0B:6A:13`. UDP :7 timeout during :9 pull, then **OK**. UDP :9 **EOF 166629 B**. `sshd: live` `entry=0x4000000`, `Server listening`, LISTEN :22 fd=97. First `ssh` (`~/.ssh/id_ed25519`): **OpenSSH_10.5** + **PK_OK** + **Authenticated** + Sending command `true` hung (SIGINT **124**). klog (1st session): `Accepted publickey` `…authorized_keys:2`, `elf: handoff … entry=0x2000080 path=/bin/true PASS`, stub probe, then user `#PF` rip=0x0 rax=`-1` rsp=`0x6ff3fa50` thr=77 ring3 (no `elf: loaded` for stub); **`xhci_udx` `#PF` kill** `rip=0x18d0000`; disconnect; zombies 157/159 code=255. After first hang L3 still **PASS**. Second `ssh`: same PK_OK + Authenticated + `true` hung 35s SIGINT **124**; no exec-request confirm. After second hang L3 **FAIL** (ping Destination Host Unreachable, arping **0/5**, neigh **FAILED**, UDP :7/:9 timeout) — glass LOG is the rtl kill. No `true` exit 0. Stub handoff / PK_OK / Authenticated ≠ login. **login OPEN**. Soft≠product.

**Flash (destroys the stick):** `sudo ./scripts/install-hwtest-usb.sh /dev/sdX`  
**DUT:** G752VT · Secure Boot **off** · UEFI USB · lab **10.200.125.50**.

| Check | What to look for | Close? |
|-------|------------------|--------|
| Flash identity | GOP **STATUS (static) v0.1.253** · **no** `FAULT PINNED` | Confirm cut |
| Isolate | hold1 **`M0 OK`** · no `USER KILL` | Wiring. Do **not** un-isolate |
| UDX | hold4 live `inj=` `lnk=1` | ELF entered; want `inj>0` |
| UDP :7 | echo to `10.200.125.50:7` | Echo. **login OPEN** |
| UDP :9 klog | `GJ_UDP_KLOG_WIN=1400 ./scripts/gj-udp-klog.sh` | Want `sshd: live` + `SSH-2.0`. **login OPEN** |
| Hold9 | after `ssh`: `syn=` `ack=` `est=` `acc=` | `acc≥1` = accept took; still **login OPEN** |
| L3 | `ping` / `arping 10.200.125.50` | Want **PASS**. **login OPEN** |
| SSH | `ssh -o ConnectTimeout=8` (no `nc`) | Want DUT `SSH-2.0`. Banner / `true` ≠ login |
| Interactive `ssh -t` | prompt + typed command | Dual DoD B close only then |

## Prior fly — **v0.1.215** · debug · SIGCHLD EINTR + `sh -c true` (214 exec hung, L3 died) (login OPEN)

**0.1.215 pack.** ppoll `-EINTR` on zombie even if `ready!=0`; map `sh -c true` to `exit_group(0)` without un-isolating dash. Dual DoD **A/B OPEN**. **0.2.0** reserved.

**Pack (215):** KERNEL `ee7baf87737205b639ddf29d5380a6b9ad52bdf42e7715db562b873362dce415` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `a842b0efbf47bc441661b86bc4c97aa1fa430a8f9d33af72b6c1c38db7ea5780` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `fc55729a488d9a7b1eedac6c566bcbe93292ec27418ad4b8716c975dd83ada46`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 38951928B.

**0.1.215 host (2026-09-02 · GOP not photographed):** klog `main: image version=0.1.215` MATCH. Boot ping **3/3**, arping **5/5**, UDP :7 **OK**, UDP :9 **EOF 151716 B**. First `ssh`: **OpenSSH_10.5** + **PK_OK** + **Authenticated** + exec `true` accepted then hung. Keepalives ~2 min then **Timeout** exit 255. During/after hang L3 **FAIL**. No `true` exit 0. PK_OK / Authenticated / exec accept ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.214** · debug · keep listen :22 + lab host pubkey (login OPEN)

**0.1.214 pack.** vs 213 host (L3 PASS, DUT `SSH-2.0-OpenSSH_10.5` then **Permission denied (publickey)**; matching key **:22 timeout**): LCN child `close(listen)` must not last-ref product LISTEN :22; vfs_ram seeds lab host pubkey. Dual DoD **A/B OPEN**. **0.2.0** reserved.

**Pack (214):** KERNEL `e468731d33614f3c799d146cb8a5c9422986ad9f5e123611a06e9c54ceea74f0` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `a842b0efbf47bc441661b86bc4c97aa1fa430a8f9d33af72b6c1c38db7ea5780` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `56a154fcc395c55cbfd9366b9bfba61d71db027f5135449a53e545ef24ff3860`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 38940184B.

**0.1.214 host (glass 171136 / 171139 · 2026-09-02):** title **`STATUS (STATIC) V0.1.214`** MATCH. Hold3 `UDX XHCI SKIP REASON=NODRV`. Hold4 **`UDX INJ=2361 TX=150 LNK=1`**. Hold9 **`TCP22 SYN=0 EST=1 ACK=36 ACC=1 RTX=0`**. LOG: `SIGCHLD POLL PID=159 Z=1 READY=1` flood. First `ssh`: **OpenSSH_10.5** + **PK_OK** + **Authenticated** + exec `true` accepted then hung (SIGINT 255). After hang L3 **FAIL**. No `true` exit 0. PK_OK / Authenticated / exec accept ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.213** · debug · restore L3 poll (211 INJ=0 ARP fail) (login OPEN)

**0.1.213 pack.** L3 restore tree. Dual DoD **A/B OPEN**. **0.2.0** reserved.

**Pack (213):** KERNEL `8e611eefebe269dcae1b2369eedad232b04819322619ab7a1e7382b6eb8627f7` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `a842b0efbf47bc441661b86bc4c97aa1fa430a8f9d33af72b6c1c38db7ea5780` · xhci `917e1486849be89b04c97bd0f64b7135416b8fe46275d1b7de939c575c33d2e0` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `d25b721f32d388139c73f662bfe80481758073fd9f48525c7f61fefc56e34fbc`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `sh` vs `build/user/dash.elf`). KERNEL staged 38938888B.

**0.1.213 host (2026-09-02 · host probe · GOP not photographed):** klog `main: image version=0.1.213` MATCH. Host **10.200.125.103**: ping **3/3**. arping **5/5** `2C:56:DC:0B:6A:13`. UDP :7 **OK**. UDP :9 **EOF 136146 B** (after ssh **153973 B**); `sshd: live` `entry=0x4000000`, `Server listening`, accept `ret=97`, fork `157`, `sshd-session` + `sshd-auth`. First `ssh` (`~/.ssh/id_ed25519`): **OpenSSH_10.5** + KEX + NEWKEYS then **Permission denied (publickey)** (DUT key was `greenjade-hwtest@lab` only). Retry matching key: **:22 connect timeout**. After first session ping/UDP still work; **:22 does not**. Banner / KEX ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.212** · debug · restore L3 poll (211 INJ=0 ARP fail) (login OPEN)

**0.1.212 pack.** Same L3-restore tree as 213. Local img existed 2026-09-02 13:49. Extract hashes **never written**. **Not host-probed**. Dual DoD **A/B OPEN**. **0.2.0** reserved.

**Pack (212):** KERNEL *(extract never written)* · sshd · rtl · xhci · sh · img. **0.1.212 host:** **not host-probed**. Last host **211** L3 FAIL. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.211** · debug · inherit newsock + banner write (210 accept/fork no SSH-2.0) (login OPEN)

**0.1.211 pack.** vs 210 glass 104028/104035 (`sshd: live`, `Server listening`, accept `ret=97`, fork 158, `sshd-session`, parent `close(97)`, write fd 6, **no DUT `SSH-2.0`**, preauth close, banner timeout): LCN fork_dup ESTAB **ref≥2**; inherit fds **before** child RUNNABLE; TCP `u8Hold` so parent close does not FIN; session child beats listener 271-loop; `write(0/1/2)` LCN alias → TCP; fork child private W pages; no 1-byte `sshd-session` stub. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / UDP klog / `true` ≠ login. **0.2.0** reserved.

**Pack (211):** KERNEL `e4739667d4267efef0a88cd19c278dc31cd2d1d839bf984f8b4e205bdf79c29c` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `35938b5d1a34ea54db75cb8c2317b9876af3e37a1049bff734c0e5ac46c54a2b` · xhci `d1720c9d84200091a0b1edf156820430b648d6448d94d0631e8dd267c706fc52` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `d320a8ed2c8d37b05dcd4aeefa81c3d2abe060b59819cea69c0fbfb109ccdfe5`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`).

**0.1.211 host (glass 131337 / 131341 boot · 2026-09-02 · host probe this turn):** title **`STATUS (STATIC) V0.1.211`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=0 TX=0 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 **`TCP22 SYN=0 EST=0 ACK=0 ACC=1 RTX=0`**. LOG (131341): netstackd densify + rtl `iommu_grant FAIL grant_n=19` `FOVW without ROK`; **not** `sshd: live` in this GOP crop. Host **10.200.125.103**: ping **0/3** Destination Host Unreachable (retry **0/3**); arping **0/5** then **0/3**; neigh **FAILED**. UDP :7 **timeout**. `ssh` **No route to host**. UDP :9 **not pulled** (no L3). **L3 FAIL** vs **210** ping **2/3**. Banner / UDP klog ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.210** · debug · sshd mint before UDX yield (209 no sshd: live) (login OPEN)

**0.1.210 pack.** vs 209 glass 221115/221121 (`TCP22 EST=0 ACK=34 ACC=0`, banner timeout, UDP :9 **EOF 44 KiB** **not** `sshd: live`): mint OpenSSH immediately after rtl+xhci elf mint, **before** residual `thread_yield`; `pick_next` keeps BSP idle eligible until a live `sshd` tag; catalog `host_launch` does not 32-yield; leftover kernel `:22` mint dropped (SYN-ACK only after product `listen()`). Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / UDP klog / `true` ≠ login. **0.2.0** reserved.

**Pack (210):** KERNEL `20a941ad26a004bcb180a62b469dd1702cbe95c61138bac4b64c274cedc2b432` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `d61ad5f858fa036d54352c747a6d1f7235dd8ff8e9071f6fde2fa6cec9d9d47d` · xhci `d1720c9d84200091a0b1edf156820430b648d6448d94d0631e8dd267c706fc52` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `dcacb261e4b89c499b0c2448a4ab017b2583e7f7979afbc796748a8f66204668`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`).

**0.1.210 host (glass 104028 / 104035 boot · 2026-09-02 · host probe this turn):** title **`STATUS (STATIC) V0.1.210`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=41 TX=0 LNK=1`** (boot; before this-turn ping). Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 boot **`TCP22 SYN=0 EST=0 ACK=0 ACC=1 RTX=0`**. LOG (104035): USER `#PF` COW thr=68/75 `RESUME`; `wait4 reaped pid=157`; rtl `iommu_grant FAIL grant_n=19`; **not** `sshd: live` in this GOP crop. Host **10.200.125.103**: ping **2/3** (rtt ~2.5 ms); arping **3/3** `2C:56:DC:0B:6A:13`. UDP :7 echo **OK** (`gj210`, 948 ms). UDP :9 klog **PASS** **1400 B**/window, **EOF 66030 B** (after ssh **88053 B**); includes `main: image version=0.1.210`, `M0 OK`, `udx: live elf` rtl+xhci, `sshd: live OpenSSH thr=72 entry=0x4000000`, `net_tcp: LISTEN :22 fd=96`, **`Server listening on 0.0.0.0 port 22.`** After ssh: `synack :22 … state=2`; `271 ret=1`; `sys nr=43 ret=97` (accept); `sys nr=57 ret=158` (fork); `path=/usr/libexec/sshd-session`; **`Connection closed by 10.200.125.103 port 36482 [preauth]`**; wait4 zombie 158/159 exit 255. **not** `soft accept` lamp. `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0` on client). GOP hold9 after ssh **not photographed**. 209 hole (no sshd process) **closed on klog**. Banner / preauth / `true` ≠ login. UDP klog ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.209** · debug · quieter klog + ppoll return (208 ACC=0) (login OPEN)

**0.1.209 pack.** vs 208 glass 182604/182607 (`TCP22 EST=0 ACK=4 ACC=0`, banner timeout) and UDP :9 263200 B ending after UDX (`process:`/`pe32` densify, **not** `sshd: live`): more inventory `kprintf_inv` (process/pe32/iommu/vmm/thread/cap/smp/ddi_host/…); `ppoll` does not `-EINTR` or yield-after-POLLIN while AcceptQ ESTAB `:22` (OpenSSH only `accept()`s after POLLIN). Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / UDP klog / `true` ≠ login. **0.2.0** reserved.

**Pack (209):** KERNEL `b3d5f250c4596deaa259d461f0aa015caeb5ec70d1bac62a199e4bb4d3e73598` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `2cf72fcbdebb6a319f08c124ef7026d95c3d0cce87e1e642536fd3b3066c7bec` · xhci `e22b82f6a4fac222407e9108c3cd314700edb2dccc110d421425a93db227e419` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `883d2e59aab68c42e85113c403151200ead82c95a7551f9d9627fc4b288d854a`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`).

**0.1.209 host (glass 221115 / 221121 after this-turn ping/UDP/ssh · 2026-09-01):** title **`STATUS (STATIC) V0.1.209`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=939 TX=115 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 **`TCP22 SYN=0 EST=0 ACK=34 ACC=0 RTX=0`**. LOG (221121): `ICMP ECHO REPLY SOFT PASS N=3`; `WHO-HAS PASS N=1..4` `IP=10.200.125.50`; `net_tcp: synack :22 nTx=0 … state=2`; `tcp soft poll rtx=1 total_rtx=1..4`; **not** `soft accept`. Host **10.200.125.103**: ping **3/3**; arping **3/3** `2C:56:DC:0B:6A:13`. UDP :7 echo **OK** (`gj209`, 0.2 ms). UDP :9 klog **PASS** **1400 B**/window, **EOF 44390 B** (after ssh **44816 B**); includes `main: image version=0.1.209`, `M0 OK`, `udx: live elf` rtl+xhci, `sessiond: live spawn PASS`; **not** `sshd: live` / **not** `sshd: SKIP` / **not** `Server listening` in the full ring (kmain has not returned from UDX residual to OpenSSH spawn). `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). Hold9 `est=0 acc=0 ack=34` after ssh = handshake ACK reached TCP, **accept never took** (same class as **208**; plus **no sshd process**). UDP klog ≠ login. **login OPEN**. Soft≠product.

## Prior fly — **v0.1.208** · debug · quiet inventory writers (207 densify klog) (login OPEN)

**0.1.208 pack.** vs 207 glass 163844/163848 (`TCP22 EST=0 ACK=5 ACC=0`, banner timeout) and UDP :9 dump 263200 B of boot densify (no `sshd:` live): inventory `kprintf` is `kprintf_inv` (no write); UDX `soft_emit` silent; `udx_printk` FAIL-only. Live/fault `kprintf` stays (image version, `M0 OK`, `sshd: live`, ICMP, who-has, `synack :22`). Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / UDP klog / `true` ≠ login. **0.2.0** reserved.

**0.1.208 host (glass 182604 / 182607 after this-turn ping/UDP/ssh · 2026-09-01):** title **`STATUS (STATIC) V0.1.208`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=1197 TX=210 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 **`TCP22 SYN=0 EST=0 ACK=4 ACC=0 RTX=0`**. LOG (182607): `LINKOK=1`; ICMP echo from **10.200.125.103** `REPLY SOFT PASS N=1..4`; `WHO-HAS PASS N=1..4` `IP=10.200.125.50`; `net_tcp: synack :22 nTx=0 … state=2`; **not** `soft accept`. Host **10.200.125.103**: ping **3/3**; arping **3/3** `2C:56:DC:0B:6A:13`. UDP :7 echo **OK** (`gj208`, 2 ms). UDP :9 klog **PASS** **1400 B**/window (**263200 B**); includes `main: image version=0.1.208`, `M0 OK`, `udx: live elf` rtl+xhci, `sessiond: live spawn PASS`; **not** `sshd: live` in 256 KiB. `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). Hold9 `est=0 acc=0 ack=4` after ssh = handshake ACK reached TCP, **accept never took** (same class as **207**/**203**). UDP klog ≠ login. **login OPEN**. Soft≠product.

**Pack (208):** KERNEL `ffeee47877ca5ce0ea93b3b90db95362eff4000a5bead187012ff21c37e6d994` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `2cf72fcbdebb6a319f08c124ef7026d95c3d0cce87e1e642536fd3b3066c7bec` · xhci `e22b82f6a4fac222407e9108c3cd314700edb2dccc110d421425a93db227e419` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `6056df10b133cc73eb0bb77ce8d11b4e1f8362be948273a97c8100caf76d3ece`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`).

## Prior fly — **v0.1.207** · debug · 206 packed MATCH never host-probed (login OPEN)

**0.1.207 pack.** vs 206 packed MATCH (UDP :9 host-chosen **BE16 want** 1…**1472**, default 1400) **never host-probed**: same klog window; flash this stamp. Host `GJ_UDP_KLOG_WIN` (default 1400). 4-byte-only requests still work. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / UDP klog / `true` ≠ login. **0.2.0** reserved.

**0.1.207 host (glass 163844 / 163848 after this-turn ping/UDP/ssh · 2026-09-01):** title **`STATUS (STATIC) V0.1.207`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=766 TX=222 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 **`TCP22 SYN=0 EST=0 ACK=5 ACC=0 RTX=0`**. LOG (163848): `ICMP ECHO REQ`/`REPLY SOFT PASS N=4` from **10.200.125.103**; `net_tcp: synack :22 nTx=0 … state=2` (send-time lamp); `tcp soft poll rtx=1 total_rtx=1`; `!=host_banner_proof`; **not** `soft accept`. Host **10.200.125.103**: ping **3/3**; arping **3/3** `2C:56:DC:0B:6A:13`. UDP :7 echo **OK** (`gj207`, 2 ms). UDP :9 klog **PASS** **1400 B**/window (**263200 B** in 219 s); includes `main: image version=0.1.207`. Dump is early-boot densify (no `sshd:` live / `Server listening` in 256 KiB). `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). Hold9 `est=0 acc=0 ack=5` after ssh = handshake ACK reached TCP, **accept never took** (same class as **203**; EST=1 window not in this crop). UDP klog ≠ login. **login OPEN**. Soft≠product.

**Pack (207):** KERNEL `4c93f8898891645fd37803a71266656a93a09de458f5ffa1dacbee6f5716e95f` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `cd6ffc18661b50ba115b0efb32e4165cb9a090d217219ffe96b80843ed59632d` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `3eb8cd59b4e186ec8b2b6648557494db883bcb28f23c1c450b16a99091bcc12b`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`).

## Prior fly — **v0.1.206** · debug · UDP :9 host-chosen window (205 512 B / ~1.5 s) (login OPEN)

**0.1.206 pack.** vs 205 host UDP :9 **512 B** windows (~1.5 s each; 256 KiB ~10 min; full 2 MiB ~1.5 h): request is BE32 offset + optional **BE16 want** (1…**1472**); default 1400 if omitted. Host `GJ_UDP_KLOG_WIN` (default 1400). 4-byte-only requests still work. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / UDP klog / `true` ≠ login. **0.2.0** reserved.

**0.1.206 host:** **not host-probed**. Packed MATCH, never flashed this crop. Last host **205**. **login OPEN**. Soft≠product.

**Pack (206):** KERNEL `854f1fb12dbb7fb328fa19553e429837a50a1b97c4e21da6de42bda96db70159` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `cd6ffc18661b50ba115b0efb32e4165cb9a090d217219ffe96b80843ed59632d` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `2c73664a643528b73f9fed30f64624243c574ac39da2976ed6753d4715adfcfc`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`).

## Prior fly — **v0.1.205** · debug · UDP :9 512B + reply_tx (204 klog timeouts) (login OPEN)

**0.1.205 pack.** vs 204 host UDP :9 klog PASS but 1400 B windows timed out (450800 B, no EOF): UDP :9 klog payload **≤512 B**; :7/:9 TX uses `net_eth_reply_tx` (multi-try). Host `gj-udp-klog.sh` timeout 8 s / 8 retries / default cap 256 KiB (`full` for 2 MiB). GDT inventory accepts live TSS busy **0x8B** after LTR (was FAIL vs pre-LTR 0x89). Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / UDP klog / `true` ≠ login. **0.2.0** reserved.

**0.1.205 host (2026-09-01 · no glass this turn):** Host **10.200.125.103**: ping **3/3**; arping **3/3** `2C:56:DC:0B:6A:13`. UDP :7 echo **OK** (`gj205`). UDP :9 klog **PASS** **512 B**/window (~1.5 s RTT); default cap **262144 B** in ~10 min; includes `main: image version=0.1.205`. Dump is early-boot densify (no `sshd: live` / `Server listening` in 256 KiB). **not** `ssh` this turn. UDP klog ≠ login. **login OPEN**. Soft≠product.

**Pack (205):** KERNEL `f35261e5ca83e99786357cd30fe95b6ba26dd617385a794b2d5d0bc086fe6997` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `cd6ffc18661b50ba115b0efb32e4165cb9a090d217219ffe96b80843ed59632d` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `13c1a66c427f25f84c174c09468a82baf65d185c5faa0f334b68caa97f093675`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`).

## Prior fly — **v0.1.204** · debug · UDP :9 klog + ppoll return POLLIN (203 EST=1 ACC=0) (login OPEN)

**0.1.204 pack.** vs 203 glass 130155/130658 (`TCP22 SYN=0 EST=1→0 ACK=5→30 ACC=0`, host banner timeout, UDP :7 echo **5/5**): `ppoll` **returns** POLLIN on TCP listen fds when AcceptQ ESTAB `:22` (203 `continue` stayed in-kernel); vfs_ram sshd_config `ListenAddress 0.0.0.0`; UDP dest **port 9** is a `klog_copy` window (4-byte BE offset, ≤1400 B, 0-byte EOF); port **7** echo unchanged. Host pull: `./scripts/gj-udp-klog.sh` (UDP :9 only, no `:22`). Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / UDP klog / `true` ≠ login. **0.2.0** reserved.

**0.1.204 host (glass 143031 / 143035 boot · 2026-09-01 · host probe this turn):** title **`STATUS (STATIC) V0.1.204`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=140 TX=0 LNK=1`** (photo before this-turn ping/UDP). Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 **`TCP22 SYN=0 EST=0 ACK=0 ACC=0 RTX=0`** (boot; no ssh this crop). LOG (143035): densify + PHY LINK UP + MAC `2C:56:DC:0B:6A:13` + TE_DISARM; **not** `WHO-HAS` / **not** `tcp: synack` in this crop (boot). Host **10.200.125.103**: ping **3/3**; arping **3/3** `2C:56:DC:0B:6A:13`. UDP :7 echo **OK** (`gj204`). UDP :9 klog pull **PASS** (1400 B windows; **450800 B** captured; includes `main: image version=0.1.204`). Full 2 MiB ring not drained this turn (puller timeouts). **not** `ssh` this turn. UDP klog ≠ login. **login OPEN**. Soft≠product.

**Pack (204):** KERNEL `030079c89126ae386845a0c0fdfd7a4c7c647db2db42a7d99c2ec976f9a28329` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `cd6ffc18661b50ba115b0efb32e4165cb9a090d217219ffe96b80843ed59632d` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `318d04c4410215f713cd8246add2f1a4bcc20cd5f12e671e90ce8675edd30c3d`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`).

## Prior fly — **v0.1.203** · debug · accept-after-ESTAB (202 hold9 EST=1 ACC=0) (login OPEN)

**0.1.203 pack.** vs 202 glass 084137/084727 (`TCP22 SYN=0 EST=1→0 ACK=4→10 ACC=0 RTX=0`, host banner timeout, no `soft accept`): `ppoll` does not UDX-yield/park/HLT while AcceptQ ESTAB `:22`; LCN POLLIN/`accept` do not require the shadow `port==22` / listen bit; `net_tcp_accept` takes ESTAB AcceptQ even if sshd’s slot lost `u8Listening`; twin kernel `:22` mint dropped once product listen exists; `pick_next` prefers USER sshd over UDX DRIVER when ESTAB; packed sshd `AddressFamily inet` + `ListenAddress 0.0.0.0`. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / `true` ≠ login. **0.2.0** reserved.

**0.1.203 host (glass 130155 / 130158 first · 130658 / 130654 after this-turn ping/ssh · 2026-09-01):** title **`STATUS (STATIC) V0.1.203`** MATCH both crops. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 first **`UDX INJ=165 TX=8 LNK=1`**; after **`UDX INJ=594 TX=41 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 first **`TCP22 SYN=0 EST=1 ACK=5 ACC=0 RTX=0`**; after **`TCP22 SYN=0 EST=0 ACK=30 ACC=0 RTX=0`**. LOG (130158): `ICMP ECHO REPLY SOFT PASS N=1..2`; `WHO-HAS PASS N=1..3`; `net_tcp: synack :22 nTx=0 … state=2` (send-time lamp); `tcp soft poll rtx=1 total_rtx=1`; `!=host_banner_proof`; **not** `soft accept`. LOG (130654 after): `ICMP ECHO REPLY SOFT PASS N=3..4`; `WHO-HAS PASS N=4`; same send-time `synack state=2`; `tcp soft poll rtx=1 total_rtx=2..4`; `!=host_banner_proof`; **not** `soft accept`. Host **10.200.125.103**: ping **3/3**; arping **3/3** `2C:56:DC:0B:6A:13`. UDP :7 echo **5/5**. `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). Hold9 `est=1→0 acc=0 ack=5→30` = handshake ESTAB, **accept never took**. Accept-after-ESTAB cut ≠ banner. Same class as **202**. **login OPEN**. Soft≠product.

**Pack (203):** KERNEL `eae27576028209a9ac191f0f418154fdf6ab10281f0a11c6700624e7fc294971` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `cd6ffc18661b50ba115b0efb32e4165cb9a090d217219ffe96b80843ed59632d` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `4142006ca3ffe2804716a82cb2f6b776fe3d17fa11d25bfc778bcc9700f3aac9`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/` (`sshd` vs `build/openssh-dut/sshd`; `build/esp` sshd is stale).

## Prior fly — **v0.1.202** · debug · TCP22 STATUS hold9 syn/est/ack/acc/rtx (201 banner timeout) (login OPEN)

**0.1.202 pack.** vs 201 glass 081435 (`synack :22 nTx=0 state=2`, no `soft accept`, host banner timeout): STATUS hold9 `TCP22 syn= est= ack= acc= rtx=` from live slots + silent `:22` ACK / accept-take tallies (poll cadence, not ACK-path kprintf). After `ssh`: `syn=1 ack=0` → ACK never reached TCP; `ack≥1 est=0` → ESTAB miss; `est=1 acc=0` → accept miss; `acc=1` → banner/sshd-session. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / `true` ≠ login. **0.2.0** reserved.

**0.1.202 host (glass 084137 / 084142 boot+first ssh · 084727 / 084713 after this-turn ping/ssh · 2026-09-01):** title **`STATUS (STATIC) V0.1.202`** MATCH both crops. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 first **`UDX INJ=151 TX=6 LNK=1`**; after **`UDX INJ=610 TX=19 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. Hold9 first **`TCP22 SYN=0 EST=1 ACK=4 ACC=0 RTX=0`**; after **`TCP22 SYN=0 EST=0 ACK=10 ACC=0 RTX=0`**. LOG (084142): densify + PHY LINK UP + MAC `2C:56:DC:0B:6A:13` + TE_DISARM; `ICMP ECHO REPLY SOFT PASS N=1..2`; `WHO-HAS PASS N=1..3`; `net_tcp: synack :22 nTx=0 … state=2` (send-time lamp). LOG (084713 after): `WHO-HAS PASS N=4`; `ICMP ECHO REPLY SOFT PASS N=3..4`; same send-time `synack state=2`; `net: tcp soft poll rtx=1 tw_reap=0 total_rtx=1 total_tw=0`; `!=host_banner_proof`; **not** `soft accept`. Host **10.200.125.103**: ping **2/3** (33% loss, rtt 1.6–2.0 s); arping **3/3** `2C:56:DC:0B:6A:13`. `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). Hold9 `est=1→0 acc=0 ack=4→10` = handshake ESTAB, **accept never took**, child gone after client banner timeout (FIN/RST class). ACK-never-consumed class **disproven**. **login OPEN**. Soft≠product.

**Pack (202):** KERNEL `4c62a49d99cc60b7b33b8f866ac77663134d1403a449bd8dc4592f645077d481` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `cd6ffc18661b50ba115b0efb32e4165cb9a090d217219ffe96b80843ed59632d` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `6d799c4b1353e0b7669eeea6a4e593acb0f0de019ef4984a6a18703a6943e27e`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/`.

## Prior fly — **v0.1.201** · debug · FOVW/post-TX RX reclaim + keep :22 SYN_RCVD on giveup (200 banner timeout) (login OPEN)

**0.1.201 pack.** vs 200 glass 185750 (`synack :22 nTx=0 state=2`, ICMP reply PASS N=3, no `soft accept`, host banner timeout): `rtl8168_udx` RX reclaim after TX OWN+TPPOLL, after the TX loop, and a second pass on FOVW; `rok_retry` uses the same reclaim helper (re-arm). `net_tcp` does **not** `tcp_drop_syn_rcvd` a `:22` AcceptQ SYN_RCVD at `TCP_RTX_MAX` (late ACK can still ESTAB). Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / `true` ≠ login. **0.2.0** reserved.

**0.1.201 host (glass 080412 / 080418 · 2026-09-01 · host probe this turn):** title **`STATUS (STATIC) V0.1.201`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=58 TX=0 LNK=1`** (photo before this-turn ping/ssh). Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. LOG (080418): densify + PHY LINK UP + lab IP + TE_DISARM; **not** `WHO-HAS` / **not** `tcp: synack` in this crop (boot). Host **10.200.125.103**: ping **3/3**; arping **3/3** `2C:56:DC:0B:6A:13` (neigh REACHABLE). `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). Same class as **200**. FOVW/post-TX reclaim / keep-SYN_RCVD-giveup cut ≠ banner. Hold4 `TX=0` at boot photo ≠ L3 fail (ping **3/3**). After-traffic glass **081439 / 081435**: title MATCH; hold4 **`UDX INJ=832 TX=11 LNK=1`**. LOG (081435): `ICMP ECHO REQ`/`REPLY SOFT PASS N=2..3` from **10.200.125.103**; `WHO-HAS PASS N=1..4`; `net_tcp: synack :22 nTx=0 tx=0 busy=0 kick=0 rx=0 state=2` (`ST_SYN_RCVD`); **not** `rtx=` / **not** `soft accept` in this crop. Same SYN_RCVD class as **200**. **login OPEN**. Soft≠product.

**Pack (201):** KERNEL `e5853e651a2bd78a551ab9ab21b26ae92cf8c1b20413a063d11f841c6a9314e1` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `cd6ffc18661b50ba115b0efb32e4165cb9a090d217219ffe96b80843ed59632d` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `4432e87b59f5f4523df9c07beb0d89214d19d8c5bcae5313061081e3f23a692c`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/`.

## Prior fly — **v0.1.200** · debug · RX reclaim in TX OWN wait + accept leftover listen (199 SYN_RCVD banner timeout) (login OPEN)

**0.1.200 pack.** vs 199 glass 165446 (`synack :22 nTx=0 state=2`, host banner timeout, no `soft accept`): `rtl8168_udx` `l2_poll` reclaims RX **inside** the TX OWN 4096-pause so a handshake ACK cannot FOVW while SYN-ACK TX is in flight; `net_tcp_accept` takes ESTABLISHED AcceptQ `:22` even with leftover `u8Listening` (POLLIN already did). Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / `true` ≠ login. **0.2.0** reserved.

**0.1.200 host (glass 185456 / 185502 · 2026-08-31 · host probe this turn):** title **`STATUS (STATIC) V0.1.200`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=145 TX=0 LNK=1`** (photo before this-turn ping/ssh). Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. LOG (185502): densify + PHY LINK UP + MAC `2C:56:DC:0B:6A:13` + TE_DISARM; **not** `WHO-HAS` / **not** `tcp: synack` in this crop (boot). Host **10.200.125.103**: ping **2/3** (33% loss); arping **3/3** `2C:56:DC:0B:6A:13` (neigh REACHABLE). `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). Same class as **199**. RX-in-TX-wait / leftover-listen accept cut ≠ banner. Hold4 `TX=0` at photo ≠ L3 fail. LOG (185750 after ping/ssh): `WHO-HAS PASS N=1..4`; `ICMP ECHO REQ`/`REPLY SOFT PASS N=1..3` from **10.200.125.103**; `net_tcp: synack :22 nTx=0 tx=0 busy=0 kick=0 rx=0 state=2` (`ST_SYN_RCVD`); **not** `rtx=` / **not** `soft accept` in this crop. Same SYN_RCVD class as **199**. **login OPEN**. Soft≠product.

**Pack (200):** KERNEL `f8f754c50eee9bd5b8d0546bc843b1eee165c058b13abd91a572d270bc503583` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `dec9263016884fe457c9429bc961d1544127f72e93f5d713593c4f21d44b0fdf` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `c3f33852b38baf17c40a5872994d2871507acc885efb7f1caa13234079ed3deb`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/`.

## Prior fly — **v0.1.199** · debug · :22 ACK FCS/runt/48B + locate/doff (198 SYN_RCVD RTX) (login OPEN)

**0.1.199 pack.** vs 198 glass 141827 (`synack :22 nTx=0 state=2`, `rtx=1..6`, no `soft accept`): rtl inject **raw** when `Frame_Length<64` (strip FCS only `≥64`) + `RCR.AR` runt accept; `net_tcp` `:22` ACK gate `cb≥48` (`f22Ack`) and truncated `doff` not InputMiss; 4-tuple recover skips live ESTABLISHED; UDX locate commits offset 0 for DIX IPv4 TCP; ETH_INJECT clamps TCP to `14+tot_len`; `accept()` POLLIN when AcceptQ ESTAB `:22`. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / `true` ≠ login. **0.2.0** reserved.

**0.1.199 host (glass 163757 / 163803 boot · 164325 / 164321 after ping/ssh · 2026-08-31):** title **`STATUS (STATIC) V0.1.199`** MATCH both crops. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 boot **`UDX INJ=4325 TX=0 LNK=1`**; after traffic **`UDX INJ=4801 TX=23 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX WIRE OWN=16 INJ=9 C=0`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. LOG (163803 boot): densify + MAC `2C:56:DC:0B:6A:13` + TE_DISARM; **not** `WHO-HAS` / **not** `tcp: synack`. LOG (164321 after): `NET_ETH: WHO-HAS PASS N=3` / `N=4` `IP=10.200.125.50`; **not** `tcp: synack` / **not** `rtx=` / **not** `soft accept` / **not** ICMP echo in this crop. Host **10.200.125.103**: ping **3/3**; arping **3/3** `2C:56:DC:0B:6A:13`. `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). Same class as **198**. FCS/runt/48B cut ≠ banner. Hold4 `TX=23` after traffic ≠ login. Reboot glass **165443 / 165446**: title MATCH; hold4 **`UDX INJ=236 TX=0 LNK=1`**; hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. LOG (165446): `WHO-HAS PASS N=1..4`; `ICMP ECHO REQ`/`REPLY SOFT PASS N=1..2` from **10.200.125.103**; `net_tcp: synack :22 nTx=0 tx=0 busy=0 kick=0 rx=0 state=2` (`ST_SYN_RCVD`); **not** `rtx=` / **not** `soft accept` in this crop. Same SYN_RCVD class as **198**. **login OPEN**. Soft≠product.

**Pack (199):** KERNEL `d0c4790fab764d1a0bbf6bbef62804d5537fa7567f1b9ac8993cc7ebf1981962` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `234f26e61adbf0c164beca53b890cf140fa263280354fe49a9b100638d21d397` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `f10d8975dc0a5a198e7829fb8f6b71953f5814f21447aaf91a74204c4068e9ad`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/`.

## Prior fly — **v0.1.198** · debug · :22 ACK recover + UDX locate/TX (197 SYN_RCVD RTX) (login OPEN)

**0.1.198 pack.** vs 197 glass 133534 (`synack :22 nTx=0 state=2`, `rtx=1`, no `soft accept`): `:22` ACK not InputMiss when `cb` short of `ip_tot`; last-chance AcceptQ recover (incl. leftover `u8Listening`); UDX L2 locate tot_len-aware; `AF_INET6` STREAM → `net_tcp`; TX OWN wait even with no RX this poll. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / `true` ≠ login. **0.2.0** reserved.

**0.1.198 host (glass 141522 / 141530 / 141827 · 2026-08-31):** title **`STATUS (STATIC) V0.1.198`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=158 TX=0 LNK=1`** (photo before this-turn ping/ssh). Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. LOG (141530): densify + PHY LINK UP + MAC `2C:56:DC:0B:6A:13` + TE_DISARM; **not** `WHO-HAS` / **not** `tcp: synack` in this crop (boot). LOG (141827, after ping/ssh): `ICMP ECHO REPLY SOFT PASS N=3` from **10.200.125.103**; `WHO-HAS PASS N=1..4`; `net_tcp: synack :22 nTx=0 tx=0 busy=0 kick=0 rx=0 state=2` (`ST_SYN_RCVD`); `net: tcp soft poll rtx=1 total_rtx=1..6`; `!=host_banner_proof`; **not** `soft accept`. Host **10.200.125.103**: ping **2/3** (33% loss); arping **3/3** `2C:56:DC:0B:6A:13`. `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). Same class as **197**. ACK-recover / locate / AF_INET6 / TX-wait cut ≠ ESTAB (`RTX=1..6`, no accept). Soft `!=host_banner_proof` ≠ banner. **login OPEN**. Soft≠product.

**Pack (198):** KERNEL `ada65ba58dd7e833dedb0205793707936faaab022471faab188317b9e3fa5425` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `6e0368727fc96bf4556d7126bfe4b35aa8d87ddbd6f96db75be4e34445ecc101` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `43eec8a61f9f6dc193995b9b7363c202368cb7e6d6206d3d7e3b11ad538b3250`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/`.

## Prior fly — **v0.1.197** · debug · fork QoS inherit + ppoll yield-before-walk (196 banner timeout) (login OPEN)

**0.1.197 pack.** vs 196: `thread_create_user` inherits caller QoS so OpenSSH `daemon()` listener stays `GJ_QOS_DRIVER`; sshd `ppoll` yields to UDX **before** the fd walk; accept `EAGAIN` yields when `ETH_UDX_READY`. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved.

**0.1.197 host (glass 133125 / 133121 / 133534 · 2026-08-31):** title **`STATUS (STATIC) V0.1.197`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=21 TX=0 LNK=1`** (photo before this-turn ping/ssh). Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. LOG (133121): densify + PHY LINK UP + MAC `2C:56:DC:0B:6A:13` + TE_DISARM; **not** `WHO-HAS` / **not** `tcp: synack` in this crop (boot). LOG (133534, after ping/ssh): `ICMP ECHO REPLY SOFT PASS N=2..3` from **10.200.125.103**; `WHO-HAS PASS N=1..3`; `net_tcp: synack :22 nTx=0 tx=0 busy=0 kick=0 rx=0 state=2` (`ST_SYN_RCVD`; virtio tx/rx lamps 0 on UDX); `net: tcp soft poll rtx=1 total_rtx=1`; `!=host_banner_proof`; **not** `soft accept`. Host **10.200.125.103**: ping **3/3**; arping **3/3** `2C:56:DC:0B:6A:13`. `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). Same class as **196**. Fork-QoS / yield-before-walk cut ≠ banner. SYN-ACK on wire (`nTx=0` success + client ESTAB); child still `SYN_RCVD` (`RTX=1`, no accept). Hold4 `TX=0` at photo ≠ L3 fail. Soft `!=host_banner_proof` ≠ banner. **login OPEN**. Soft≠product.

**Pack (197):** KERNEL `323e47798bb641cb06754a22e3c78ee5b7f8eb526cc0358008e3461f46d34006` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `29145b5fd472315e357b90c75ee36c0cb4ffb52217c186e26e4db0af6ecbd004` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `0c484b8565fd9ef33927c362f42145681c5a3a9ee9be076c5a125abbaea9bf77`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/`.

## Prior fly — **v0.1.196** · debug · UDX DRIVER + ppoll yield / :22 any-ACK (195 banner timeout) (login OPEN)

**0.1.196 pack.** vs 195: UDX live elf `GJ_QOS_DRIVER`; sshd `ppoll` second yield + no `HLT` when `ETH_UDX_READY`; `:22` SYN_RCVD any-ACK → ESTABLISHED; recover child without requiring Rip. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved.

**0.1.196 host (glass 105455 / 105459 · 2026-08-31):** title **`STATUS (STATIC) V0.1.196`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=591 TX=0 LNK=1`** (photo before this-turn ping/ssh). Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. LOG (105459): densify + MAC `2C:56:DC:0B:6A:13` + TE_DISARM; **not** `WHO-HAS` / **not** `tcp: synack` in this crop (boot). Host **10.200.125.103**: ping **3/3** (one rtt 821 ms); arping **3/3** `2C:56:DC:0B:6A:13`. `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). Same class as **195**. DRIVER/ppoll/any-ACK cut ≠ banner. Hold4 `TX=0` at photo ≠ L3 fail (ping **3/3**). **login OPEN**. Soft≠product.

**Pack (196):** KERNEL `91e8cb79a5d3d2efcda2fd8f0089e720a94a7e1689004a9c5cd693ead3b1ad0b` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `29145b5fd472315e357b90c75ee36c0cb4ffb52217c186e26e4db0af6ecbd004` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `53fe056d2fb205d036340bbe0ca6649c7a6a5c7bf14897ea83b360042f154bef`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/`.

## Prior fly — **v0.1.195** · debug · SYN_RCVD ACK=ISN+1 (194 banner timeout) (login OPEN)

**0.1.195 pack.** vs 194: handshake ACK of our ISN (`ack == SndUna+1`) → ESTABLISHED; `:22` SYN_RCVD child recover; generic ACK does not drop SYN-ACK rtx unless ESTABLISHED. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved.

**0.1.195 host (glass 011419 / 011424 / 012354 · 2026-08-31):** title **`STATUS (STATIC) V0.1.195`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ=PASS CCS=1`. Hold4 **`UDX INJ=128 TX=5 LNK=1`**. Hold5 `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`. Hold6 `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. LOG (011424): densify + `WHO-HAS PASS N=1` / `N=2` `IP=10.200.125.50`; MAC `2C:56:DC:0B:6A:13`; **not** `tcp: synack` in this crop (boot/ARP). LOG (012354, after ssh): `!=host_banner_proof`; `dual_dod_b=OPEN`; `product_sshd_tcp22=OPEN until_DUT=1`; `net: tcp soft poll rtx=1 tw_reap=0 total_rtx=3..6 total_tw=0`. **Not** DUT `SSH-2.0`. Host **10.200.125.103**: ping **3/3**; arping **3/3** `2C:56:DC:0B:6A:13`. `ssh -o ConnectTimeout=8` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange**. Same class as **194** (`RTX=1..6`). SYN_RCVD ACK cut ≠ banner. Soft `!=host_banner_proof` ≠ banner. **login OPEN**. Soft≠product.

**Pack (195):** KERNEL `47417d615bcd957727ea0d079fc0a8584466d716f744ce556d64c2038a62fe3a` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `29145b5fd472315e357b90c75ee36c0cb4ffb52217c186e26e4db0af6ecbd004` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `330c7d8984e6e0e7474f79fa498139cd00bd4979adc6a59db11ef1a4578c344a`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/`.

## Prior fly — **v0.1.194** · debug · OpenSSH before netstackd (193 L3 ping) (login OPEN)

**0.1.194 pack.** vs 193: OpenSSH minted **after UDX, before netstackd**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved.

**0.1.194 host (glass 181013 / 181017 · 2026-08-30):** title **`STATUS (STATIC) V0.1.194`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=NONE TES=0 … TE_DISARM`. Hold3 `UDX XHCI PASS RS=0`. Hold4 **`UDX INJ=328 TX=13 LNK=1`**. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. LOG: `WHO-HAS PASS`; ICMP echo/reply from **10.200.125.103**; `tcp: SYNACK :22 STATE=2`; `RTX=1..6`. Host ping **3/3**; `ssh` **Connection established**, local `SSH-2.0-OpenSSH_9.9`, **timed out during banner exchange** (no DUT `SSH-2.0`). **login OPEN**. Soft≠product.

**Pack (194):** KERNEL `4d2b844ca52175c0fec330ccfe3e5a75f71d20bc8ca0aa6f33019bc107b63e1f` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `29145b5fd472315e357b90c75ee36c0cb4ffb52217c186e26e4db0af6ecbd004` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `1d9013b4a8add3a5f9dba28f9a8ebf3a04aaa2fd674c681c5fa3957c3717e884`.

## Prior fly — **v0.1.193** · debug · UDX before netstackd (192 3–6 blank) (login OPEN)

**0.1.193 pack.** vs 192 glass (holds 3–6 blank after netstackd densify): UDX residual runs **after sessiond, before netstackd**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved.

**0.1.193 host (glass 165307 / 165312 · then 165520 / 165525 · 2026-08-30):** title **`STATUS (STATIC) V0.1.193`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold3 `UDX XHCI PASS RS=0 IMAN=1 IRQ-PASS CCS=1` (Dual DoD A still **OPEN**, never RS=1). First crop (165307): hold2 `TE MODE=HW TES=1 … ID1G`; hold4 `UDX INJ=0 TX=0 LNK=1`; `UDX RST=1 MDIO=0 LNK=1 BAR=2`. Second crop (165520): hold2 `TE MODE=NONE TES=0 … TE_DISARM`; hold4 **`UDX INJ=16 TX=2 LNK=1`**; `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1`; `UDX MAC_RCLM RDS=1 TE_RE=1`. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. LOG: `WIRE-OWNER=UDX` `PHY LINK UP` `WHO-HAS PASS` `IP=10.200.125.50`. Host **10.200.125.103**: ping **5/5**; arping **4/4** `2C:56:DC:0B:6A:13`. Later neigh **FAILED** (DUT left L3). SSH **No route to host** (not a banner). **login OPEN**. Soft≠product.

**Pack (193):** KERNEL `9d4625ef1c777d342d09860f894fc3d3d88a2ee67c5f7586edbafced0d370be4` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `29145b5fd472315e357b90c75ee36c0cb4ffb52217c186e26e4db0af6ecbd004` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `2117f1f136b0863e12bf176f4f66dd11a3d8e6f9f9d4204a5e221575ef309b6e`.

## Prior fly — **v0.1.192** · debug · LINUX UDX elf_load+handoff (191 3–6 blank) (login OPEN)

**0.1.192 pack.** vs 191 glass (holds 3–6 blank): `rtl8168_udx` / `xhci_udx` spawn like OpenSSH — LINUX `elf_load` + handoff stack — **before** catalog `process_spawn`. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved.

**0.1.192 host (glass 104510 / 104505 · 2026-08-30):** title **`STATUS (STATIC) V0.1.192`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=HW TES=1 TT=ML SLPT=1 RDY BUS3 ID1G`. Holds **3–6 blank** — live-spawn miss-first (`UDX xhci miss` / `UDX rtl miss`) **unpainted**, so `main_udx_linux_elf_spawn` was not reached (residual sat after netstackd 32-yield). Hold7 `IP 10.200.125.50 :22`. Hold8 `DoD A=OPEN B=OPEN`. LOG (104505): densify chain `RTL8168_UDX>NETSTACKD>SSHD` `FREESTANDING_RTL=SKIP` `DUAL_DOD_B=OPEN` — **not** hold4 / not `udx: live elf`. **L3 not in these photos**. **login OPEN**. Soft≠product.

**Pack (192):** KERNEL `e65fbaf7df6101fd2ae1eaf31b439ae0abc3178b895ac915adafeda0f3d128e6` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `29145b5fd472315e357b90c75ee36c0cb4ffb52217c186e26e4db0af6ecbd004` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `a90c2bbddb616e7eff65822810bc254534033a31c46357879e76ae2b1db3aa9a`.

## Prior fly — **v0.1.191** · debug · stamp of 190 spawn glass (login OPEN)

**0.1.191 pack.** Operator-named debug stamp of the **0.1.190** tree. Kernel pin hold3/4 on catalog ELF mint (`UDX xhci elf` / `UDX inj=0 tx=0 lnk=0`) or miss (`UDX xhci miss` / `UDX rtl miss`); `UDX op11 copy` if `_start` ran but copy failed. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / `true` ≠ login. **0.2.0** reserved.

**0.1.191 host (glass 152322 / 152325 · 2026-08-29):** title **`STATUS (STATIC) V0.1.191`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP`. Hold1 `M0 OK`. Hold2 `TE MODE=HW TES=1 TT=ML SLPT=1 RDY BUS3 ID1G`. Holds **3–6 blank** — spawn glass (`miss` / `elf` / `inj=0` / `op11 copy` / live `inj=` / `rs=0`) **unproven**; `spawn_host_glass_udx` lives only in `spawn_host_elf_try_run`, so that path did not paint. Hold7 `IP 10.200.125.50 :22`. Hold8 `DoD A=OPEN B=OPEN`. LOG (152325): `LOG (FAST) - PRODUCT + XHCI (SOFT FLOOD FILTERED)` densify chain `RTL8168_UDX>NETSTACKD>SSHD` `FREESTANDING_RTL=SKIP` `DUAL_DOD_B=OPEN` `AGENT_NE_CLOSE=1` `BAR=V2026.08.04.75` — **not** hold4 / not `host_blob` / not spawn miss. **L3 not in these photos**. **login OPEN**. Soft≠product.

**Pack (191):** KERNEL `5757a0db4bcfad8f3adaf32103792102d758a49aef0f94ed10722c874a21f1e5` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `29145b5fd472315e357b90c75ee36c0cb4ffb52217c186e26e4db0af6ecbd004` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `8105ebbcc8d4d29ff992f21b9eafb2a33dac2fc374825552d2dd625c188c3576`. Extracted ESP GPT p1 @ 1 MiB MATCH vs `build/`.

## Prior fly — **v0.1.190** · debug · spawn glass hold3/4 (189 3–6 blank) (login OPEN)

**0.1.190 pack.** Packed, **not host-probed**. vs 189 glass (holds 3–6 blank): kernel pin hold3/4 on catalog ELF mint (`UDX xhci elf` / `UDX inj=0 tx=0 lnk=0`) or miss (`UDX xhci miss` / `UDX rtl miss`); `UDX op11 copy` if `_start` ran but copy failed; extra yields after ELF thr. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. **0.2.0** reserved.

**Pack (190):** KERNEL `dc48617b986478e4a6d42ba48deb2cb940971a3e52cdef99a3926ee505ee4073` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `29145b5fd472315e357b90c75ee36c0cb4ffb52217c186e26e4db0af6ecbd004` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `cc669d2e1e20d685fd98e3612ac44ce20a96391a1f886cb8dbd9b9c5a7b4140a`.

## Prior fly — **v0.1.189** · debug · sessiond EXIT=485; UDX BAR2 before probe (login OPEN)

**0.1.189 pack.** vs 188: sessiond `GJ_SYS_EXIT=485` + pause (not Linux `open=2` + `hlt`); UDX residual after netstackd; BAR2 window **before** probe. Catalog UDX LINUX. Doors NET **480** / PLATFORM **481** / NOTIFY **482** / DDI **483** / YIELD·EXIT·DEBUG **484–486**. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / `true` ≠ login. **0.2.0** reserved.

**0.1.189 host (glass 141030 / 141035 · 2026-08-29):** title **`STATUS (STATIC) V0.1.189`** MATCH. **Not** `FAULT PINNED` / **not** `USER KILL #GP` (188 sessiond `hlt` class **gone** on this stamp). Hold1 `M0 OK`. Hold2 `TE MODE=HW TES=1 TT=ML SLPT=1 RDY BUS3 ID16`. Holds **3–6 blank** (xhci `rs=0` / `UDX inj=` **unproven**). Hold7 `IP 10.200.125.50 :22`. Hold8 `DoD A=OPEN B=OPEN`. LOG (141035): `LOG (FAST) - PRODUCT + XHCI (SOFT FLOOD FILTERED)` densify chain `RTL8168_UDX>NETSTACKD>SSHD` `FREESTANDING_RTL=SKIP` `DUAL_DOD_B=OPEN` `AGENT_NE_CLOSE=1` — **not** hold4 / not `host_blob`. **L3 not in these photos**. **login OPEN**. Soft≠product.

**Pack (189):** KERNEL `db23dbf35f5c0835f1b27203f72c7f1c22a923794e4a5161ec0fb21d5fe95886` · sshd `7520d90f21b0681cfcea3cadfd7d5a344f8ace6598fe8f7ba19e2dcd247352e0` · rtl `29145b5fd472315e357b90c75ee36c0cb4ffb52217c186e26e4db0af6ecbd004` · xhci `3cc66ced92af625269f63e1640089469151d8e7fb43c07a544a5a783c8ecdf45` · sh `bfbfc47ac8629710e749fd23ba357eee161725dd12d6b04f11dfdc1f3ceaf3a3` · img `498578651492e207fb92aa8d1ae8afc7c542b3c046a1e3e4d2d0f2d2aec89246`.

## Prior fly — **v0.1.188** · LINUX UDX; doors off 96/98/99/103 (login OPEN)

**0.1.188 pack.** Catalog UDX (`rtl8168_udx` / `xhci_udx` / `ddi_host_gj`) is **LINUX** personality. Native doors moved off Linux ABI: NET **480**, PLATFORM_INFO **481**, NOTIFY_WAIT **482**, DDI **483** (YIELD/EXIT/DEBUG_LOG **484–486**). Linux 96/98/99/103 stay gettimeofday/getrusage/sysinfo/klogctl. BAR2 MAP; ELF-first spawn; hold4 pin even on MAP miss; netstackd stays live on HW empty DGRAM. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / `true` ≠ login. **0.2.0** reserved.

**0.1.188 host (glass 185649 / 185655 / 185659 · 2026-08-28):** title **`STATUS (STATIC) V0.1.188`** MATCH. **Not** `FAULT PINNED` / **not** FAULT HALTED. Hold0/1 overwritten **`USER KILL #GP`** `RIP=0x40005E8` `CR2=0` `THR=69` `TAG=RI` (RING3). Hold2 `TE MODE=HW TES=1 TT=ML SLPT=1 RDY BUS3 ID16`. Holds 3–6 **blank**. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. STATE: GOP UP · UEFI START · MEMORY READY · NET L2 · IOMMU TE · SMP · **M0 OK**. LOG: sessiond ELF `ENTRY=0x4000600` `THR=69` enter user then **`TRAP VEC=13 #GP RING=3 ERR=0x0 RIP=0x40005E8`**; policy **KILL NOT HALT**; `sessiond: live spawn PASS` then netstackd `THR=70` enter `0x4001050`. RIP **`hlt`** in sessiond `fail_exit` after `gj_syscall1(nr=2)` — packed sessiond still used **old `GJ_SYS_EXIT=2`**; kernel 188 EXIT is **485**, so `gj_exit` returned and user `hlt` `#GP`. Soft≠product. **L3 not in these photos**. **login OPEN**.

**Pack (188):** KERNEL `f17f59910033f4f2e35c8f80a7ca53aee209803e273c8bcf32ea530aae2d6e77` · sshd `471ad8a11aad7541343f1f0af71c70f0b0341543396366ba9698d1b7c777bcbb` · rtl `0c506056607e378dcc54dd70b33c3ef1a2c5bd041fd0d5603925aa902c78afb8` · xhci `1d594f045acd44fbd92f95c3bd2581ef240228c1822aec68df81764c98b8b7a6` · sh `6725f1c3100271f36b4a12cf8c5c81e9bf768fa1049d6be9c638a6fda7f680b9` · img `6b2283f65d28fe2ed2c03da1fb9ec5d41e2dae27da5d3ae936f88ca5b756260e`.

## Prior fly — **v0.1.187** · no HIGH identity-walk (186 `#PF` retry) (login OPEN)

**0.1.187 pack after 186 FAULT HALTED.** Page tables / spawn stack / ELF zeros refuse PA ≥ 4 GiB as identity VA; `alloc_table` LOW then ID never HIGH; extra DRHD TES; Command-after-OPEN; BAR phys strip. Dual DoD **A/B OPEN**. Never `USBCMD.RS=1`. Hold7 IP ≠ L3. Banner / `true` ≠ login. **0.2.0** reserved.

**0.1.187 host (glass 173055 / 173059 / 173104 · 2026-08-28):** title **`STATUS (static) v0.1.187`** MATCH · **no** `FAULT PINNED` (186 halt closed). Hold1 `M0 OK`. Hold2 `TE MODE=HW TES=1 TT=ML SLPT=1 RDY BUS3 ID16`. Holds 3–6 **blank** (xhci / `UDX inj=` **unproven**). Hold7 `IP 10.200.125.50 :22`. Hold8 `DoD A=OPEN B=OPEN`. STATE: GOP UP · UEFI START · MEMORY READY · NET L2 · IOMMU TE · SMP · **M0 OK** (not FAULT HALTED). LOG: `vmm: as_create cr3=0x3221B000` (~802 MiB, **< 4 GiB**) then `process: as_create cr3=0x3221B000`; `netstackd: live spawn PASS`; `netstackd-gj: recv FAIL`. **L3 not in these photos** — host `arping`/`ping` still needed. **login OPEN**.

**0.1.187 LOG (glass 173444):** still live (not FAULT). `UDX HOST TEARDOWN=1` (soft H3 lamp). `process: death as_destroy cr3=0x36988000 skip=long_lived` (~874 MiB, **< 4 GiB**). Death tallies `as_skip=2` `long_lived=2` `keep_live` `product_hosts=UDX` `soft!=product` `not product gate`. Holds 3–6 still **not** in this crop. **login OPEN**.

**0.1.186 host (glass 114947 / 114952 / 114955 · 2026-08-28):** title **`STATUS FAULT PINNED v0.1.186`** (stamp MATCH). `FAULT VEC=14` `#PF` `RIP=0x1208E4` (`memset`) `CR2=0xCC6617000` `THR=1`. Hold2 `TE MODE=HW TES=1 TT=ML SLPT=1 RDY BUS3 ID16`. Holds 3–6 **blank**. Hold7 IP pin. Hold8 `DoD A=OPEN B=OPEN`. STATE: GOP UP · UEFI START · MEMORY READY · NET L2 · IOMMU TE · SMP · **FAULT HALTED**. LOG: `vmm: as_create cr3=0xCC6616000` then `process: as_create cr3=0xCC6616000` (HIGH ~51 GiB PML4; next page identity-walk `#PF`). **L3 not probed** (halt). **login OPEN**.

**0.1.185 host (glass 151408 / 151415 · lab `10.200.125.103`):** title **v0.1.185**; hold1 `M0 OK`; hold2 `TE MODE=HW TES=1 TT=ML SLPT=1 RDY BUS3 ID16`; holds 3–6 **not on glass**; hold7 IP pin; hold8 `DoD A=OPEN B=OPEN`. Host ping **0/5** unreachable; arping **0/4**; ssh `true` **No route to host** 255; neigh FAILED. Same L3 FAIL as 184 132433. **login OPEN**.

**0.1.184 host (glass 132433 · lab `10.200.125.103`):** title **v0.1.184**; hold7 IP pin; host ping/arping **FAIL** (neigh FAILED). Overnight T0 PTY was same stamp string. **login OPEN**.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` (hog `:22`).

| Hold | Expect after flash (187 — no FAULT; photograph hold4) |
|------|--------|
| title | `STATUS (static) v0.1.187` |
| 1 | `M0 OK dash SKIP isolate` |
| 2 | `TE mode=hw tes=1 tt=ML slpt=1 rdy bus3 id1g` (lamp; ≠ L3) |
| 3 | `UDX xhci PASS rs=0` (Dual DoD A **OPEN**) |
| 4 | `UDX inj=<N> tx=<M> lnk=<0|1>` (photograph this) |
| 5 | `UDX te_disarm … own= rok= fovw=` |
| 6 | `UDX mac_rclm rds= te_re=` |
| 7 | `IP 10.200.125.50 :22` (static pin; ≠ ARP) |
| 8 | `DoD A=OPEN B=OPEN` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS=1). Dual DoD B **OPEN** until host **interactive SSH login**.

**Pack:** `make hwtest-img` → `build/greenjade-hwtest.img` (ESP GPT p1 @ 1 MiB extract MATCH vs `build/`).  
KERNEL `e354cc576901534179fc5e489e0b4ba7b9717482978abe17a7454f103741e913`  
sshd `471ad8a11aad7541343f1f0af71c70f0b0341543396366ba9698d1b7c777bcbb`  
rtl `36e33f6571e7164f99f1073b0e7c8845e6bac0de8473995139b9988a6a58dad5`  
xhci `304e948fc3cf714496ec10d80ed8865fbf1549e788f8f12f95477934e624c6bb`  
sh `6725f1c3100271f36b4a12cf8c5c81e9bf768fa1049d6be9c638a6fda7f680b9`  
img `b956ee8630bfd2583aac938872f860f5a1c98fac128ae36785bb6b3160d186a8`.

**Flash (destroys the stick):** `sudo ./scripts/install-hwtest-usb.sh /dev/sdX`  
**DUT:** G752VT · Secure Boot **off** · UEFI USB · lab **10.200.125.50**.

| Check | What to look for | Close? |
|-------|------------------|--------|
| Flash identity | GOP **STATUS (static) v0.1.187** · **no** `FAULT PINNED` | Confirm cut |
| Isolate | hold1 **`M0 OK dash SKIP isolate`** · no `USER KILL` / `FAULT PINNED` | Wiring. Do **not** un-isolate |
| Lab IP | hold7 **`IP 10.200.125.50 :22`** | Wiring; not L3 |
| xhci **A** | hold3 **`UDX xhci PASS rs=0`**; **RS off** | Dual DoD A **OPEN** |
| UDX L2 | hold4 **`UDX inj= tx= lnk=`** | Diagnose PHY/RX/TX |
| L3 | `ping` / `arping 10.200.125.50` | Want **PASS**. **login OPEN** |
| Interactive `ssh -t` | prompt + typed command | Dual DoD B close only then |

## Prior fly — **v0.1.186** · Command-after-OPEN (FAULT HALTED)

**0.1.186 packed.** Dual DoD **A/B OPEN**. Host glass 114947 FAULT PINNED `#PF` HIGH CR3. L3 not probed. **0.2.0** reserved.

## Prior fly — **v0.1.185** · 8168 live PCI Command MSE|BME (login OPEN · L3 FAIL)

**0.1.185 pack of BME CF8 poke** (`ddi_door` live Command 0x04 for `10ec:8168`; UDX host `CFG_WRITE` 0x0006). Dual DoD **A/B OPEN**. Host glass 151408 L3 FAIL (ping 0/5, arping 0/4, No route). **0.2.0** reserved.

## Prior fly — **v0.1.184** · exec TX drain after 183 Sending command (login OPEN)

**0.1.184 packed.** Dual DoD **A/B OPEN**. GOP isolate stays. Never `USBCMD.RS=1`. `true` exit 0 ≠ login. **0.2.0** reserved.

**This cut (vs 183 glass 100643 FAIL):** `Sending command: true` **PASS**; exec CHANNEL_SUCCESS / exit-status dropped (124). Drain after each exec reply (`ssh_send_drain` == n + `ssh_tx_drain`). Stay-open **return 2**. GOP isolate stays.

**0.1.183 host (glass 100643 / 100648 · lab `10.200.125.103` · ssh UTC 151015):** `Sending command: true` **PASS**; SIGTERM 124; second ssh TIMEOUT; ping 0/3. **login OPEN**.

GOP dash isolate stays. Dual DoD **A/B OPEN**. Skip `nc` (hog `:22`).

| Hold | Expect after flash (184 untried) |
|------|--------|
| title | `STATUS (static) v0.1.184` |
| 1 | `M0 OK dash SKIP isolate` |
| 2 | `TE MODE=NONE TES=0 TT=ML SLPT=1 RDY BUS3 ID16 TE_DISARM` |
| 3 | `UDX xhci PASS rs=0 IMAN=1 IRQ=PASS CCS=1` (Dual DoD A **OPEN**) |
| 4 | `UDX inj=47 tx=2 lnk=1` |
| 5 | `UDX TE_DISARM FOVW OWN=16 ROK=0 FOVW=1 C=1` |
| 6 | `UDX MAC_RCLM RDS=1 TE-RE=1` |
| 7 | `IP 10.200.125.50 :22` |
| 8 | `DoD A=OPEN B=OPEN` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS=1). Dual DoD B **OPEN** for **interactive login**. **0.2.0** reserved.

**Pack:** `make hwtest-img` → `build/greenjade-hwtest.img` (ESP GPT p1 @ 1 MiB extract MATCH vs `build/`).  
KERNEL `9241ec46385ebf0c731bec736a4e163376dbc8bc2df9176d109294991392096c`  
sshd `254b23617afbd672d96b9473e49940cf5ff465fc3df38794e78a6e9bb98765bc`  
rtl `b4ac65aad72b42a344ab39f7a76bc961b7533127d2649003dad83c0ef5a7b9bc`  
xhci `7d22d214788b1bd3f13f63d182c3f51b9c5556fbf4f0d400ac61c75edd4760f0`  
sh `11e79a696d0d74598263bc4b64c7ad6a0f3f4d4486c6c386f80768beb96f210b`  
img `69f47a511ca459d035c74ea35563a7c0489d1c4e43eaf164dc2b8c240c925ae4`.

**Flash (destroys the stick):** `sudo ./scripts/install-hwtest-usb.sh /dev/sdX`  
**DUT:** G752VT · Secure Boot **off** · UEFI USB · lab **10.200.125.50**.

| Check | What to look for | Close? |
|-------|------------------|--------|
| Flash identity | GOP **STATUS (static) v0.1.184** | Confirm cut |
| Isolate | hold1 **`M0 OK dash SKIP isolate`** · no `USER KILL` / `FAULT PINNED` | Wiring. Do **not** un-isolate |
| Lab IP | hold7 **`IP 10.200.125.50 :22`** | Wiring |
| xhci **A** | hold3 **`UDX xhci PASS rs=0 … ccs=1`**; **RS off** | Dual DoD A **OPEN** |
| L3 | `ping` / `arping 10.200.125.50` | Want **PASS** before and after two `ssh`. **login OPEN** |
| Banner / PK_OK / SUCCESS / `Sending command` | as on **0.1.183** | Proven-class. **login OPEN** |
| First `ssh … true` | **exit 0** | **Untried** this stamp. **login OPEN** |
| Second `ssh … true` | still exit 0 | **Untried** this stamp. **login OPEN** |
| Interactive `ssh` | MOTD; no dash `$` | **Not** this cut. **login OPEN** |
| Shell / dash | real `/bin/sh` | **Not** this cut. **login OPEN** |

**Not claimed:** interactive dash, interactive SSH login, Dual DoD A/B close, bar3, **0.2.0**. Soft≠product. **G-AC-1.**

```sh
make hwtest-img
ls -lh build/greenjade-hwtest.img
./scripts/gj-image-version.sh --report
sudo ./scripts/install-hwtest-usb.sh /dev/sdX
```

Host (skip `nc`):
```sh
ping -c 5 10.200.125.50
ssh -o BatchMode=yes -o ConnectTimeout=10 jay@10.200.125.50 true; echo exit:$?
ssh -o BatchMode=yes -o ConnectTimeout=10 jay@10.200.125.50 true; echo exit:$?
ping -c 3 10.200.125.50
```

---

## Prior cut — **v0.1.183** (do not flash) · OPEN_CONFIRM TX drain after 182 miss CLOSE

**0.1.183 host (glass 100643 / 100648 · lab `10.200.125.103` · ssh UTC 151015):** title **v0.1.183**; isolate; xhci `PASS rs=0`. Ping before **5/5**. First `ssh … true`: SUCCESS **PASS**; **`Sending command: true` PASS**; SIGTERM 124. Second ssh connect TIMEOUT 255. Ping after **0/3**. **login OPEN**.

**Pack (do not flash):** KERNEL `f24d04d39ed189ee648d3376216f7beb2969981d0bcc1eee0ba7111f92c15d9a`  
sshd `c1d538b6429bae1423290500b8c478b14d1d43ffcf19b0cb37923a52f81e832e`  
rtl `b4ac65aad72b42a344ab39f7a76bc961b7533127d2649003dad83c0ef5a7b9bc`  
xhci `7d22d214788b1bd3f13f63d182c3f51b9c5556fbf4f0d400ac61c75edd4760f0`  
sh `11e79a696d0d74598263bc4b64c7ad6a0f3f4d4486c6c386f80768beb96f210b`  
img `9b336e89c14c1898faedd04894e04ae4a4f48c6ea01f69e867dda76b3a10c0f8`.

---

## Prior cut — **v0.1.182** (do not flash) · OPEN_CONFIRM TX retry after 181 miss

**0.1.182 host (glass 090849 / 090856 / 092206 · lab `10.200.125.103` · ssh UTC 141559):** title **v0.1.182**; isolate; xhci `PASS rs=0`. Ping before **5/5**. First and second `ssh … true`: SUCCESS **PASS**; `new session`; **no** `Sending command`; 124. Serial: **CHANNEL_OPEN session PASS** → **CHANNEL miss CLOSE**. Ping after **1/3**. **login OPEN**.

**Pack (do not flash):** KERNEL `bc4a4a5a69a6e972ffff18cd592688a53141ff29f49d7f748dae7eb2ae4f7434`  
sshd `ca9d8ad79f4d6981864f2b460b89a608c5db44c90463813823ee10b5f968d54a`  
rtl `b4ac65aad72b42a344ab39f7a76bc961b7533127d2649003dad83c0ef5a7b9bc`  
xhci `7d22d214788b1bd3f13f63d182c3f51b9c5556fbf4f0d400ac61c75edd4760f0`  
sh `11e79a696d0d74598263bc4b64c7ad6a0f3f4d4486c6c386f80768beb96f210b`  
img `68223e54af12d741089b00458142b67a7d4eaff6195b75a1adb8f48b3b7cd91d`.

---

## Prior cut — **v0.1.181** (do not flash) · OPEN_CONFIRM wait after 180 flake

**0.1.181 host (glass 161810 / 161815 · lab `10.200.125.103` · ssh UTC 212009):** title **v0.1.181**; isolate; xhci `PASS rs=0 iman=1 irq=PASS ccs=1`; hold4 `inj=675 tx=0 lnk=1`; hold5 `own=16 rok=0 fovw=1`; hold7 `IP 10.200.125.50 :22`; hold8 `DoD A=OPEN B=OPEN`. Ping before: 4/5 (20% loss; one 372 ms). arping 4 replies MAC `2C:56:DC:0B:6A:13`. First `ssh … true` (`timeout` 45): SUCCESS **PASS**; channel `new session`; **no** `Sending command: true`; SIGTERM 124. Second `ssh … true`: banner + NEWKEYS + ACCEPT + continue-list + offering key; **no** PK_OK; 124. Ping after: **3/3** (slow 555–1050 ms). **This cut's ask FAIL this boot.** **login OPEN**. Dual DoD **A/B OPEN**.

**Pack (do not flash):** KERNEL `08e89f70eabb0877b09c23838ad4924a42f47e8bb6093deb642acdfe6519aa31`  
sshd `6150449bdfd2f9a37c993f7010804496890599a88a580bcc73f94b796d526d12`  
rtl `b4ac65aad72b42a344ab39f7a76bc961b7533127d2649003dad83c0ef5a7b9bc`  
xhci `7d22d214788b1bd3f13f63d182c3f51b9c5556fbf4f0d400ac61c75edd4760f0`  
sh `11e79a696d0d74598263bc4b64c7ad6a0f3f4d4486c6c386f80768beb96f210b`  
img `8a284b44179e4f2284db83344a9ab837d76eec44e4ee08eca6db5aaa4eddae1f`.

---

## Prior cut — **v0.1.180** (do not flash) · exec stub flush after SUCCESS

**0.1.180 re-test (glass 143315 / 143319 · lab `10.200.125.103`):** title **v0.1.180**; isolate; xhci `PASS rs=0 iman=1 irq=PASS ccs=1`; hold4 `inj=1279 tx=0 lnk=1`; hold5 `own=16 rok=0 fovw=1`; hold7 `IP 10.200.125.50 :22`; hold8 `DoD A=OPEN B=OPEN`. Ping 5/5 (~4 ms, last 578 ms). arping 2/4 MAC `2C:56:DC:0B:6A:13`. First `ssh … true` (`timeout` 45): SUCCESS **PASS**; **no** `Sending command: true`; SIGTERM 124. Second `ssh … true`: SUCCESS **PASS** + `Sending command: true` then SIGTERM 124 (no `exit-status`). Ping after: **0/3**. **This cut's ask FAIL this boot.** **login OPEN**. Dual DoD **A/B OPEN**.

**0.1.180 earlier probe (glass 130127 / 130131):** same stamp. First `ssh … true` **exit 0** (~18 s) **PASS** that probe. Second `ssh` hung after PK_OK (timeout 124). **login OPEN**.

**Second `ssh` leftover (both probes):** stay-open `return 2` leaves the first fd without TCP CLOSE. **login OPEN**.

**Pack (do not flash):** KERNEL `11a9f32836b21da437c6065297a352ceecd299b8814c60d7790ad82c4a140b1e`  
sshd `ddaa8a2c18554f923ed3c78a66e53d05777c9bf0adb10ebb4715e9c7d6c40502`  
rtl `b4ac65aad72b42a344ab39f7a76bc961b7533127d2649003dad83c0ef5a7b9bc`  
xhci `7d22d214788b1bd3f13f63d182c3f51b9c5556fbf4f0d400ac61c75edd4760f0`  
sh `11e79a696d0d74598263bc4b64c7ad6a0f3f4d4486c6c386f80768beb96f210b`  
img `5aaa62588bb70856151398a2cdcee853fdc33409b048968e3e6fccc97f0d0f05`.

---

## Prior cut — **v0.1.179** (do not flash) · RFC 4254 after SUCCESS

**0.1.179 host:** SUCCESS **PASS**; `Sending command: true` then timeout 124. OPEN_CONFIRM reached client; exec CHANNEL_SUCCESS dropped (TCP CLOSE, no flush). Glass 111905/111910. **login OPEN**.

**Pack (do not flash):** KERNEL `fca03a64cd21fb7c4b31818a0b26fc457d2886e0089b30b7a91548ba8a3ad162`  
sshd `cd1973af32613c0f92dbbbd0d41854ab3ffdff991cff21ae9dcc0ddd1a4342cc`  
rtl `b4ac65aad72b42a344ab39f7a76bc961b7533127d2649003dad83c0ef5a7b9bc`  
xhci `7d22d214788b1bd3f13f63d182c3f51b9c5556fbf4f0d400ac61c75edd4760f0`  
sh `11e79a696d0d74598263bc4b64c7ad6a0f3f4d4486c6c386f80768beb96f210b`  
img `f098c827f7ac3a66c35fff5d023c429d0246204fe427d55aa9c69ead9bd527f7`.

---

## Prior cut — **v0.1.178** (do not flash) · SUCCESS after PK_OK

**0.1.178 host:** `Authenticated … using "publickey"` **PASS**. Hung at session channel. Glass 095502/095511. **login OPEN**.

---

## Prior cut — **v0.1.177** (do not flash) · USERAUTH 128-miss

**0.1.177 host:** `Server accepts key` **PASS**. SUCCESS OPEN. Glass 214007/214016.

---

## Prior cut — **v0.1.176** (do not flash) · USERAUTH miss stay-open

**0.1.176 host:** second banner **PASS**; continue-list **PASS** (second ssh); no PK_OK. Glass 184011/184014.

---

## Prior cut — **v0.1.175** (do not flash) · publickey PK_OK + SUCCESS

**0.1.175 host:** first ssh ACCEPT then hang; second banner TIMEOUT. Glass 171630/171637.

---

## Prior cut — **v0.1.174** (do not flash) · USERAUTH_FAILURE

**0.1.174 host:** `Authentications that can continue: publickey` **PASS**. `Permission denied (publickey)`. Glass 163643/163646.

---

## Prior cut — **v0.1.173** (do not flash) · AEAD packet_length % 8

**0.1.173 host:** `SSH2_MSG_SERVICE_ACCEPT received` **PASS** (first and second `ssh`). No MAC incorrect. Timeout after ACCEPT. Glass 151749/151753.

---

## Prior cut — **v0.1.172** (do not flash) · RFC 4253 K2 expand

**0.1.172 host:** NEWKEYS both ways **PASS** (first and second `ssh`). Then `padding error: need 28 block 8 mod 4` + `MAC incorrect`. No `SERVICE_ACCEPT`. Ping/arping 5/5. Glass 141116/141122.

**This cut:** K2 = HASH(K||H||K1). Dual DoD **A/B OPEN**.

| Hold | Glass |
|------|--------|
| title | `STATUS (static) v0.1.172` |

KERNEL `dfad0c62f3959338ba1b8312eb3caf3c6791eb945dd976ecad9e4f8bfb5b9afd`  
sshd `975f2b11f6be84a9a51998c09ad53c124cf884b2aba3efa50e6a76b880d2866d`.

---

## Prior cut — **v0.1.171** (do not flash) · NEWKEYS seq + ACCEPT hog

**0.1.170 host:** NEWKEYS both ways **PASS**, no `SERVICE_ACCEPT`, no `MAC incorrect`, timeout 124. Second `ssh`/`nc` banner-exchange **TIMEOUT** (listen hog). Ping stayed up.

**This cut:** consume type 30 from `have` (no RX-seq double-count); arm AEAD only after type 21; `recv_pkt` fail-closed on bad length/MAC; type-5 miss returns 2 so park ACCEPT lives. Dual DoD **A/B OPEN**. SERVICE_ACCEPT ≠ login.

| Hold | Glass |
|------|--------|
| title | `STATUS (static) v0.1.171` |
| 1 | `M0 OK dash SKIP isolate` |
| 2 | TE |
| 3 | `UDX xhci …` (scratchpad SKIP or progress; Dual DoD A **OPEN**) |
| 4 | `UDX inj= tx= lnk=` |
| 5 | `UDX … own rok fovw` |
| 6 | `UDX mac_rclm` |
| 7 | `IP 10.200.125.50 :22` |
| 8 | `DoD A=OPEN B=OPEN` |

Soft≠product. Dual DoD A **OPEN** (`need=usbcmd_rs`, never RS=1). Dual DoD B **OPEN** for **interactive login**. Type 31 + good signature ≠ login. **0.2.0** reserved.

**Pack:** `make hwtest-img` → `build/greenjade-hwtest.img` (ESP extract MATCH).  
KERNEL `2e3db0ba0ee3393eb7d46e066bb825ff6db5c3d710515f61fa22cf364f9a3958`  
sshd `d3e060e2fcb5c1a805660c066558d0f82885d8f1c29a4391e58e7998b57c7e54`  
rtl `511e8bfefce67ed699c1d1848f4c8ac6cce2bb3f49c69c04e3a077f925936e66`  
xhci `c5a8d00006921be3fd5bff64c4344d5c3cc9ba18b309c8c1f0039492f650ed92`  
sh `11e79a696d0d74598263bc4b64c7ad6a0f3f4d4486c6c386f80768beb96f210b`  
img `38c99fc1e2561494967b04f7d5dc2d823a3265bc02c45b64b69b8c7c4ce14a65`.
**Flash (destroys the stick):** `sudo ./scripts/install-hwtest-usb.sh /dev/sdX`  
**DUT:** G752VT · Secure Boot **off** · UEFI USB · lab **10.200.125.50**.

| Check | What to look for | Close? |
|-------|------------------|--------|
| Flash identity | GOP **STATUS (static) v0.1.171** | Confirm cut |
| Isolate | hold1 **`M0 OK dash SKIP isolate`** · no `USER KILL` / `FAULT PINNED` | Wiring |
| Lab IP | hold7 **`IP 10.200.125.50 :22`** (not `0.0.0.0`) | Wiring |
| xhci **A** | hold3 **`UDX xhci PASS rs=0 … ccs=1`** (re-fly); **RS off** | Dual DoD A **OPEN** |
| Live net | hold4 inj/tx climb · `lnk=1` | Soft |
| L3 | `ping` / `arping 10.200.125.50` | **PASS** on **0.1.171** (ping 5/5 @ ~3.5 ms; arping 5/5 MAC `2C:56:DC:0B:6A:13`) |
| Banner | `ssh` → `SSH-2.0-GreenJade_sshd` | **PASS** on **0.1.171** first and second `ssh`. **login OPEN** |
| KEXINIT | `ssh -v` — server type 20 | **PASS** on **0.1.171** |
| ECDH_REPLY | type 31 | **PASS** on **0.1.171** |
| Signature | **no** `incorrect signature`; host key `ssh-ed25519 SHA256:dBeUIEbH…` | **PASS** on **0.1.171**; **login OPEN** |
| NEWKEYS | `SSH2_MSG_NEWKEYS sent` + `received` | **PASS** on **0.1.171** (first and second `ssh`) |
| STATE pane | `M0 OK` **before** `sshd :22` · last `idle` (not `M0 IDLE` after sshd) | Wiring (not in 084406/084415 crop) |
| SERVICE_ACCEPT | `SSH2_MSG_SERVICE_ACCEPT received` · no `MAC incorrect` | **OPEN** on **0.1.171** — no ACCEPT line; no `MAC incorrect`. **login OPEN** |
| Second banner | after first `ssh`, second `ssh` still sees `SSH-2.0-GreenJade_sshd` | **PASS** on **0.1.171** (listen hog **fixed**); **login OPEN** |
| Optional | `Authentications that can continue` is **not** this cut. **Not** login. | Soft |

**Not claimed:** interactive dash, interactive SSH login, Dual DoD A/B close, bar3, **0.2.0**. Soft≠product. **G-AC-1.**

```sh
make hwtest-img
ls -lh build/greenjade-hwtest.img
./scripts/gj-image-version.sh --report
sudo ./scripts/install-hwtest-usb.sh /dev/sdX
```

---

## Prior cut — **v0.1.140** (do not flash) · isolate in KERNEL, GOP flood

**0.1.139 glass:** `#PF I=1` RIP=`0x20000FA0` → kernel `#UD` **HALTED**.

**0.1.140 glass + host:** stamp matches; `USER KILL #PF I=1` (pre-isolate pack) then isolate pack still **0.1.140**; kernel stayed up; ping/arping/banner **PASS**. LOG wiped by park-live heartbeats.

---

## Prior cut — **v0.1.139** · dash as `/bin/sh` (do not flash)

**Pack:** `make hwtest-img` → `build/greenjade-hwtest.img`.  
**Flash (destroys the stick):** `sudo ./scripts/install-hwtest-usb.sh /dev/sdX`  
**DUT:** G752VT · Secure Boot **off** · UEFI USB · lab **10.200.125.50**.

| Check | What to look for | Close? |
|-------|------------------|--------|
| Flash identity | GOP **STATUS (static) v0.1.139** · serial `main: image version=0.1.139` | Confirm cut |
| Product `/bin/sh` | serial `shell: live dash /bin/sh` · ESP `rootfs-full/bin/sh` is `dash.elf` | Wiring only |
| execve `/bin/sh` | serial `linux: execve /bin/sh dash embed` if something execs sh | Soft |
| L3 net | `arping` / `ping 10.200.125.50` | Already proven on 0.1.138 |
| sshd | `nc -v -w 3 10.200.125.50 22` → `SSH-2.0-GreenJade_sshd` | Banner proven; **login OPEN** |

**Not claimed:** interactive dash on GOP/serial, Dual DoD A/B close, bar3. Soft≠product. **G-AC-1.** Old smoke shell is `bin/greenjade-shell` only.

```sh
make dash
make hwtest-img
ls -lh build/greenjade-hwtest.img
./scripts/gj-image-version.sh --report
sudo ./scripts/install-hwtest-usb.sh /dev/sdX
```

---

# Hardware test — operator pack (2026-08-01, historical)

**Goal:** boot GreenJade freestanding **and/or** Linux inventory on real DUT; capture evidence; do not over-claim.  
**Product tip:** `makefile_max=26800` (Wave 126). **bar3 remains OPEN** (Steam client / Top-50 still not claimed).  
**G752VT Linux inventory (2026-08-01):** **PASS** on `GJ-LNX-ESP`. Freestanding in-kernel xHCI/rtl = **soft scaffold** (high-water ~stage 15); **product priority = Linux ABI + virtio T0**, not freestanding class-driver thrash. Map: [G752VT_LINUX_HWTEST.md](G752VT_LINUX_HWTEST.md).

## DUT #1 — ASUS ROG G752VT-RH71

| Field | Value |
|-------|--------|
| **Model** | ASUS ROG **G752VT-RH71** (17.3″ gaming laptop, ~2015–2016) |
| **BIOS** | **G752VT.307** (confirmed on DUT run) |
| **CPU** | Intel **Core i7-6700HQ** (Skylake, 4C/8T) — **x86_64** OK |
| **RAM** | **16 GiB** DDR4 (upgradeable to 64 GiB) |
| **GPU** | NVIDIA **GeForce GTX 970M** 3 GiB + Intel HD 530 (Optimus-era) |
| **Display** | 17.3″ FHD — firmware **GOP** only for freestanding console |
| **Storage** | M.2 NVMe + 2.5″ SATA common — HCL **T1 soft probes** only, **not** full product drivers |
| **USB HC** | PCI **`0000:00:14.0`** · **`8086:a12f`** Intel 100 Series USB 3.0 xHCI |
| **USB ports** | **USB 3.0 only** (no pure USB 2.0 jacks) — SuperSpeed path required for stick log |
| **IOMMU** | **Translated** under Linux (VT-d) — freestanding DMA must match |
| **Net** | Realtek/Intel wired + Wi‑Fi — **not** virtio; no LAN product path on first freestanding boot |
| **Audio** | Realtek HDA — freestanding multi-stream smoke ≠ laptop codec product |
| **Firmware** | **UEFI** (Aptio); Secure Boot present — **disable** for GreenJade / Linux sticks |

### USB topology (Linux inventory PASS — 2026-08-01)

| Hub | Layout | Devices of interest |
|-----|--------|---------------------|
| **Bus 1 HS** 16 ports | Internal HS tree | **1-4** webcam · **1-8** ASUS HID · **1-9** Intel BT · **1-10** keyboard |
| **Bus 2 SS** 10 ports | SuperSpeed tree | Stick on **SS port 5**: **`13fe:6400`**, **usb-storage BOT** |

Prefer a physical USB3 jack that enumerates as **SS port 5** for freestanding MSC log media. Full note: [G752VT_LINUX_HWTEST.md](G752VT_LINUX_HWTEST.md).

### Firmware keys (ASUS ROG G752)

| Action | Key (typical) |
|--------|----------------|
| Boot menu (one-shot) | **Esc** (or **F8** on some ROG SKUs) at power-on |
| Setup (BIOS/UEFI) | **F2** at power-on |
| Boot override | Setup → **Boot** → USB / UEFI: USB name |

**Required settings before USB boot:**

1. **Secure Boot → Disabled** (neither GreenJade nor the Alpine inventory image is MS-signed for this path).
2. Prefer **UEFI** boot of the stick (not CSM-only “Legacy USB” unless Multiboot ISO needs it).
3. If present: **Fast Boot → Disabled** (so Esc/F2 work reliably).
4. **Launch CSM** / Legacy: leave **Off** for pure UEFI USB; if freestanding UEFI stalls, try **live ISO** with CSM **Enabled** for Multiboot hybrid.
5. Discrete GPU: leave default; first bring-up only needs **UEFI GOP** (do not expect GTX 970M 3D).

### Freestanding vs Linux (honest)

| Surface | Status on G752VT (2026-08-01) |
|---------|-------------------------------|
| **Linux inventory stick** | **PASS** — probes write report to **`GJ-LNX-ESP`**, machine poweroffs |
| **Freestanding xHCI/net** | **Soft scaffold** (~stage 15 GET_CONFIG; rtl8168 lab) — **not** T1 product bar |
| **Product direction** | **Linux ABI + virtio T0** + later userspace/DDI drivers (no GPL ship) |
| **IOMMU** | Linux: **translated**; product DMA = **window caps** (P-DMA) |
| **UEFI / M0** | Freestanding pack ready; confirm on panel / ESP logs per run |
| **Serial** | **No DB9** on this chassis — use panel bars + remount stick logs |
| **Steam / bar3** | Media **READY** on freestanding stick only — **bar3 OPEN**; Linux inventory **≠** bar3 |

**Hard rule:** Linux `RESULT: PASS` and freestanding soft greps are **not** Steam client, **not** Deck Top 50, **not** full T1 product HCL close.

### Next engineering targets (do not claim done)

1. **Linux ABI Option C** — apps on virtio (sshd/netstackd/shell); cold personality to userspace.  
2. **DDI** — PCI/IRQ/DMA caps for userspace / out-of-tree dual-license drivers.  
3. **G752 inventory** — keep Linux stick as topology oracle (SS port 5, a12f, translated IOMMU).  
4. **bar3** — remains **OPEN** until client + matrix evidence.  
5. Freestanding xHCI/rtl — optional soft only; stop treating panel stages as product DoD.

---

## Two sticks — clear operator paths

**Use separate sticks or re-image between modes.** Labels differ; do not expect `GJ-PERSIST` on the Linux image or `GJ-LNX-ESP` on freestanding.

### Stick A — GreenJade freestanding (`GREENJADE` + `GJ-PERSIST`)

```sh
cd /home/jay/Documents/knano   # or your clone
ls -lh build/greenjade-hwtest.img
lsblk -o NAME,SIZE,TYPE,TRAN,LABEL,MODEL   # pick stick; NOT sda/sdb RAID
# DESTROYS the entire device:
sudo make install-hwtest-usb DEV=/dev/sdX
```

**On DUT:**

1. AC power preferred; insert stick (USB3 jack).  
2. Power on → spam **Esc** → **UEFI: … USB**.  
3. Watch panel: `GJ-EFI` / progress bars; keyboard may be soft-only.  
4. Expect freestanding **stage 11** hang on xHCI control until that target lands — still collect whatever logs exist.

**After run — collect freestanding logs:**

```sh
sudo umount /run/media/$USER/* 2>/dev/null; true
sudo mkdir -p /mnt/gj-esp /mnt/gj-persist
sudo mount -L GREENJADE /mnt/gj-esp    # or /dev/sdX1
cat /mnt/gj-esp/EFI/GREENJADE/BOOT.LOG   # UEFI loader tee (pre-EBS)
cat /mnt/gj-esp/EFI/GREENJADE/KLOG.TXT   # kernel xHCI MSC stick log (if path up)
sudo umount /mnt/gj-esp
sudo mount -L GJ-PERSIST /mnt/gj-persist
ls /mnt/gj-persist/logs /mnt/gj-persist/steam
cat /mnt/gj-persist/steam/STATUS         # READY = media only — bar3 OPEN
sudo umount /mnt/gj-persist
```

Optional lab-host SSH enable (serial bridge host, not GreenJade LAN on this laptop):

```sh
sudo make hwtest-ssh-setup
```

### Stick B — Linux inventory (`GJ-LNX-ESP` + `GJ-LNX-ROOT`)

When freestanding is stuck (stage 11) or you need a fresh PCI/USB map:

```sh
cd /home/jay/Documents/knano
sudo make linux-hwtest-img                 # build/linux-hwtest.img (~2 GiB)
lsblk -o NAME,SIZE,TYPE,TRAN,LABEL,MODEL
sudo make install-linux-hwtest DEV=/dev/sdX
```

**On DUT:**

1. Secure Boot **off** → UEFI boot stick.  
2. Console: `GreenJade Linux HWTEST — starting full loop` (or similar).  
3. Wait until machine **powers off** (leave stick inserted).  

**After poweroff — collect Linux report:**

```sh
sudo mkdir -p /mnt/esp
sudo mount -L GJ-LNX-ESP /mnt/esp
ls /mnt/esp/GJ-HWTEST/reports/
cat /mnt/esp/GJ-HWTEST-RESULT.txt
cat /mnt/esp/GJ-HWTEST/reports/LATEST.txt
# Note: xHCI 8086:a12f, Bus1 HS map, Bus2 SS port 5 stick 13fe:6400 BOT, IOMMU translated
sudo umount /mnt/esp
```

This is **Linux dmesg/lspci/lsusb evidence**, not freestanding product PASS. See `scripts/linux-hwtest/README.md`.

### Fallback — Multiboot live ISO (if freestanding UEFI stalls)

```sh
sudo dd if=build/greenjade-live.iso of=/dev/sdX bs=4M status=progress conv=fsync
# or QEMU check first:
./scripts/run-live-iso.sh
```

---

## What is ready on this lab host

| Artifact | Path | Notes |
|----------|------|--------|
| Product kernel | `build/greenjade.elf` (~8.5 MiB) | Multiboot **smoke PASS** (M0 OK, UD=0, quick-keys) |
| UEFI loader | `build/GreenJade.efi` (~55 KiB) | Loads `KERNEL.ELF`; OVMF may #UD after handoff — real DUT TBD |
| **Freestanding HW USB image** | `build/greenjade-hwtest.img` (**2.0 GiB**) | GPT: **`GREENJADE`** + **`GJ-PERSIST`** (logs/ssh/**steam READY**) |
| **Linux inventory image** | `build/linux-hwtest.img` | GPT: **`GJ-LNX-ESP`** + **`GJ-LNX-ROOT`** — G752VT loop **works** |
| Hybrid live ISO | `build/greenjade-live.iso` (~92 MiB) | Multiboot2 + EFI fallback |
| ESP stage tree | `build/esp/` | `BOOTX64.EFI` + `KERNEL.ELF` + user ELFs |
| SSH keys | `build/hwtest-keys/id_ed25519` | Freestanding GJ-PERSIST / lab host |
| Steam media | `build/steam-stage/steam/STATUS` = **READY** | Media bootstrap only — **≠ client launch** |

**Preflight (this host, 2026-08-01):**

- Multiboot: `timeout 180 scripts/run-qemu.sh build/greenjade.elf` → **gj-quick-keys PASS**.
- Steam: `./scripts/steam-bar3-check.sh` → **READY** (**bar3 still OPEN**).
- Linux hwtest loop: `make linux-hwtest-img` → DUT reports on **`GJ-LNX-ESP`** (**PASS inventory** on G752VT).
- Freestanding on DUT: **stage 11** control after address still the freestanding gap.

**No USB stick is plugged into this lab box by default.** Plug the stick before write; never target RAID `sda`/`sdb`.

---

## Optional serial (rare on this laptop)

G752VT has **no convenient COM**. If you later have USB-TTL on another DUT:

```sh
mkdir -p /tmp/gj-hw-logs
picocom -b 115200 /dev/ttyUSB0 | tee /tmp/gj-hw-logs/serial-$(date -u +%Y%m%dT%H%MZ).txt
./scripts/gj-product-summary.sh /tmp/gj-hw-logs/serial-….txt
./scripts/gj-quick-keys.sh /tmp/gj-hw-logs/serial-….txt
```

### Expect (freestanding greps, when path runs)

- UEFI: `GJ-EFI` then `KERNEL.ELF loaded` / `M0 OK`
- Multiboot ISO: `source=MULTIBOOT2` then `M0 OK`
- Product: `sshd: live spawn PASS`, `scsi_mid: live spawn PASS`, `shell: live spawn PASS` (virtio lab; laptop NIC may miss)
- Soft: `TRAP #UD` count **0** (or note any #UD)
- xHCI: stage markers through address; **stage 11 control** is the known freestanding fail point on this HC

---

## Steam honesty (do not over-claim)

| Media / result | Meaning |
|----------------|---------|
| `steam/STATUS=READY` | Bootstrap tree on freestanding stick |
| Linux inventory **PASS** | Host Linux saw hardware — **≠** freestanding MSC/HID product |
| **bar3 OPEN** | Client not launched; Deck Top 50 still **NOT-TRIED × 50** |
| Product lamps | **0** |

Do **not** mark matrix rows PASS from media READY or Linux inventory alone. See [STEAM_HWTEST.md](STEAM_HWTEST.md), [STEAM_BAR3_STATUS.md](STEAM_BAR3_STATUS.md).

## Success criteria

**Minimum — freestanding “DUT boot attempted”:**

- [ ] Stick boots firmware on **G752VT** (UEFI USB or Multiboot hybrid)
- [ ] Evidence of loader/kernel progress (panel STATUS capture and/or ESP `BOOT.LOG` / `KLOG.TXT`)
- [ ] Note hang stage if any (**stage 11** expected until `a12f` control lands)
- [ ] Record: model **G752VT**, BIOS **G752VT.307** (or current F2 → Main), RAM, boot path, USB port used

**Minimum — Linux inventory (already achieved 2026-08-01; re-run after HW changes):**

- [ ] `linux-hwtest-img` written; DUT poweroffs after loop
- [ ] `GJ-LNX-ESP` has `GJ-HWTEST-RESULT.txt` + `reports/LATEST.txt`
- [ ] Report still shows **`8086:a12f`**, SS stick port, IOMMU translated (or document deltas)

Stretch (product still open):

- [ ] Freestanding past stage 11 control on **`a12f`**
- [ ] Soft greps NVMe / AHCI / USB HC (≠ product storage)
- [ ] BOT MSC stick log under freestanding
- [ ] Steam tree on GJ-PERSIST (media only — **not** bar3)

## Rebuild commands

```sh
make greenjade.efi
make build/greenjade.elf
make userland
make steam-stage          # STATUS=READY if build/steam-tree present
make hwtest-img           # → build/greenjade-hwtest.img
make live-iso             # → build/greenjade-live.iso
sudo make linux-hwtest-img
./scripts/steam-bar3-check.sh
timeout 180 scripts/run-qemu.sh build/greenjade.elf
```

## Honesty / open bars

- Soft continuum high-water **makefile_max=26800** ≠ runtime product complete  
- Soft deepen **retgradientangle** / **retblendangle** ≠ bar3  
- Linux inventory PASS ≠ freestanding xHCI product  
- Real-DUT freestanding targets: **SS control a12f**, **IOMMU**, **port priority**  
- **bar3 OPEN** — Steam client / Top-50 still not claimed  
- Priorities: Security → Performance → Portability → Readability  

## Related docs

- [HCL.md](HCL.md) — tiers + install checklist + G752VT map summary  
- [G752VT_LINUX_HWTEST.md](G752VT_LINUX_HWTEST.md) — USB/xHCI map · freestanding vs Linux · dual sticks  
- [STEAM_HWTEST.md](STEAM_HWTEST.md) — Steam option 2/3 media  
- [STEAM_BAR3_STATUS.md](STEAM_BAR3_STATUS.md) — bar3 ceiling  
