# GreenJade — agent rules

Freestanding dual **MIT OR Apache-2.0** microkernel + Linux-shaped userspace.
**No GPL in the product core.** Style: [STYLE.md](STYLE.md) (pure C11, Hungarian, SPDX).
Process: [docs/ASSURANCE_LITE.md](docs/ASSURANCE_LITE.md).

Grok harness for this repo lives under [`.grok/`](.grok/). Read this file before
spawning children. Subagents inherit a compacted copy — keep the law here, not
in chat.

## Product law (do not re-litigate)

| Rule | Meaning |
|------|---------|
| **G-AC-1** | No Linux `.ko` runs **in the kernel** as product. |
| **Product drivers** | Linux-shaped **userspace** over hot+cold ABI / doors / **DDI·UDX**. The laptop NIC thread and `xhci_udx` run on a user core. They are not pinned to the kernel core. |
| **Soft≠product** | Soft lamps, catalogs, ksym, L1 `assurance-check` **PASS** ≠ product close. |
| **Freestanding class** | `GJ_RTL8168_PROBE=0`. `GJ_XHCI_MSC_PROBE=1` links `abandoned/kernel/drv/xhci_msc.c` for the named GJ-PERSIST/logs write. Not Dual DoD A. A log file is not close. |
| **T0 net** | **virtio-net** on QEMU. Laptop wire is the userspace NIC ELF `build/user/drivers/r8169_udx`, loaded by the UEFI stub from the ESP (`EFI/GREENJADE/drivers/r8169_udx`) and spawned under catalog tag `rtl8168_udx` (operator decision 2026-12-21: `greenjade.elf` stays GPL-free). `GJ_R8169_EMBED=1` is the bring-up override that incbins it. OVMF load is proven; the G752 load is not yet flown. The in-tree `user/drivers/rtl8168_udx` ChipCmd hop is retired. Kernel TCP (`net_tcp`) is the current Dual DoD B stack. |
| **CPU floor** | At least two physical cores: two single-core packages, or one package with two cores. One core with SMT on does not count (cross-hyperthread side channel; security rank 1). SMT siblings stay both kernel or both user. Kernel and user do not share a core. That floor leaves same-core TONTOU open (USENIX Security 2026 interrupt injection): a predictor barrier, when added, runs with the first dependent branch and with interrupts masked. Not a stamp. See [docs/GREENJADE_KERNEL_SPEC.md](docs/GREENJADE_KERNEL_SPEC.md) §5.4. A boot that cannot prove two physical cores prints `smp: floor reject` and halts. Lab VFIO is `-smp sockets=1,cores=2,threads=1`. QEMU `-smp cores=1,threads=2` is the halt. |
| **Dual DoD A** | USB via `xhci_udx`. **OPEN** until host USB path. Scratchpad ≠ close. Operator named **GJ-PERSIST/logs** (2026-12-03): `USBCMD.RS=1` is allowed for that write. A log file on the stick is not Dual DoD A close. |
| **Dual DoD B** | NIC + stack + sshd. **OPEN** until host **interactive SSH login**. Banner / ARP / ping / PK_OK / SUCCESS are proven-class, not close. |
| **0.2.0** | Reserved. Do not ship. Operator close (2026-09-09): **Linux-ABI net** + **SSH shell login** + **file transfer** + **USB drive write**. Not live dash, GPU, Steam, or bar3. |
| **Fly stamp** | `GJ_IMAGE_VERSION` in `kernel/include/gj/config.h`. Do **not invent the next N**. Bump only on a real flashable cut the operator asked for. Bump ⇒ FLYLOG entry (`--prestamp` heading if the early hook is live) BEFORE `make hwtest-img`; packer is sole FLYLOG writer; one commit `fly <stamp>: ...` after the honesty audit. |
| **Vendor source** | Non-dual licenses live **only** under `third_party/<license>/`. Do not mix into `kernel/`, `user/`, `scripts/`, or `abandoned/`. Table: [PROVENANCE.md](third_party/PROVENANCE.md). Gate: `make license`. |

**Never claim:** Dual DoD A/B close, bar3 / Deck Top 50, Steam client, live dash, interactive SSH login — unless the operator has host evidence on **that** stamp.

