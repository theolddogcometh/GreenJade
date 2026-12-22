#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Boot GreenJade under QEMU. On Rocky/RHEL, the system emulator is
# /usr/libexec/qemu-kvm (package qemu-kvm). Multiboot2 ELF is loaded via a
# temporary GRUB ISO because RHEL QEMU 10 -kernel expects PVH/Linux images.
#
# Soft helpers (optional paths — never hard-fail the boot):
#   soft_dd_zero   create sparse/raw disk images with fallback bs=
#   soft_have_dev  probe whether QEMU knows a -device model (nvme, …)
#   soft_pick_qemu first usable emulator from a short candidate list
#   NVME_ARGS      only attached when the emulator ships the model
#   IOMMU_ARGS     only when GJ_INTEL_IOMMU=1 (never with GJ_VFIO_8168=1)
#   VFIO_ARGS      only when GJ_VFIO_8168=1; x-no-mmap=on is required
#
# These helpers keep Multiboot smoke (scripts/smoke-all.sh) green on hosts
# that split QEMU packages (e.g. RHEL qemu-kvm without -device nvme). Do not
# turn optional devices into hard requirements here.
#
# Env:
#   QEMU_BIN            override emulator path
#   GJ_SMP              vCPUs (default 2 — matches two-physical-core floor)
#   GJ_MEM              RAM size (default 2G; 1G when GJ_VFIO_8168=1
#                       unless already set — FORCE32 identity)
#   GJ_INTEL_IOMMU=1    attach -device intel-iommu,intremap=on
#                       (off when GJ_VFIO_8168=1; proven VFIO recipe)
#   GJ_VFIO_8168=1      opt-in host RTL8168 via vfio-pci. Default OFF.
#                       Operator binds vfio-pci; this script does not
#                       unbind r8169. Dual DoD B OPEN; VFIO program PASS
#                       / linkok=0 ≠ login. Keeps T0 virtio-net+hostfwd.
#                       No OVMF (BIOS hole #UD). Stay on GRUB/multiboot2.
#   GJ_VFIO_BDF         PCI BDF for GJ_VFIO_8168 (default 03:00.0).
#                       Attached only when GJ_VFIO_8168=1.
#   GJ_HOSTFWD          user-netdev hostfwd spec (default
#                       tcp:127.0.0.1:2222-:22). Set 0 / off to disable.
#                       T0 virtio-net only; Dual DoD B remains OPEN.
#   GJ_EDU_TEST=1       DMA window test: attach -device edu and load
#                       build/user/drivers/edu_udx as a boot module
#                       (make edu-udx; use with GJ_INTEL_IOMMU=1)
#   GJ_PCAP             if set to a file path, attach QEMU filter-dump on
#                       virtio-net (T0 packet capture). Dual DoD B OPEN.
#
# After a run, soft-scan serial with:
#   ./scripts/gj-product-summary.sh /tmp/gj.log   # soft exit 0 (deep inventory)
#   ./scripts/gj-quick-keys.sh /tmp/gj.log        # hard miss exit 1 (key product)
# Large-RAM hierarchical soak (soft, separate path):
#   ./scripts/gj-soak-large-ram.sh
# Steam media soft panel (never claims Top50):
#   ./scripts/steam-bar3-check.sh
set -eu
root="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
elf="${1:-$root/build/greenjade.elf}"

if [ ! -f "$elf" ]; then
    echo "missing $elf — run make first" >&2
    exit 1
fi

# --- soft helpers -----------------------------------------------------------

# soft_dd_zero <file> <MiB>
# Create a zero-filled raw image. Prefer status=none; fall back for busybox dd.
# Always returns 0 when either path succeeds; exits non-zero only if both fail.
soft_dd_zero() {
    _f=$1
    _mb=$2
    if dd if=/dev/zero of="$_f" bs=1M count="$_mb" status=none 2>/dev/null; then
        return 0
    fi
    # Fallbacks: 1M without status=, then 1k count scale (odd dd builds).
    if dd if=/dev/zero of="$_f" bs=1048576 count="$_mb" 2>/dev/null; then
        return 0
    fi
    dd if=/dev/zero of="$_f" bs=1024 count=$((_mb * 1024)) 2>/dev/null
}

# soft_have_dev <model>
# True if "$QEMU_BIN -device help" lists the model as a whole word.
# Soft: never aborts the script; caller skips the device on miss.
soft_have_dev() {
    _model=$1
    "$QEMU_BIN" -device help 2>&1 |
        grep -Eiq "(^|[[:space:]])${_model}([[:space:]]|$)"
}

