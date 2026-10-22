#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Project GreenJade contributors
#
# Host-side Dual DoD B debug capture. Not a close. Does not flash.
#
# Pulls L3 + UDP :9 klog, tcpdumps TCP :22 on the lab NIC, then ssh true
# twice. The important bit vs ad-hoc probes: klog is pulled immediately
# after the first ssh (success or banner timeout), before a second session
# can kill L3.
#
# Usage:
#   ./scripts/gj-lab-ssh-capture.sh [dut] [out_dir]
#   default dut 10.200.125.50  out_dir /tmp/gj-lab-ssh-capture
#
# Env:
#   GJ_SSH_USER     default jay
#   GJ_SSH_KEY      default ~/.ssh/id_ed25519
#   GJ_SSH_TIMEOUT  ConnectTimeout seconds (default 12)
#   GJ_IFACE        lab NIC (default: route get to dut)
#   GJ_UDP_KLOG_MAX passed through to gj-udp-klog.sh
#
# tcpdump needs CAP_NET_RAW (or sudo -n). If dump fails, the rest still runs.
# UDP port 9 / ICMP / ARP only besides ssh. Does not use nc on :22.
# Dual DoD B OPEN until interactive ssh -t login. Dual DoD A OPEN.
#
set -eu

case "${1:-}" in
-h|--help)
	sed -n '2,26p' "$0" | sed 's/^# \{0,1\}//'
	exit 0
	;;
esac

root="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
dut=${1:-10.200.125.50}
out=${2:-/tmp/gj-lab-ssh-capture}
user=${GJ_SSH_USER:-jay}
key=${GJ_SSH_KEY:-$HOME/.ssh/id_ed25519}
tmo=${GJ_SSH_TIMEOUT:-12}
klog_sh="$root/scripts/gj-udp-klog.sh"

mkdir -p "$out"
echo "gj-lab-ssh-capture: dut=$dut out=$out (Dual DoD B OPEN; not login)" >&2