## Product path (do not invert)

Goal: a **pure C11 microkernel TCB** that hosts **Linux-shaped apps and drivers in userspace** (hot+cold ABI / doors / DDI·UDX), then Steam/Proton. Not a Linux kernel. Not in-kernel class drivers. Not GPL. Not `.ko` in the TCB. Design order: [docs/DESIGN_SPEC_COMPLETE.md](docs/DESIGN_SPEC_COMPLETE.md) §12–13.

| Rung | Close | Not close |
|------|-------|-----------|
| **0 TCB** | Caps, AS, threads, doors, syscall entry. No class driver, no `.ko` | L1 PASS, SKIP lamps |
| **1 Linux ABI** | Userspace personality owns cold NRs; **real** Linux apps (BSD OpenSSH, dash, later Steam) can `socket`/`poll`/`fork`/`exec`/`pty` | NR-table counts, dispatch-soft catalogs, re-linking `abandoned/user/sshd` |
| **2 UDX datapath** | Laptop NIC via userspace `r8169_udx` (spawn tag `rtl8168_udx`; loaded from the ESP at runtime) and USB via `xhci_udx` | inject, bind lamps, TE\|RE as Dual DoD close |
| **3 Dual DoD B** | Host **interactive SSH login** on **10.200.125.50** via a **Linux-ABI sshd** (OpenSSH-portable BSD, or Dropbear MIT) | banner / PK_OK / SUCCESS / `true` / remote echo / scripted stdin / `Permission denied (publickey)`; RFC 4254 in abandoned `sshd_gj` |
| **4 Dual DoD A** | Host USB path (`xhci_udx`). RS may be set to write `GJ-PERSIST/logs` | scratchpad; a log file ≠ close |
| **5 Live dash** | Interactive `/bin/sh` (own plan; isolate today) | isolate SKIP |
| **6 GPU/input** | Userspace present + input; ICD **not** in kernel `C_SRCS` | vk kernel smoke |
| **7 Steam client** | Client process on GJ | media READY |
| **8 Proton / Top 50** | Matrix from **real** launches | continuum / wave deepen |

**Product SSH** is **OpenSSH-portable 10.5p1** + **OpenSSL 3.5.7 LTS libcrypto** (Apache-2.0) on the Linux ABI. `sshd_gj` is **abandoned** (`abandoned/user/sshd/`, not linked). Do not ship `--without-openssl` (upstream **EXPERIMENTAL**; security first). OpenSSH is **BSD**. OpenSSL **3.x** is Apache-2.0. OpenSSL 1.1.1 is not this tree.

**Next object-code (from [docs/FLYLOG.md](docs/FLYLOG.md) current stamp):**
keep listen / accept / USER fork if those keys are present. The 2026-08-22
QEMU51 inherit wall and `sshd-session` exec are historical: later stamps
already ran `sshd-session`, `sshd-auth`, and `/bin/sh`, and sequential
remote commands printed. Dual DoD **B** still needs host **interactive SSH
login** (PTY). Current stamp **0.1.802** hardware: ping came up, the hwtest
key was refused, no banner was read, then ping dropped. **0.1.801** ran one
remote `echo` and is not close. Playbook: [docs/OVERNIGHT.md](docs/OVERNIGHT.md).
No stamp invent. No GOP un-isolate. `USBCMD.RS=1` is allowed only to write
`GJ-PERSIST/logs`. Do not re-link `abandoned/user/sshd`.

**Stop (off-path unless the operator names it this turn):** exclusive soft deepen · continuum `makefile_max` / `graph_batch*` as work · leftover flybar docs as primary · re-link `abandoned/` · in-kernel class drivers · treating `.ko` as product · agent harvest without a named Dual DoD or workflow · **rewriting SSH in-tree instead of the Linux ABI** · a second file server, socket server, or process manager · adopting a model plan as the design · STOP-loop / path-lock farms · stacking virtio+ppoll+inherit in one ELF after an identical hang.

Do not climb rungs 6–8 while Dual DoD **B** is OPEN.

## Vendor license (hard)

Canonical: [third_party/PROVENANCE.md](third_party/PROVENANCE.md). Persona: `vendor-license`.

