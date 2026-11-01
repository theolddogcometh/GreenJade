#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Flylog writer. The stamp is never invented: identity comes from
# kernel/include/gj/config.h (same extract as scripts/gj-image-version.sh).
# History is append-only; only the CURRENT stamp's entry may be --revise'd.
#
# Usage:
#   ./scripts/gj-flylog.sh [--score TEXT] [--status TEXT] [--evidence PATH]...
#   ./scripts/gj-flylog.sh --revise ...          # replace current stamp entry
#   ./scripts/gj-flylog.sh --stub 0.1.482-0.1.517   # PAST stamps (< current) only
#   ./scripts/gj-flylog.sh --prestamp 0.1.520       # == config+1 exactly
set -eu
root="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$root"
fl=docs/FLYLOG.md

cfg_num() {
  sed -n 's/^#define[[:space:]]\{1,\}GJ_IMAGE_VERSION[[:space:]]\{1,\}"0\.1\.\([0-9][0-9]*\)".*/\1/p' \
    kernel/include/gj/config.h | head -n1
}

[ -f "$fl" ] || {
  printf '# GreenJade flylog — one record per fly stamp (append-only history)\n\n' > "$fl"
  printf 'Stamp identity is only ever GJ_IMAGE_VERSION (kernel/include/gj/config.h).\n' >> "$fl"
  printf 'Records are facts scored at pack/flash time. Soft!=product: a score\n' >> "$fl"
  printf 'line is not a Dual DoD close. Past entries are never edited; only the\n' >> "$fl"
  printf 'current stamp entry may be rewritten with --revise before its fly closes.\n' >> "$fl"
}

score=""; status=""; ev=""; stub=""; prestamp=""; revise=0
while [ $# -gt 0 ]; do
  case "$1" in
    --score) score=$2; shift 2 ;;
    --status) status=$2; shift 2 ;;
    --evidence) ev="$ev${ev:+, }$2"; shift 2 ;;
    --stub) stub=$2; shift 2 ;;
    --prestamp) prestamp=$2; shift 2 ;;
    --revise) revise=1; shift ;;
    *) echo "gj-flylog: unknown arg: $1" >&2; exit 2 ;;
  esac
done

cur=$(cfg_num); [ -n "$cur" ] || { echo "gj-flylog: no GJ_IMAGE_VERSION 0.1.N in config.h" >&2; exit 1; }

write_entry() { # $1=stamp — appends one block (v1 bug: this must REDIRECT)
  { printf '\n## %s\n' "$1"
    if [ -n "$stub" ]; then
      printf 'date: unknown\ncommit: unknown\nelf-sha256: none\n'
      printf 'score: UNDOCUMENTED FLIGHT — no record made at the time\n'
      printf 'status: unknown (stub backfilled %s)\n' "$(date -u +%F)"
    else
      printf 'date: %s\n' "$(date -u +%F)"
      # "nogit", not "unknown": the gate refuses the word "unknown" in the current
      # entry on purpose, and a fixture/no-git tree has no commit to name.
      c=$(git rev-parse --short HEAD 2>/dev/null || echo nogit)
      if git diff --quiet 2>/dev/null && git diff --cached --quiet 2>/dev/null; then :; else c="$c-dirty"; fi
      printf 'commit: %s\n' "$c"
      if [ -f build/greenjade.elf ]; then
        printf 'elf-sha256: %s\n' "$(sha256sum build/greenjade.elf | cut -d" " -f1)"
      else
        printf 'elf-sha256: none\n'
      fi
      # if/fi, not "[ -n x ] && printf": under set -e a missing option made the
      # last line of this function a failure, so a COMPLETE write still exited 1.
      if [ -n "$score" ];  then printf 'score: %s\n' "$score"; fi
      if [ -n "$status" ]; then printf 'status: %s\n' "$status"; fi
      if [ -n "$ev" ];     then printf 'evidence: %s\n' "$ev"; fi
    fi
  } >> "$fl"
}

drop_entry() { # delete matching heading blocks (current stamp only)
  awk -v want="## 0.1.$cur" '$0==want{skip=1;next} /^## /{skip=0} !skip{print}' "$fl" > "$fl.tmp"
  mv "$fl.tmp" "$fl"
}

# 1 if the current heading already has the four keys the gate requires.
# A --prestamp heading is not an entry: the pre-build write must fill it.
entry_real() {
  awk -v want="## 0.1.$cur" '
    $0==want{f=1;next} f&&/^## /{exit}
    f && index($0,"date:")==1 {d=1}
    f && index($0,"commit:")==1 {c=1}
    f && index($0,"score:")==1 {s=1}
    f && index($0,"status:")==1 {t=1}
    END{print (d && c && s && t) ? 1 : 0}' "$fl"
}

if [ -n "$stub" ]; then
  lo=${stub%-*}; hi=${stub#*-}
  i=$(echo "$lo" | awk -F. '{print $3}'); last=$(echo "$hi" | awk -F. '{print $3}')
  [ "$last" -lt "$cur" ] || { echo "gj-flylog: --stub must stay strictly below current stamp 0.1.$cur (no plants, no current stub)" >&2; exit 2; }
  while [ "$i" -le "$last" ]; do
    s="0.1.$i"
    grep -q "^## $s\$" "$fl" || write_entry "$s"
    i=$((i+1))
  done
elif [ -n "$prestamp" ]; then
  n=$(echo "$prestamp" | awk -F. '{print $3}')
  [ "$n" = "$((cur+1))" ] || { echo "gj-flylog: --prestamp must be exactly 0.1.$((cur+1)) (the next legal bump)" >&2; exit 2; }
  s="0.1.$n"
  grep -q "^## $s\$" "$fl" || printf '\n## %s\nprestamp: heading reserved for next legal bump\n' "$s" >> "$fl"
  echo "gj-flylog: prestamp heading for $s"
elif [ "$revise" = 1 ]; then
  grep -q "^## 0.1.$cur\$" "$fl" || { echo "gj-flylog: --revise needs an existing current entry" >&2; exit 1; }
  drop_entry
  write_entry "0.1.$cur"
else
  s="0.1.$cur"
  if grep -q "^## $s\$" "$fl"; then
    if [ "$(entry_real)" = 1 ]; then
      echo "gj-flylog: entry for $s exists — use --revise to replace it before its fly closes" >&2
      exit 0
    fi
    echo "gj-flylog: heading for $s is not an entry — filling it" >&2
    drop_entry
  fi
  write_entry "$s"
fi
echo "gj-flylog: updated $fl"