case "$dut" in
*:22|*:22/*)
	echo "gj-lab-ssh-capture: refuse dut '$dut' (no extra :22 in host)" >&2
	exit 2
	;;
esac

if [ ! -x "$klog_sh" ]; then
	echo "gj-lab-ssh-capture: missing $klog_sh" >&2
	exit 2
fi
if [ ! -f "$key" ]; then
	echo "gj-lab-ssh-capture: missing key $key" >&2
	exit 2
fi

iface=${GJ_IFACE:-}
if [ -z "$iface" ]; then
	iface=$(ip -o route get "$dut" 2>/dev/null |
		awk '{for (i = 1; i <= NF; i++) if ($i == "dev") { print $(i + 1); exit }}')
fi
if [ -z "$iface" ]; then
	echo "gj-lab-ssh-capture: could not resolve iface (set GJ_IFACE)" >&2
	exit 2
fi
echo "gj-lab-ssh-capture: iface=$iface" >&2

ssh_cmd() {
	# ConnectTimeout covers SYN. Hung KEX (banner then no ECDH_REPLY)
	# never hits that; ServerAlive is post-NEWKEYS. timeout(1) is the cap.
	timeout --foreground --signal=TERM --kill-after=5 45 ssh -vvv \
		-o BatchMode=yes \
		-o ConnectTimeout="$tmo" \
		-o ServerAliveInterval=8 \
		-o ServerAliveCountMax=3 \
		-o StrictHostKeyChecking=no \
		-o UserKnownHostsFile=/dev/null \
		-o IdentitiesOnly=yes \
		-o PreferredAuthentications=publickey \
		-i "$key" \
		"$user@$dut" \
		true
}

klog_pull() {
	_tag=$1
	_out="$out/klog-$_tag.bin"
	echo "gj-lab-ssh-capture: UDP :9 klog $_tag -> $_out" >&2
	set +e
	"$klog_sh" "$dut" "$_out"
	_rc=$?
	set -e
	echo "gj-lab-ssh-capture: klog $_tag rc=$_rc bytes=$(wc -c <"$_out" 2>/dev/null || echo 0)" >&2
	if [ -f "$_out" ]; then
		grep -aE 'image version=|sshd: live|Server listening|soft accept|ident22|Accepted publickey|/bin/true|#PF|zombie' \
			"$_out" | tail -n 60 >"$out/klog-$_tag.grep" || true
	fi
	return 0
}

echo "=== ping ===" >&2
set +e
ping -c 3 -W 2 "$dut" | tee "$out/ping-boot.txt"
ping_boot=$?
set -e
echo "gj-lab-ssh-capture: ping-boot rc=$ping_boot" >&2

echo "=== arping ===" >&2
set +e
if command -v arping >/dev/null 2>&1; then
	arping -c 5 -w 3 -I "$iface" "$dut" | tee "$out/arping-boot.txt"
	arp_boot=$?
else
	echo "arping not installed" | tee "$out/arping-boot.txt"
	arp_boot=127
fi
set -e
echo "gj-lab-ssh-capture: arping-boot rc=$arp_boot" >&2

echo "=== UDP :7 ===" >&2
set +e
python3 - "$dut" <<'PY' | tee "$out/udp7-boot.txt"
import socket, sys
dut = sys.argv[1]
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.settimeout(3)
s.sendto(b"gj-lab", (dut, 7))
try:
    data, _ = s.recvfrom(2048)
    print("udp7 OK %r" % (data[:64],))
    sys.exit(0)
except Exception as ex:
    print("udp7 FAIL %s" % ex)
    sys.exit(1)
PY
udp7_boot=$?
set -e
echo "gj-lab-ssh-capture: udp7-boot rc=$udp7_boot" >&2

klog_pull boot

pcap="$out/ssh.pcap"
dump_pid=""
dump_stop() {
	if [ -n "$dump_pid" ]; then
		kill "$dump_pid" 2>/dev/null || true
		wait "$dump_pid" 2>/dev/null || true
		dump_pid=""
	fi
}
trap dump_stop EXIT INT TERM

start_dump() {
	if ! command -v tcpdump >/dev/null 2>&1; then
		echo "gj-lab-ssh-capture: no tcpdump" >&2
		return 0
	fi
	rm -f "$pcap"
	tcpdump -n -i "$iface" -s 0 -U -w "$pcap" \
		host "$dut" and tcp port 22 >/dev/null 2>&1 &
	_try=$!
	sleep 0.3
	if kill -0 "$_try" 2>/dev/null; then
		dump_pid=$_try
		echo "gj-lab-ssh-capture: tcpdump pid=$dump_pid -> $pcap" >&2
		return 0
	fi
	wait "$_try" 2>/dev/null || true
	if command -v sudo >/dev/null 2>&1; then
		sudo -n tcpdump -n -i "$iface" -s 0 -U -w "$pcap" \
			host "$dut" and tcp port 22 >/dev/null 2>&1 &
		_try=$!
		sleep 0.3
		if kill -0 "$_try" 2>/dev/null; then
			dump_pid=$_try
			echo "gj-lab-ssh-capture: sudo tcpdump pid=$dump_pid -> $pcap" >&2
			return 0
		fi
		wait "$_try" 2>/dev/null || true
	fi
	echo "gj-lab-ssh-capture: tcpdump not started (need CAP_NET_RAW or sudo -n)" >&2
	return 0
}

start_dump

echo "=== ssh1 $user@$dut true ===" >&2
set +e
ssh_cmd >"$out/ssh1.log" 2>&1
ssh1=$?
set -e
echo "gj-lab-ssh-capture: ssh1 rc=$ssh1" >&2
grep -E 'Authenticated|Exit status|banner|Permission denied|timeout|Connection|compat_banner|OpenSSH_' \
	"$out/ssh1.log" | tee "$out/ssh1.grep" >&2 || true

# Pull klog NOW — 218 lost this by waiting until after ssh2 / L3 death.
klog_pull after-ssh1

echo "=== ssh2 $user@$dut true ===" >&2
set +e
ssh_cmd >"$out/ssh2.log" 2>&1
ssh2=$?
set -e
echo "gj-lab-ssh-capture: ssh2 rc=$ssh2" >&2
grep -E 'Authenticated|Exit status|banner|Permission denied|timeout|Connection|compat_banner|OpenSSH_' \
	"$out/ssh2.log" | tee "$out/ssh2.grep" >&2 || true

klog_pull after-ssh2

echo "=== ping after ===" >&2
set +e
ping -c 3 -W 2 "$dut" | tee "$out/ping-after.txt"
ping_after=$?
set -e
echo "gj-lab-ssh-capture: ping-after rc=$ping_after" >&2

dump_stop
trap - EXIT INT TERM

if [ -f "$pcap" ] && command -v tcpdump >/dev/null 2>&1; then
	tcpdump -n -r "$pcap" >"$out/ssh.pcap.txt" 2>/dev/null || true
	tcpdump -n -A -r "$pcap" 2>/dev/null |
		grep -E 'SSH-2.0|OpenSSH' | head -n 20 |
		tee "$out/ssh.pcap.banner" >&2 || true
	echo "gj-lab-ssh-capture: pcap bytes=$(wc -c <"$pcap") packets=$(wc -l <"$out/ssh.pcap.txt" 2>/dev/null || echo 0)" >&2
fi

{
	echo "dut=$dut iface=$iface user=$user"
	echo "ping-boot=$ping_boot arping=$arp_boot udp7=$udp7_boot"
	echo "ssh1=$ssh1 ssh2=$ssh2 ping-after=$ping_after"
	echo "Dual DoD B OPEN (this capture is not interactive login)"
} | tee "$out/summary.txt" >&2

echo "gj-lab-ssh-capture: done $out" >&2
exit 0