| Rule | Meaning |
|------|---------|
| **Folder** | Non-dual source **only** under `third_party/<license>/`. |
| **Trees** | `apache-2.0/openssl` · `bsd/{dash,openssh,tcsh,openbsd-ktrace,openbsd-ls,openbsd-less}` · `licenseref-zsh/zsh` · `public-domain/ed25519` |
| **Dual trees** | `kernel/` `user/` `scripts/` `abandoned/` `.grok/` — SPDX **MIT OR Apache-2.0** only |
| **Glue** | `user/openssh/` `user/dash/` `user/ls/` `user/less/` `scripts/openssl-gj-perl/` are **GJ dual**, not vendor |
| **Import** | No GPL / LGPL / AGPL / CDDL. Each vendor tree needs `NOTICE` + upstream license file |
| **Pack** | `scripts/stage-rootfs.sh` copies `/usr/share/licenses/{greenjade,dash,openssh,openssl,less}/` |
| **Gate** | `make license` (`check-license.sh` + `check-third-party-license.sh`) |
| **Leak** | **FAIL** if `ed25519.c` or vendor `COPYING`/`LICENCE` appears under dual trees |

New vendor import: put it in the matching license folder, add a `NOTICE` + PROVENANCE row, keep omitted GPL paths absent. Do not rewrite SSH in-tree to dodge this.

## Lab DUT

ASUS ROG **G752VT** · NIC `10ec:8168` · xHCI `8086:a12f` · lab **10.200.125.50** · `:22`.
Panel title after flash: `STATUS (static) v${GJ_IMAGE_VERSION}`.

## Build (what you fly)

```sh
make                      # build/greenjade.elf
make assurance-check      # L1 only — not Dual DoD close
make drivers-udx dash
make hwtest-img           # build/greenjade-hwtest.img
./scripts/gj-image-version.sh --report
make flylog-check           # heading for every stamp 0.1.482..current; four keys and no stub words on the current entry only
./scripts/gj-flylog.sh --score "..." --status "..."   # record this stamp (PACKING pre-build, --revise after prove)
```

**Pack proof is extracted media, not `build/esp`.** Mount or `mcopy` from
`build/greenjade-hwtest.img` ESP (GPT p1, byte offset 1 MiB) and SHA-256
`KERNEL.ELF` / `drivers/xhci_udx` / `rootfs-full/bin/sh` against `build/`,
the userspace archive `gjblobs.img` against `build/gjblobs.img`, and the ESP
NIC module `drivers/r8169_udx` against `build/user/drivers/r8169_udx`.
`greenjade.elf` carries no userspace ELF (`GJ_EMBED_USERSPACE=0`); a boot
loader that passes no `gjblobs` module has no sshd or shell. If the ESP also carries
`drivers/rtl8168_udx`, hash that file and name which binary it is. A stale `build/esp` is not evidence.
Fly proof additionally = the `docs/FLYLOG.md` entry + evidence under
`media/fly/<stamp>/`; photos left only in `~/Pictures` are not evidence, and
`media/fly/` is never pr material.

## Forbidden without an explicit operator sentence this turn

- `dd` to `/dev/sd*`, `/dev/nvme*`, `/dev/mmcblk*`
- `scripts/install-hwtest-usb.sh`, `scripts/install-usb.sh`, `make install-hwtest-usb`, `make install-usb`, `make install-linux-hwtest`
- `scripts/embed-linux-fw.sh` / `embed-linux-mod.sh` (rewrites abandoned kernel embeds)
- Inventing a fly stamp, closing Dual DoD from lamps, densifying kprintf/STATUS/GOP “residuals”
- Exclusive soft deepen, continuum `makefile_max` / `graph_batch*` as work, leftover flybar docs as primary
- Parallel writers on the same file (`kernel/main.c`, `rtl8168_udx.c`, …)
- Overnight STOP-loop / path-lock farms; more than one durable coordinator
- Another `0.1.N` after **VFIO hang cap 2** (`own=` + `rok=0`, serial frozen, no host ping) unless the operator named a new hole
- Dropping vendor (BSD/ISC/Apache/Public Domain/zsh) sources into `kernel/`, `user/`, `scripts/`, or `abandoned/`
- Importing GPL / LGPL / AGPL / CDDL into the product core or `third_party/`

