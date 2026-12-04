#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
K="$ROOT/kernel/arm64/kernel.if"
QEMU="${QEMU:-qemu-system-aarch64}"
TMP="$(mktemp -d /data/data/com.termux/files/usr/tmp/opencode/vancos-vfsd.XXXXXX)"
OUT="$TMP/out.txt"
DISK="$TMP/disk.img"
trap 'rm -rf "$TMP"' EXIT
if ! command -v "$QEMU" >/dev/null 2>&1; then echo "SKIP: qemu missing"; exit 0; fi
(cd "$ROOT/kernel/arm64" && ./build.sh >/dev/null)
dd if=/dev/zero of="$DISK" bs=1M count=8 >/dev/null 2>&1

run(){ local cmds="$1"; : > "$OUT"; ( printf '%s\n' "$cmds"; sleep 18 ) | timeout 50 "$QEMU" -machine virt -cpu cortex-a57 -m 256M -nographic -no-reboot -kernel "$K" -device virtio-blk-device,drive=hd -drive file="$DISK",if=none,id=hd,format=raw -serial mon:stdio > "$OUT" 2>&1 || true; }
pass(){ echo "PASS: $1"; }
fail(){ echo "FAIL: $1"; tail -120 "$OUT"; exit 1; }
need(){ grep -Fq "$1" "$OUT" && pass "$1" || fail "$1"; }

# Boot 1: format + mount + write
run $'

mount
ls /mnt
mkdir /mnt/persist
write /mnt/persist/hello.txt hi-vancfs
cat /mnt/persist/hello.txt
stat /mnt/persist/hello.txt
poweroff
'
need "vancfs: formatted and mounted /mnt"
need "/ type=ramfs"
need "/mnt type=vancfs"
need "hi-vancfs"
need "type: file"

# Boot 2: persistence
run $'

mount
ls /mnt
ls /mnt/persist
cat /mnt/persist/hello.txt
append /mnt/persist/hello.txt -more
cat /mnt/persist/hello.txt
rm /mnt/persist/hello.txt
ls /mnt/persist
poweroff
'
need "vancfs: mounted /mnt from virtio0"
need "persist/"
need "hi-vancfs"
need "hi-vancfs-more"
# ensure after rm the listing section does not show hello.txt
after_rm=$(awk '/^vancos-arm64# rm \/mnt\/persist\/hello.txt$/{found=1} found{print}' "$OUT")
if printf '%s' "$after_rm" | grep -Fq "hello.txt  9"; then fail "hello.txt still listed after rm"; else pass "hello removed from listing"; fi
if grep -Fq "System halted." "$OUT"; then fail "kernel halted"; fi
echo "VANCFS smoke: PASS"
