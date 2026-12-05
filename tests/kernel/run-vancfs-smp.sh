#!/bin/bash
# Heavy-ish SMP + VancFS journal/fsck smoke.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
K="$ROOT/kernel/arm64/kernel.if"
QEMU="${QEMU:-qemu-system-aarch64}"
TMP="$(mktemp -d /data/data/com.termux/files/usr/tmp/opencode/vancos-vfs-smp.XXXXXX)"
OUT="$TMP/out.txt"
DISK="$TMP/disk.img"
trap 'rm -rf "$TMP"' EXIT
if ! command -v "$QEMU" >/dev/null 2>&1; then echo "SKIP: qemu missing"; exit 0; fi
(cd "$ROOT/kernel/arm64" && ./build.sh >/dev/null)
dd if=/dev/zero of="$DISK" bs=1M count=8 >/dev/null 2>&1

run(){ local cmds="$1" cpus="${2:-4}"; : > "$OUT"; ( printf '%s\n' "$cmds"; sleep 30 ) | timeout 70 "$QEMU" -machine virt -cpu cortex-a57 -smp "$cpus" -m 256M -nographic -no-reboot -kernel "$K" -device virtio-blk-device,drive=hd -drive file="$DISK",if=none,id=hd,format=raw -serial mon:stdio > "$OUT" 2>&1 || true; }
pass(){ echo "PASS: $1"; }
fail(){ echo "FAIL: $1"; tail -160 "$OUT"; exit 1; }
need(){ grep -Fq "$1" "$OUT" && pass "$1" || fail "$1"; }

# Boot 1: SMP up + format/mount + stress
run $'

smpstart
smpinfo
mount
vancfs.stress 4
fsck.vancfs
write /mnt/persist.txt boot1
cat /mnt/persist.txt
poweroff
' 4
need "vancfs: formatted and mounted /mnt"
need "SMP online mask"
need "vancfs.stress: spawning 4 workers"
need "vancfs.stress: PASS"
need "boot1"

# Boot 2: remount + replay/fsck clean + stress again
run $'

smpstart
mount
cat /mnt/persist.txt
vancfs.stress 4
fsck.vancfs
append /mnt/persist.txt -boot2
cat /mnt/persist.txt
poweroff
' 4
need "vancfs: mounted /mnt from virtio0"
need "vancfs: fsck clean"
need "boot1"
need "vancfs.stress: PASS"
need "boot1-boot2"

# Boot 3: dirty journal replay simulation
run $'

mount
vancfs.debug_dirty
poweroff
' 4
need "vancfs: mounted /mnt from virtio0"
need "vancfs.debug: marked journal dirty (no commit)"

# Boot 4: should replay
run $'

mount
cat /mnt/persist.txt
fsck.vancfs
poweroff
' 4
need "vancfs: dirty journal"
need "vancfs: journal replay OK"
need "boot1-boot2"
need "fsck.vancfs: clean"

if grep -Fq "System halted." "$OUT"; then fail "kernel halted"; fi
echo "VANCFS SMP/journal smoke: PASS"