Flash is a **human** step: `sudo ./scripts/install-hwtest-usb.sh /dev/sdX` in a
real shell (the flash-deny hook blocks it from Grok). Override only if the
**parent** process has `GJ_FLASH_ALLOW=1` in its environment.

## Agent controls

| Kind | Name | Role |
|------|------|------|
| Agent | `honesty-auditor` | Read-only verdicts. Soft≠product, G-AC-1, Dual DoD wording, stamp match, vendor-license folder law. A model plan is not a design. |
| Agent | `overnight-writer` | One named product file. Smallest diff that keeps listen / accept / USER fork when those keys are present. Does not edit the stamp, FLYLOG, or OpenSSH. |
| Agent | `hwtest-packer` | May run `make`. Must not flash. Must not edit product sources unless the task named the file. |
| Agent | `hw-vm` | Laptop VFIO QEMU. Stop with monitor **`quit`**, never kill the qemu pid / `pkill -f`. Must not flash or netplan apply. Must not set `USBCMD.RS=1` during a VFIO session. Persist log writes are bare-metal work, not this agent. |
| Agent | `pr-writer` | Patreon + X **only on major milestones**. Stills from `media/` (logo/mascot) or `image_edit` thereof. Never publish. |
| Persona | `fail-closed` | No claim without extracted-object or host-probe evidence. A remote echo, a scripted prompt, and a publickey refusal are not interactive login. |
| Persona | `vendor-license` | Non-dual source only under `third_party/<license>/`. `make license` is the gate. |
| Persona | `no-densify` | No extra lamps, bind dumps, or residual comments unless the task named them. |
| Persona | `overnight` | One hole, one writer file, identical-hang cap 2. The hole is the newest FLYLOG / serial fact. Dual DoD B close is interactive login, so PTY is on-path when that is the named hole. |
| Persona | `m0-ok` | Lab-diary public voice: stamp, evidence, still OPEN. |

If two agents can touch the same path, one of them is wrong. Shard by directory.

### Swarm and fly (hard)

“As many agents as you can” still shards by path. It is not a named workflow
and it does not replace `/workflow overnight-sshd` or `/workflow hw-vm`.
One durable coordinator. No second STOP-loop.

| Rule | Meaning |
|------|---------|
| **Parent owns the stamp** | Children do not edit `GJ_IMAGE_VERSION`. Parent bumps only when the operator asked **this turn**, after writers finish, then one VFIO score. |
| **File allow-list** | Each writer prompt names the only paths it may edit. Anything else is out of shard — report it, do not patch it. |
| **Linux ELF ≠ embed** | `linux/*.h` is compile-time. `module_init` is not a loader. The NIC slot is still tagged `rtl8168_udx`, and runs `r8169_udx` from the ESP (or `kernel/proc/rtl8168_udx_embed.S` with `GJ_R8169_EMBED=1`). That is a userspace ELF, not `insmod` and not an in-kernel `.ko`. Do not say a Linux `.ko` loaded. |
| **Load ≠ wire** | `udx: live elf` + `freestanding main` means the ELF ran. GARP enqueue/pull, `linkok=1`, ARP announce PASS are not host ping and not Dual DoD B. |
| **VFIO hang cap 2** | Two consecutive VFIO boots, same last class (`own=` + `rok=0`, serial frozen, host neigh incomplete or ping loss) → **stop writers** on ChipCmd, FOVW, TNPDS, Own, and VT-d TES. Do not bump another `0.1.N` for that class. Keep `x-no-mmap=on`. |

### Major milestones (`pr-writer` / `/pr-post` only)

Spawn `pr-writer` **only** when one of these is newly proven (glass + host on that stamp), or the operator names it as the milestone this turn:

| Milestone | Proven when |
|-----------|-------------|
| **M0 OK** | Already shipped (do not re-post unless asked) |
| **Laptop L3** | Host ARP **and** ping on lab **10.200.125.50** (already proven; do not re-post unless asked) |
| **Dual DoD B** | Host **interactive SSH login** (banner / `nc` Connected ≠ this) |
| **Dual DoD A** | Host USB path on `xhci_udx` (scratchpad / RS-off ≠ this) |
| **Live dash** | Interactive `/bin/sh` on the DUT (isolate SKIP ≠ this) |
| **0.2.0** | Host on that stamp: Linux-ABI net + **interactive SSH login** + **file transfer** (sftp/scp get/put, not only `Connected to`) + **USB drive write** on `xhci_udx`. RS-off / scratchpad / `true` / REALPATH hang ≠ this |

