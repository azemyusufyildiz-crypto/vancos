#!/bin/bash
# VancFS smoke over modern virtio-mmio (v2, VIRTIO_F_VERSION_1 required).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
K="$ROOT/kernel/arm64/kernel.if"
QEMU="${QEMU:-qemu-system-aarch64}"
TMP="$(mktemp -d /data/data/com.termux/files/usr/tmp/opencode/vancos-vfs-modern.XXXXXX)"
OUT="$TMP/out.txt"
DISK="$TMP/disk.img"
trap 'rm -rf "$TMP"' EXIT
if ! command -v "$QEMU" >/dev/null 2>&1; then echo "SKIP: qemu missing"; exit 0; fi
(cd "$ROOT/kernel/arm64" && ./build.sh >/dev/null)
dd if=/dev/zero of="$DISK" bs=1M count=8 >/dev/null 2>&1

run(){
    local cmds="$1"
    : > "$OUT"
    printf '%s\n' "$cmds" | timeout 90 "$QEMU" -machine virt -cpu cortex-a57 \
        -smp 4 -m 256M -nographic -no-reboot \
        -global virtio-mmio.force-legacy=false \
        -kernel "$K" -device virtio-blk-device,drive=hd \
        -drive file="$DISK",if=none,id=hd,format=raw \
        -serial mon:stdio > "$OUT" 2>&1 || true
}
pass(){ echo "PASS: $1"; }
fail(){ echo "FAIL: $1"; tail -140 "$OUT"; exit 1; }
need(){ grep -Fq "$1" "$OUT" && pass "$1" || fail "$1"; }

run $'
smpstart
mount
vancfs.stress 4
write /mnt/modern.txt modern-v2
cat /mnt/modern.txt
fsck.vancfs
poweroff
'
need "ver=2 dev=2"
need "virtio-blk: ready (mmio v2"
need "vancfs: formatted and mounted /mnt"
need "vancfs.stress: PASS"
need "modern-v2"
need "fsck.vancfs: clean"

run $'
smpstart
mount
cat /mnt/modern.txt
vancfs.stress 4
fsck.vancfs
poweroff
'
need "vancfs: mounted /mnt from virtio0"
need "modern-v2"
need "vancfs.stress: PASS"
need "fsck.vancfs: clean"

if grep -Fq "System halted." "$OUT"; then fail "kernel halted"; fi
echo "VANCFS modern virtio smoke: PASS"