# Resolve QEMU binary — prefer system qemu-kvm when installed
QEMU_BIN="${QEMU_BIN:-}"
if [ -z "$QEMU_BIN" ]; then
    if [ -x /usr/libexec/qemu-kvm ]; then
        QEMU_BIN=/usr/libexec/qemu-kvm
    elif command -v qemu-system-x86_64 >/dev/null 2>&1; then
        QEMU_BIN="$(command -v qemu-system-x86_64)"
    elif [ -x "$HOME/.local/bin/qemu-system-x86_64" ]; then
        QEMU_BIN="$HOME/.local/bin/qemu-system-x86_64"
    elif [ -x "$HOME/.local/qemu-kvm/usr/libexec/qemu-kvm" ]; then
        QEMU_BIN="$HOME/.local/qemu-kvm/usr/libexec/qemu-kvm"
    else
        echo "qemu-kvm not found. Install: sudo dnf install -y qemu-kvm" >&2
        exit 1
    fi
fi

# Firmware data dir (only needed for user-local extract; system uses /usr/share)
QEMU_L_ARGS=""
if [ -d "$HOME/.local/qemu-kvm/usr/share/qemu-kvm" ]; then
    case "$QEMU_BIN" in
        "$HOME/.local/"*)
            QEMU_L_ARGS="-L $HOME/.local/qemu-kvm/usr/share/qemu-kvm"
            ;;
    esac
fi

# Build a tiny Multiboot2 ISO (RHEL qemu -kernel rejects Multiboot2 ELF)
iso_dir="${TMPDIR:-/tmp}/greenjade-iso.$$"
iso_file="${TMPDIR:-/tmp}/greenjade.$$.iso"
disk_file="${TMPDIR:-/tmp}/greenjade-disk.$$.img"
scsi_disk="${TMPDIR:-/tmp}/greenjade-scsi.$$.img"
nvme_disk="${TMPDIR:-/tmp}/greenjade-nvme.$$.img"
cleanup() {
    rm -rf "$iso_dir" "$iso_file" "$disk_file" "$scsi_disk" "$nvme_disk" 2>/dev/null || true
}
trap cleanup EXIT INT TERM

# 16 MiB raw disk for virtio-blk; separate 8 MiB for virtio-scsi; 32 MiB NVMe T1
soft_dd_zero "$disk_file" 16
soft_dd_zero "$scsi_disk" 8
soft_dd_zero "$nvme_disk" 32

mkdir -p "$iso_dir/boot/grub"
cp "$elf" "$iso_dir/boot/greenjade.elf"
# Userspace images (GJ_EMBED_USERSPACE=0 kernels carry none of their own).
BLOB_MODULE=":"
blobs="${GJ_BLOBS:-$root/build/gjblobs.img}"
if [ -f "$blobs" ]; then
    cp "$blobs" "$iso_dir/boot/gjblobs.img"
    BLOB_MODULE="module2 /boot/gjblobs.img gjblobs"
else
    echo "run-qemu: missing $blobs; no userspace unless the kernel embeds it" >&2
fi
EDU_ARGS=""
EDU_MODULE=":"
if [ "${GJ_EDU_TEST:-0}" = "1" ]; then
    edu_bin="$root/build/user/drivers/edu_udx"
    if [ ! -f "$edu_bin" ]; then
        echo "missing $edu_bin — run make edu-udx first" >&2
        exit 1
    fi
    cp "$edu_bin" "$iso_dir/boot/edu_udx"
    EDU_MODULE="module2 /boot/edu_udx edu_udx"
    EDU_ARGS="-device edu,dma_mask=0xffffffff"
fi
cat >"$iso_dir/boot/grub/grub.cfg" <<EOF
set timeout=0
set default=0
menuentry "GreenJade" {
    insmod all_video
    set gfxpayload=1024x768x32
    multiboot2 /boot/greenjade.elf
    ${BLOB_MODULE}
    ${EDU_MODULE}
    boot
}
EOF

if ! command -v grub2-mkrescue >/dev/null 2>&1 && ! command -v grub-mkrescue >/dev/null 2>&1; then
    echo "grub2-mkrescue not found (needed for Multiboot2 on RHEL QEMU)." >&2
    exit 1
fi
MKRESCUE="$(command -v grub2-mkrescue 2>/dev/null || command -v grub-mkrescue)"
"$MKRESCUE" -o "$iso_file" "$iso_dir" >/dev/null 2>&1

# Optional: GJ_SMP=N (default 2 — two-physical-core floor), GJ_MEM=size (default 2G; 1G if VFIO and unset)
# Optional: GJ_INTEL_IOMMU=1 adds -device intel-iommu,intremap=on (VT-d live)
#           skipped when GJ_VFIO_8168=1 (guest iommu off; proven VFIO recipe)
GJ_SMP="${GJ_SMP:-2}"

