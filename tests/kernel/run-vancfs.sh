#!/bin/bash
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
    printf '%s\n' "$cmds" | timeout 50 "$QEMU" -machine virt -cpu cortex-a57 -m 256M -nographic -no-reboot -kernel "$K" -device virtio-blk-device,drive=hd -drive file="$DISK",if=none,id=hd,format=raw -monitor none -serial stdio > "$OUT" 2>&1
    LAST_RC=$?
    set -e
    vancos_qemu_rc_note "$LAST_RC" "$OUT" || vancos_fail "qemu did not shut down cleanly" "$OUT" "$LAST_RC"
}
pass(){ echo "PASS: $1"; }
fail(){ vancos_fail "$1" "$OUT" "${LAST_RC:-}"; }
need(){ vancos_need "$1" "$OUT" "${LAST_RC:-}"; }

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
# Boot 3: force a journal commit target-write failure. The operation must
# report failure, but the journal must stay dirty: clearing it here would
# silently drop the staged metadata.
run $'

mount
vancfs.debug_failcommit
write /mnt/fail.txt staged
poweroff
'
need "vancfs.debug: fail next commit"
need "write: failed"

# Boot 4: the failed commit must be replayed from the still-dirty journal.
# The staged create transaction only reaches the disk through that replay,
# so the file existing now proves the journal was not discarded.
run $'

mount
stat /mnt/fail.txt
fsck.vancfs
poweroff
'
need "vancfs: dirty journal"
need "vancfs: journal replay OK"
need "name: /mnt/fail.txt"
need "type: file"
need "fsck.vancfs: clean"

if grep -Fq "System halted." "$OUT"; then fail "kernel halted"; fi
echo "VANCFS smoke: PASS"
