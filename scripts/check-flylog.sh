#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Flylog gate. Every stamp 0.1.482..config.h needs a docs/FLYLOG.md entry.
# The CURRENT entry must carry real date/commit/score/status keys and must
# NOT contain stub words (unknown / UNDOCUMENTED). Past stub entries pass:
# they are honest "no record at the time" markers.
# Operator override: GJ_FLYLOG_ALLOW=1 (weaker than flash — see plan Risks).
set -eu
root="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$root"

if [ "${GJ_FLYLOG_ALLOW:-0}" = "1" ]; then
  echo "check-flylog: OVERRIDE GJ_FLYLOG_ALLOW=1 — AGENTS.md fly law: this is an operator (parent-shell) decision, not an agent shortcut"
  exit 0
fi

cur=$(sed -n 's/^#define[[:space:]]\{1,\}GJ_IMAGE_VERSION[[:space:]]\{1,\}"0\.1\.\([0-9][0-9]*\)".*/\1/p' \
  kernel/include/gj/config.h | head -n1)
[ -n "$cur" ] || { echo "check-flylog: FAIL no 0.1.N GJ_IMAGE_VERSION in kernel/include/gj/config.h" >&2; exit 1; }

fl=docs/FLYLOG.md
[ -f "$fl" ] || { echo "check-flylog: FAIL missing $fl — run ./scripts/gj-flylog.sh" >&2; exit 1; }

missing=""; i=482
while [ "$i" -le "$cur" ]; do
  grep -q "^## 0.1.$i\$" "$fl" || missing="$missing 0.1.$i"; i=$((i+1))
done
[ -z "$missing" ] || { echo "check-flylog: FAIL missing FLYLOG entries:$missing" >&2; exit 1; }

for k in 'date:' 'commit:' 'score:' 'status:'; do
  ok=$(awk -v want="## 0.1.$cur" -v key="$k" '
    $0==want{f=1;next} f&&/^## /{exit}
    f && index($0,key)==1 {found=1}
    END{print found+0}' "$fl")
  [ "$ok" = 1 ] || { echo "check-flylog: FAIL current entry '## 0.1.$cur' missing key '$k'" >&2; exit 1; }
done

bad=$(awk -v want="## 0.1.$cur" '
  $0==want{f=1;next} f&&/^## /{exit}
  f && (/unknown/ || /UNDOCUMENTED/) {print}' "$fl")
[ -z "$bad" ] || { echo "check-flylog: FAIL current entry carries stub words:" >&2; printf '%s\n' "$bad" >&2; exit 1; }

echo "check-flylog: PASS  0.1.482..0.1.$cur recorded in $fl (current entry real)"
