#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Project GreenJade contributors
#
# Host UDP :9 klog window puller (debug / glass). Not Dual DoD B.
#
# Usage:
#   ./scripts/gj-udp-klog.sh [host] [out] [max]
#   default host 10.200.125.50  out=- (stdout)
#   default max 262144 (256 KiB useful cap so a normal pull finishes).
#   3rd arg or GJ_UDP_KLOG_MAX (byte count, or "full") up to the 2 MiB ring.
#
# Protocol (kernel/net/net_eth.c UDP port 9, when landed):
#   request: 4-byte BE offset + optional 2-byte BE want (1..1472)
#   reply:   up to want bytes of ring data; 0-byte datagram = EOF
#   GJ_UDP_KLOG_WIN default 1400 (Ethernet UDP max 1472).
# Walk offset += len(reply) until empty reply, pull cap, or timeout.
# Timeout ~8s (lab rtt can be 1–2s); 8 retries, then stop (partial kept).
#
# UDP port 9 only. Does not send to TCP :22. Does not use ssh or nc.
# Packed/debug pull ≠ Dual DoD B close. Dual DoD B stays OPEN until host
# interactive SSH login on 10.200.125.50. Dual DoD A OPEN (USB path).
# Soft≠product. Does not bump GJ_IMAGE_VERSION.
#
set -eu

case "${1:-}" in
-h|--help)
	sed -n '2,23p' "$0" | sed 's/^# \{0,1\}//'
	exit 0
	;;
-*)
	echo "gj-udp-klog: unknown option: $1" >&2
	echo "usage: $0 [host] [out] [max]" >&2
	echo "  default host 10.200.125.50  out=- (stdout)" >&2
	echo "  default max 262144 (256 KiB); GJ_UDP_KLOG_MAX or 3rd arg" >&2
	echo "  UDP :9 klog pull only; Dual DoD B OPEN (not SSH)." >&2
	exit 2
	;;
esac

if [ "$#" -gt 3 ]; then
	echo "gj-udp-klog: unexpected arg: $4" >&2
	echo "usage: $0 [host] [out] [max]" >&2
	exit 2
fi

host=${1:-10.200.125.50}
out=${2:--}
max=${3:-${GJ_UDP_KLOG_MAX:-262144}}

