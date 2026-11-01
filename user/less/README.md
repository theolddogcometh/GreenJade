# OpenBSD less glue (product `/bin/less` and `/bin/more`)

Vendored **OpenBSD `usr.bin/less`** is
[`third_party/bsd/openbsd-less/`](../../third_party/bsd/openbsd-less/)
(**Less License**). This directory is GreenJade **MIT OR Apache-2.0**
glue only: `crt0.S`, `pledge` no-op, and an ANSI `term.h` stand-in
(no libcurses).

OpenBSD, FreeBSD, and NetBSD install one binary. `more` is another
name for `less` (`LINKS` in the OpenBSD makefile). `argv[0]` basename
`more` turns on more mode. There is no second pager.

| Field | Value |
|-------|--------|
| **Vendor** | `third_party/bsd/openbsd-less/` |
| **Glue** | this directory · MIT OR Apache-2.0 |
| **Build** | `make less` → `build/user/less.elf` |
| **Exec** | protonrt embed `/bin/less`, `/bin/more`, `/usr/bin/less`, `/usr/bin/more` |

Canonical provenance: [`third_party/PROVENANCE.md`](../../third_party/PROVENANCE.md).
Help text is the upstream `less.hlp` / `more.hlp`, seeded as
`/usr/share/misc/less.help` and `more.help`.