# Opt-in host RTL8168 via vfio-pci. Default OFF. Operator binds vfio-pci;
# this script does not unbind r8169. Dual DoD B OPEN; VFIO program PASS /
# linkok=0 ≠ login. Never drop x-no-mmap (KVM MSI-X BAR4 mmap abort at
# GPA 0xfffffffffebf1000). No OVMF (BIOS hole #UD). T0 virtio-net stays.
VFIO_ARGS=""
if [ "${GJ_VFIO_8168:-0}" = "1" ]; then
    GJ_VFIO_BDF="${GJ_VFIO_BDF:-03:00.0}"
    VFIO_ARGS="-device vfio-pci,host=${GJ_VFIO_BDF},x-no-mmap=on,rombar=0"
    if [ -z "${GJ_MEM:-}" ]; then
        GJ_MEM=1G
    fi
    echo "run-qemu: vfio-pci host=${GJ_VFIO_BDF} x-no-mmap=on (Dual DoD B OPEN; VFIO program PASS / linkok=0 ≠ login)" >&2
fi

GJ_MEM="${GJ_MEM:-2G}"
IOMMU_ARGS=""
MACHINE="q35"
if [ "${GJ_INTEL_IOMMU:-0}" = "1" ]; then
    if [ "${GJ_VFIO_8168:-0}" = "1" ]; then
        echo "run-qemu: intel-iommu skipped (VFIO 8168; guest iommu off)" >&2
    else
        IOMMU_ARGS="-device intel-iommu,intremap=on"
        # QEMU refuses intremap with an in-kernel irqchip.
        MACHINE="q35,kernel-irqchip=split"
        echo "run-qemu: intel-iommu enabled" >&2
    fi
fi

echo "run-qemu: using $QEMU_BIN smp=$GJ_SMP mem=$GJ_MEM" >&2

# T0 virtio-net hostfwd (QEMU user net ≠ laptop rtl8168_udx). Dual DoD B OPEN.
GJ_HOSTFWD="${GJ_HOSTFWD-tcp:127.0.0.1:2222-:22}"
NETDEV_ARGS="user,id=n0"
if [ -n "$GJ_HOSTFWD" ] && [ "$GJ_HOSTFWD" != "0" ] && [ "$GJ_HOSTFWD" != "off" ]; then
    NETDEV_ARGS="user,id=n0,hostfwd=${GJ_HOSTFWD}"
    echo "run-qemu: hostfwd ${GJ_HOSTFWD} (T0 virtio; Dual DoD B OPEN)" >&2
fi

# Optional T0 pcap on virtio user-net. Dual DoD B OPEN (not laptop UDX).
PCAP_ARGS=""
if [ -n "${GJ_PCAP:-}" ]; then
    PCAP_ARGS="-object filter-dump,id=f0,netdev=n0,file=${GJ_PCAP}"
    echo "run-qemu: pcap ${GJ_PCAP} (T0 virtio; Dual DoD B OPEN)" >&2
fi

# Soft T1 NVMe: only attach when the QEMU build includes the model (not all
# RHEL qemu-kvm splits ship -device nvme). Probe via soft_have_dev; skip soft.
NVME_ARGS=""
if soft_have_dev nvme; then
    NVME_ARGS="-drive if=none,id=nvme0,file=$nvme_disk,format=raw -device nvme,serial=gj-nvme0,drive=nvme0"
    echo "run-qemu: nvme device enabled" >&2
else
    echo "run-qemu: nvme device model unavailable (soft skip)" >&2
fi

# Virtio PCI devices for discovery smoke (net/gpu/blk); no host NIC backend needed
# for enumeration. Present path (A1) will bind later.
# shellcheck disable=SC2086
exec "$QEMU_BIN" $QEMU_L_ARGS \
    -machine "$MACHINE" \
    -cpu max \
    -m "$GJ_MEM" \
    -smp "$GJ_SMP" \
    -cdrom "$iso_file" \
    -boot d \
    -device virtio-net-pci,netdev=n0 \
    -netdev "$NETDEV_ARGS" \
    -device virtio-gpu-pci \
    -device virtio-keyboard-pci \
    -drive if=none,id=vd0,file="$disk_file",format=raw \
    -device virtio-blk-pci,drive=vd0 \
    -device virtio-scsi-pci,id=scsi0 \
    -drive if=none,id=sd0,file="$scsi_disk",format=raw \
    -device scsi-hd,drive=sd0,bus=scsi0.0 \
    $NVME_ARGS \
    $PCAP_ARGS \
    -device intel-hda \
    -device hda-duplex \
    $VFIO_ARGS \
    $IOMMU_ARGS \
    $EDU_ARGS \
    -serial stdio \
    -display none \
    -no-reboot \
    -no-shutdown
