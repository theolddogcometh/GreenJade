# Overnight OpenSSH — Dual DoD B

> Durable overnight law is AGENTS.md §Overnight (hard); the log of cycles
> is docs/FLYLOG.md. This file keeps cycle notes only.

Law: [AGENTS.md](../AGENTS.md). Stamp `GJ_IMAGE_VERSION`. Dual DoD **B OPEN** until host
**interactive SSH login** on **10.200.125.50**. Banner / `nc` Connected / PK_OK /
SUCCESS / QEMU `SSH-2.0` / a remote `echo` ≠ close. Interactive login is a PTY
session. No flash. No DUT relink unless named. No stamp invent.

Prefer **`/workflow overnight-sshd`** over ad-hoc STOP-loop swarms.

## Current hole (from FLYLOG, not 2026-08-22)

Read the newest [FLYLOG.md](FLYLOG.md) entry for `GJ_IMAGE_VERSION` before
naming a hole.

**0.1.802** (current stamp, hardware): two USB boots. Ping came up, the hwtest
key was refused, no server banner was read, then ping dropped and the neighbor
went FAILED. Stick logs stayed pack placeholders. Interactive login was not
completed.

**0.1.801** (hardware): one remote `ssh … echo GJ_HW_NOW` exited 0, then ping
dropped. That command is proven-class, not Dual DoD B close.

Later VFIO stamps already passed listen, accept, fork, `sshd-session`,
`sshd-auth`, and `/bin/sh`. Sequential remote commands printed on several
stamps. Concurrent sessions and PTY login still failed. Do not restate the
2026-08-22 inherit wall as the current hole.

## Baseline (do not lose)

DUT `build/openssh-dut/sshd` entry **0x4000000**. Do not relink unless the
operator named it.

The default kernel carries no userspace ELF. A boot loader that does not pass
the `gjblobs` module (`build/gjblobs.img`) has no sshd or shell. The laptop NIC
ELF is `drivers/r8169_udx` on the ESP. `GJ_EMBED_USERSPACE=1` and
`GJ_R8169_EMBED=1` restore the old embeds for bring-up only.

When a boot reaches listen, keep these keys if they are present:

| Key | Meaning |
|-----|---------|
| `sshd: live OpenSSH` `entry=0x4000000` | Product SSH, not `sshd_gj`, not `0x1000000` |
| `Server listening on 0.0.0.0 port 22.` | Listen works |
| accept (`sys nr=43` `ret=`) | Accept works |
| `process: linux_fork user child` | USER child after accept |

The 2026-08-22 QEMU51 log (`/tmp/gj-overnight-sshd51.log`) is historical.
Losing listen / accept / USER fork on a boot that previously had them is a
regress.

A remote echo, a scripted stdin prompt, and `Permission denied (publickey)` are
not interactive login. The publickey refusal means banner and key exchange
finished. USB `GET_CONFIG` stage 15 and the stick-log write are separate holes.

Do not edit `third_party/bsd/openssh`. Do not add a file server, a socket
server, or a process manager. A model plan is not this design.

## One cycle

1. **One named hole** (one sentence) from the newest FLYLOG / serial fact.
   Dual DoD B close needs interactive login, so PTY is a valid hole when the
   log names it. Not vfork, not listen-not-working, not `0x1000000`.
2. **One writer file.** The smallest diff that keeps listen / accept / USER
   fork when those keys are present. Parallel writers on the same path are
   forbidden.
3. **One QEMU or hardware score id.** Hash `build/greenjade.elf` before the boot.
4. Score vs the baseline keys. **Regress** = baseline had accept/fork and this
   boot does not.
5. **Identical-hang cap = 2.** Two consecutive boots with the same last
   greppable line and no progress → **stop writers**. Revert to the baseline
   ELF. Do not stack another cut.
6. Honesty (read-only) + at most one explore on the named hole. No STOP-loop farm.
7. End the cycle with a 12-line scoreboard. Dual DoD B OPEN.

## Coordinator

At most **one** durable schedule. Its prompt must name the **live** hole and the
baseline log. Update the prompt when the hole changes. STOP at the operator
deadline (`TZ=America/Chicago`). Do not spawn sibling STOP/path-lock loops.

## Off-path unless named this turn

vfork · GOP/STATUS lamps · densify kprintf · relink DUT · stamp bump ·
**OpenPAM / sudo / sudoers** (WAIT: T0 logs are host serial + root scp; plan in
[TODO.md](TODO.md) Current track item **9**).

PTY / interactive login is **on-path** for Dual DoD B close. dash `/bin/sh` as
the login shell is on-path once a PTY session is the named hole. Laptop NIC
work follows the ESP-loaded `r8169_udx` ELF (spawn tag `rtl8168_udx`), not the
retired in-tree `rtl8168_udx` ChipCmd hop. Dual DoD A `USBCMD.RS=1` stays
allowed only for the named `GJ-PERSIST/logs` write.

Product SSH = OpenSSH-portable 10.5p1 LINUX `user.ld` **0x4000000**.
`abandoned/user/sshd` is not product.
