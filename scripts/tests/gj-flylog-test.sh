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

# 10 prestamp heading is not an entry: bump, then a plain write fills it
d=$(mkfix 0.1.482) || exit 3; cd "$d"
./scripts/gj-flylog.sh --score 'real' --status 'PACKED' >/dev/null
./scripts/gj-flylog.sh --prestamp 0.1.483 >/dev/null
printf '#define GJ_IMAGE_VERSION  "%s"\n' 0.1.483 > kernel/include/gj/config.h
./scripts/gj-flylog.sh --score 'pending build' --status 'PACKING' >/dev/null; w=$?
expect 0 "$w" "prestamp heading is filled, not skipped"
./scripts/check-flylog.sh >/dev/null 2>&1; expect 0 $? "gate passes after filling prestamp"
if [ "$(grep -c '^## 0\.1\.483$' docs/FLYLOG.md)" = 1 ]; then echo "ok   prestamp single heading"; else echo "FAIL prestamp duplicated heading"; fails=$((fails+1)); fi
count "prestamp single heading"
if grep -q '^prestamp:' docs/FLYLOG.md; then echo "FAIL prestamp line survived the fill"; fails=$((fails+1)); else echo "ok   prestamp line replaced"; fi
count "prestamp line replaced"

# 11 a finished entry is left alone (still in the filled dir of case 10)
./scripts/gj-flylog.sh --score 'other' --status 'OTHER' >/dev/null; w=$?
expect 0 "$w" "finished entry exits 0"
if grep -q '^score: pending build$' docs/FLYLOG.md && ! grep -q '^score: other$' docs/FLYLOG.md; then echo "ok   finished entry kept"; else echo "FAIL finished entry overwritten"; fails=$((fails+1)); fi
count "finished entry kept"

echo "gj-flylog-test: $((runs-fails))/$runs"
[ "$fails" = 0 ]
