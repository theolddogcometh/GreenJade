# OpenBSD ls glue (product `/bin/ls`)

Vendored **OpenBSD `bin/ls`** is [`third_party/bsd/openbsd-ls/`](../../third_party/bsd/openbsd-ls/)
(**BSD-3-Clause** / ISC `utf8.c`). This directory is GreenJade **MIT OR Apache-2.0**
glue only: `crt0.S`, include overlays, and `glue.c` (`pledge` no-op, `fmt_scaled`,
`fflagstostr`).

| Field | Value |
|-------|--------|
| **Vendor** | `third_party/bsd/openbsd-ls/` |
| **Glue** | this directory · MIT OR Apache-2.0 |
| **Build** | `make ls` → `build/user/ls.elf` |
| **Exec** | protonrt embed `/bin/ls` (vfs_ram stub; Dual DoD B OPEN) |

Canonical provenance: [`third_party/PROVENANCE.md`](../../third_party/PROVENANCE.md).
`-DSMALL` uses `util.c` `mbsprint` (no `utf8.c` / `wcwidth`).
