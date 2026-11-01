#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Fixture tests for gj-flylog.sh + check-flylog.sh. No repo writes.
set -u
here="$(CDPATH= cd -- "$(dirname "$0")" && pwd)"
repo="$(CDPATH= cd -- "$here/../.." && pwd)"
fails=0; runs=0
mkfix() { # $1=stamp; fresh fake repo
  d=$(mktemp -d)
  mkdir -p "$d/kernel/include/gj" "$d/docs" "$d/scripts" "$d/build"
  printf '#define GJ_IMAGE_VERSION  "%s"\n' "$1" > "$d/kernel/include/gj/config.h"
  if ! cp "$repo/scripts/gj-flylog.sh" "$repo/scripts/check-flylog.sh" "$d/scripts/"; then
    # exit 3 would only end this subshell (d=$(mkfix ..)): the message would land in $d.
    echo "ABORT: scripts not present yet (expected on red run)" >&2
    return 1
  fi
  echo "$d"
}
expect() { runs=$((runs+1))
  if [ "$1" = "$2" ]; then echo "ok   $3"
  else echo "FAIL $3 (want exit $1, got $2)"; fails=$((fails+1)); fi; }
count() { runs=$((runs+1)); echo "ok   $1"; }

# 1 missing FLYLOG -> 1
d=$(mkfix 0.1.483) || exit 3; cd "$d"
./scripts/check-flylog.sh >/dev/null 2>&1; expect 1 $? "missing FLYLOG fails"

# 2 current entry lacks status -> 1 (fixture stamp == gate floor 0.1.482,
#   so ONLY the key check can fail — gap check is vacuous)
d=$(mkfix 0.1.482) || exit 3; cd "$d"
./scripts/gj-flylog.sh --score 'x' >/dev/null
./scripts/check-flylog.sh >/dev/null 2>&1; expect 1 $? "missing status key fails"

# 3 full entry -> 0 (fresh fixture, single writer call)
d=$(mkfix 0.1.482) || exit 3; cd "$d"
./scripts/gj-flylog.sh --score 'x' --status 'PACKED' >/dev/null; w=$?
expect 0 "$w" "writer exits 0 on a normal write"
./scripts/check-flylog.sh >/dev/null 2>&1; expect 0 $? "full entry passes"

# 4 non-empty keyless body -> 1
d=$(mkfix 0.1.482) || exit 3; cd "$d"
printf '\n## 0.1.482\nnote: heading alone must not pass\n' >> docs/FLYLOG.md
./scripts/check-flylog.sh >/dev/null 2>&1; expect 1 $? "keyless body fails"

# 5 --stub covering the CURRENT stamp -> refused (2), nothing planted
d=$(mkfix 0.1.483) || exit 3; cd "$d"; touch docs/FLYLOG.md
./scripts/gj-flylog.sh --stub 0.1.482-0.1.483 >/dev/null 2>&1; expect 2 $? "--stub refuses range touching current"
if grep -q '^## 0\.1\.' docs/FLYLOG.md; then echo "FAIL stub planted entries"; fails=$((fails+1)); else echo "ok   no plant"; fi
count "stub refusal planted nothing"
./scripts/check-flylog.sh >/dev/null 2>&1; expect 1 $? "gap after refused stub fails"

# 6 stub strictly past-only still needs a real current entry
./scripts/gj-flylog.sh --stub 0.1.482-0.1.482 >/dev/null
./scripts/check-flylog.sh >/dev/null 2>&1; expect 1 $? "stub 482 but missing 483 fails"
./scripts/gj-flylog.sh --score 'real' --status 'PACKED' >/dev/null
./scripts/check-flylog.sh >/dev/null 2>&1; expect 0 $? "stub past + real current passes"

# 7 --revise replaces the current entry, never duplicates
./scripts/gj-flylog.sh --revise --score 'real closed' --status 'PACKED' >/dev/null
./scripts/check-flylog.sh >/dev/null 2>&1; expect 0 $? "revise keeps gate green"
if [ "$(grep -c '^## 0\.1\.483$' docs/FLYLOG.md)" = 1 ]; then echo "ok   revise single heading"; else echo "FAIL revise duplicated heading"; fails=$((fails+1)); fi
count "revise single heading"

# 8 stub WORDS inside the current entry -> 1 (anti-abuse)
d=$(mkfix 0.1.482) || exit 3; cd "$d"
printf '\n## 0.1.482\ndate: unknown\ncommit: unknown\nelf-sha256: none\nscore: UNDOCUMENTED FLIGHT\nstatus: unknown\n' >> docs/FLYLOG.md
./scripts/check-flylog.sh >/dev/null 2>&1; expect 1 $? "stub words fail for current stamp"

# 9 GJ_FLYLOG_ALLOW=1 -> 0 (still in the failing dir of case 8)
GJ_FLYLOG_ALLOW=1 ./scripts/check-flylog.sh >/dev/null 2>&1; expect 0 $? "allow override skips"

echo "gj-flylog-test: $((runs-fails))/$runs"
[ "$fails" = 0 ]