# Refuse anything that looks like an SSH / TCP :22 invocation.
# This tool speaks UDP :9 only.
case "$host" in
*:22|*:22/*)
	echo "gj-udp-klog: refuse host '$host' (no TCP :22 / ssh)" >&2
	exit 2
	;;
esac
case "$out" in
*:22)
	echo "gj-udp-klog: refuse out '$out' (no TCP :22 / ssh)" >&2
	exit 2
	;;
esac
case "$max" in
*:22)
	echo "gj-udp-klog: refuse max '$max' (no TCP :22 / ssh)" >&2
	exit 2
	;;
full|FULL)
	max=2097152
	;;
''|*[!0-9]*)
	echo "gj-udp-klog: max must be byte count or 'full' (got '$max')" >&2
	echo "usage: $0 [host] [out] [max]" >&2
	exit 2
	;;
esac
# Ring is 2 MiB (GJ_KLOG_CAP). Clamp; refuse 0.
if [ "$max" -gt 2097152 ]; then
	max=2097152
fi
if [ "$max" -lt 1 ]; then
	echo "gj-udp-klog: max must be >= 1" >&2
	exit 2
fi

if ! command -v python3 >/dev/null 2>&1; then
	echo "gj-udp-klog: python3 required (4-byte BE offset + UDP)" >&2
	exit 2
fi

# python3: pack >I offset, SOCK_DGRAM to port 9, never SOCK_STREAM / :22.
exec python3 - "$host" "$out" "$max" <<'PY'
# SPDX-License-Identifier: MIT OR Apache-2.0
"""UDP :9 klog pull. Dual DoD B OPEN. Not SSH."""
import os
import socket
import struct
import sys

PORT = 9
TIMEOUT_S = 8.0  # lab rtt can be 1–2s; 3s was tight
RETRIES = 8
RECV_CAP = 2048  # protocol reply is <= 1472; slack for slightly larger frames
WIN_MAX = 1472  # one IPv4 UDP on 1500-byte MTU
WIN_DEF = 1400
RING_CAP = 2 * 1024 * 1024  # GJ_KLOG_CAP; never walk past the ring

def eprint(*args):
    print(*args, file=sys.stderr)

def main():
    if len(sys.argv) < 4:
        eprint("gj-udp-klog: python argv missing host/out/max")
        return 2
    szHost = sys.argv[1]
    szOut = sys.argv[2]
    try:
        cbPullMax = int(sys.argv[3])
    except ValueError:
        eprint("gj-udp-klog: max must be byte count (got %r)" % (sys.argv[3],))
        return 2
    if cbPullMax < 1:
        eprint("gj-udp-klog: max must be >= 1")
        return 2
    if cbPullMax > RING_CAP:
        cbPullMax = RING_CAP
    if PORT != 9:
        eprint("gj-udp-klog: internal port must be 9 (no TCP :22)")
        return 2

    eprint(
        "gj-udp-klog: UDP %s:%d klog pull cap=%u "
        "(debug; Dual DoD B OPEN; not SSH)"
        % (szHost, PORT, cbPullMax)
    )

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.settimeout(TIMEOUT_S)
    try:
        sock.connect((szHost, PORT))
    except OSError as ex:
        eprint("gj-udp-klog: connect %s:%d failed: %s" % (szHost, PORT, ex))
        return 1

    if szOut == "-" or szOut == "":
        pOut = sys.stdout.buffer
        fClose = False
    else:
        pOut = open(szOut, "wb")
        fClose = True

    u32Off = 0
    cbTotal = 0
    nRc = 1  # fail-closed unless EOF or requested pull cap
    try:
        nWin = WIN_DEF
        szWin = os.environ.get("GJ_UDP_KLOG_WIN", "")
        try:
            if szWin != "":
                nWin = int(szWin)
        except ValueError:
            eprint("gj-udp-klog: GJ_UDP_KLOG_WIN must be int (got %r)" % szWin)
            return 2
        if nWin < 1:
            nWin = 1
        if nWin > WIN_MAX:
            nWin = WIN_MAX
        eprint("gj-udp-klog: window %u (GJ_UDP_KLOG_WIN, max %u)" % (nWin, WIN_MAX))
        while u32Off <= 0xFFFFFFFF and cbTotal < cbPullMax:
            abReq = struct.pack(">IH", u32Off, nWin)
            abGot = None
            szErr = None
            nAttempt = 0
            while nAttempt <= RETRIES:
                nAttempt += 1
                try:
                    sock.send(abReq)
                    abGot = sock.recv(RECV_CAP)
                    szErr = None
                    break
                except socket.timeout:
                    szErr = "timeout"
                except OSError as ex:
                    szErr = str(ex)
                if nAttempt <= RETRIES:
                    eprint(
                        "gj-udp-klog: retry %d/%d offset=%u (%s)"
                        % (nAttempt, RETRIES, u32Off, szErr)
                    )
            if abGot is None:
                eprint(
                    "gj-udp-klog: stop at offset=%u after %ds x %d (%s); "
                    "partial %u bytes written. Dual DoD B OPEN "
                    "(packed/debug pull is not interactive SSH login)."
                    % (
                        u32Off,
                        int(TIMEOUT_S),
                        RETRIES + 1,
                        szErr or "timeout",
                        cbTotal,
                    )
                )
                break
            cb = len(abGot)
            if cb == 0:
                eprint(
                    "gj-udp-klog: EOF offset=%u total=%u (0-byte reply). "
                    "Dual DoD B OPEN; this dump is not SSH login."
                    % (u32Off, cbTotal)
                )
                nRc = 0
                break
            pOut.write(abGot)
            pOut.flush()
            cbTotal += cb
            u32Off += cb
            eprint(
                "gj-udp-klog: got %u bytes offset_next=%u total=%u"
                % (cb, u32Off, cbTotal)
            )
            if cbTotal >= cbPullMax:
                if cbPullMax >= RING_CAP:
                    eprint(
                        "gj-udp-klog: stop at GJ_KLOG_CAP %u (no EOF). "
                        "Dual DoD B OPEN."
                        % RING_CAP
                    )
                else:
                    eprint(
                        "gj-udp-klog: stop at pull cap %u (no EOF; "
                        "GJ_UDP_KLOG_MAX or 3rd arg for up to 2 MiB). "
                        "Dual DoD B OPEN."
                        % cbPullMax
                    )
                nRc = 0
                break
    finally:
        if fClose:
            pOut.close()
        sock.close()
    return nRc

if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        eprint("gj-udp-klog: interrupted; Dual DoD B OPEN")
        sys.exit(130)
PY

