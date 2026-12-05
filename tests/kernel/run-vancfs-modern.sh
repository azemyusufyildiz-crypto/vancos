#!/bin/bash
# VancFS smoke over modern virtio-mmio (v2, VIRTIO_F_VERSION_1 required).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
. "$ROOT/tests/kernel/lib.sh"
K="$ROOT/kernel/arm64/kernel.if"
QEMU="${QEMU:-qemu-system-aarch64}"
TMP="$(vancos_tmpdir)" || exit 1
OUT="$TMP/out.txt"
DISK="$TMP/disk.img"
LAST_RC=0
trap 'if [ "${KEEP_LOG:-0}" = 1 ]; then echo "log kept: $OUT"; else rm -rf "$TMP"; fi' EXIT
if ! command -v "$QEMU" >/dev/null 2>&1; then echo "SKIP: qemu missing"; exit 0; fi
(cd "$ROOT/kernel/arm64" && ./build.sh >/dev/null)
dd if=/dev/zero of="$DISK" bs=1M count=8 >/dev/null 2>&1

run(){
    local cmds="$1"
    : > "$OUT"
    set +e
    printf '%s\n' "$cmds" | timeout 90 "$QEMU" -machine virt -cpu cortex-a57 \
        -smp 4 -m 256M -nographic -no-reboot \
        -global virtio-mmio.force-legacy=false \
        -kernel "$K" -device virtio-blk-device,drive=hd \
        -drive file="$DISK",if=none,id=hd,format=raw \
        -monitor none -serial stdio > "$OUT" 2>&1
    LAST_RC=$?
    set -e
    vancos_qemu_rc_note "$LAST_RC" "$OUT" || vancos_fail "qemu did not shut down cleanly" "$OUT" "$LAST_RC"
}
pass(){ echo "PASS: $1"; }
fail(){ vancos_fail "$1" "$OUT" "${LAST_RC:-}"; }
need(){ vancos_need "$1" "$OUT" "${LAST_RC:-}"; }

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