**Not a milestone:** any `0.1.N` fly, GOP/STATUS cleanup, hold7 flash, Own-all reclaim, spad clamp, isolate, pack-only, glass without a row above. Refuse those. The operator may override with the sentence **treat this as a major milestone**.

## Workflows (named pipelines — prefer these over ad-hoc swarms)

| Command | What it does |
|---------|----------------|
| `/workflow hwtest-pack` | Inventory → build → extract-hash prove → honesty. Completes a report. Does not flash unless `ask_flash` + human resume. |
| `/workflow check-work-gj {"target":"HEAD"}` | Disjoint read-only review + adversarial verify. |
| `/workflow glass-triage {"stamp":"0.1.184"}` | Score glass/holds/host probes vs a stamp. No writers. |
| `/workflow overnight-sshd {"hole":"…"}` | **One Dual DoD B cycle:** path-lock vs listen/accept/fork when present, optional one writer file, score, 12-line report. Caps identical hangs. Does not flash. |
| `/workflow license-gj` | Vendor-license law: leaks outside `third_party/<license>/`, omitted GPL paths, `make license`. Read-only + gate. |
| `/workflow hw-vm {"stamp":"0.1.263"}` | Laptop VFIO QEMU: inventory + serial score. Default **does not** stop the VM. `deploy=true` → ELF match, **monitor `quit`**, scp, relaunch. Never kill pid. Does not flash. |

Watch runs in `/workflows`. Overnight “work toward goals” is **not** a substitute
for a named workflow and a budget.

## Overnight (hard)

Playbook: [docs/OVERNIGHT.md](docs/OVERNIGHT.md). Persona: `overnight`.

| Rule | Meaning |
|------|---------|
| **Named workflow** | Use `/workflow overnight-sshd`. Do not farm STOP / path-lock `/loop`s. |
| **One hole** | One sentence. Newest FLYLOG entry and newest log name it. On stamp **0.1.802** that is: hardware ping up, hwtest key refused, no banner, then ping down. PTY / interactive login is on-path for Dual DoD B close. Not vfork, not listen-not-working, not `0x1000000`. |
| **One writer** | At most one product file per cycle. Smallest diff. Two agents on one path ⇒ one is wrong. |
| **Baseline gate** | Keep listen, accept, and USER fork when those keys are present. Losing them is a **regress** — revert that ELF; do not stack another cut. |
| **Historical inherit** | The 2026-08-22 inherit wall and `sshd-session` exec are not the current hole. Later FLYLOG stamps already passed those. Do not edit OpenSSH. USB stage 15 is a separate hole. |
| **Hang cap 2** | Two consecutive boots, same hang line, no progress after listen → **stop writers**. VFIO wire class is the same cap: `own=` + `rok=0`, serial frozen, no host ping — see **Swarm and fly**. Hardware ping-then-drop is scored from FLYLOG, not from the August QEMU51 log. |
| **One scheduler** | At most one durable coordinator. Prompt must name the **live** hole. STOP at the operator Chicago deadline. |
| **DUT** | Do not relink `build/openssh-dut` unless the operator named it. Entry **0x4000000**. |
| **Scoreboard** | End the cycle in 12 lines. Dual DoD B stays OPEN. The score line lands in `docs/FLYLOG.md` via the packer writer (`./scripts/gj-flylog.sh`); the persona writes no files. |

## Plan vs pack

Use **`/plan`** for Dual DoD A RS-on, live dash, or **Linux ABI enough to run OpenSSH-portable / Dropbear** (do not re-link abandoned `sshd_gj`).
Do **not** plan a stamp bump. Use **`/goal`** for “interactive SSH login on
10.200.125.50” only after a **Linux-ABI OpenSSH** can session — banner / PK_OK /
SUCCESS / a remote `echo` are not completion evidence. Interactive login is a
PTY session.
