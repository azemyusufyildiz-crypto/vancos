#!/bin/bash
# Heavy SMP + VancFS v3 journal/fsck smoke.
#
# Covers:
#   - 4-CPU boot, concurrent VFS/VancFS stress workers (twice)
#   - reboot persistence and append
#   - dirty-journal replay
#   - metadata corruption injection: dangling dirent + orphan inode
#   - fsck repair, lost+found reconnection, idempotent second fsck
#   - primary superblock loss and backup-superblock recovery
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
    local cmds="$1" cpus="${2:-4}"
    : > "$OUT"
    set +e
    printf '%s\n' "$cmds" | timeout 90 "$QEMU" -machine virt -cpu cortex-a57 \
        -smp "$cpus" -m 256M -nographic -no-reboot -kernel "$K" \
        -device virtio-blk-device,drive=hd \
        -drive file="$DISK",if=none,id=hd,format=raw \
        -monitor none -serial stdio > "$OUT" 2>&1
    LAST_RC=$?
    set -e
    vancos_qemu_rc_note "$LAST_RC" "$OUT" || vancos_fail "qemu did not shut down cleanly" "$OUT" "$LAST_RC"
}
pass(){ echo "PASS: $1"; }
fail(){ vancos_fail "$1" "$OUT" "${LAST_RC:-}"; }
need(){ vancos_need "$1" "$OUT" "${LAST_RC:-}"; }
need_n(){ vancos_need_n "$1" "$OUT" "${2:-1}" "${LAST_RC:-}"; }

# Boot 1: format + SMP up + two heavy stress rounds + clean fsck + persistence.
run $'
smpstart
smpinfo
mount
vancfs.stress 4
vancfs.stress 4
fsck.vancfs
write /mnt/persist.txt boot1
write /mnt/victim.txt victim-content
cat /mnt/persist.txt
poweroff
'
need "vancfs: formatted and mounted /mnt"
need "SMP online mask: 0x000000000000000f"
need "vancfs.stress: spawning 4 workers"
need_n "vancfs.stress: PASS" 2
need "vancfs.stress: fsck=CLEAN (0)"
need "fsck.vancfs: clean"
need "boot1"

# Boot 2: persistence + another stress round + append.
run $'
smpstart
mount
cat /mnt/persist.txt
vancfs.stress 4
append /mnt/persist.txt -boot2
cat /mnt/persist.txt
poweroff
'
need "vancfs: mounted /mnt from virtio0"
need "vancfs: fsck clean"
need "boot1"
need "vancfs.stress: PASS"
need "boot1-boot2"

# Boot 3: simulate an interrupted transaction (dirty journal, no commit).
run $'
mount
vancfs.debug_dirty
poweroff
'
need "vancfs.debug: marked journal dirty (no commit)"

# Boot 4: mount must replay the journal and stay consistent.
run $'
mount
cat /mnt/persist.txt
fsck.vancfs
poweroff
'
need "vancfs: dirty journal"
need "vancfs: journal replay OK"
need "boot1-boot2"
need "fsck.vancfs: clean"

# Boot 5: corrupt one dirent and create an orphan inode+block.
run $'
mount
vancfs.debug_corrupt
poweroff
'
need "vancfs.debug: corrupted dirent + orphan inode"

# Boot 6: fsck must repair, reconnect victims to lost+found, keep persist.txt.
run $'
mount
cat /mnt/persist.txt
ls /mnt/lost+found
fsck.vancfs
poweroff
'
need "vancfs: fsck repaired/issues="
need "boot1-boot2"
need "orphan"
need "fsck.vancfs: clean"

# Boot 7: destroy the primary superblock, keep the backup.
run $'
mount
vancfs.debug_badsb
poweroff
'
need "vancfs.debug: primary superblock zeroed (backup kept)"

# Boot 8: mount must recover from the backup superblock.
run $'
mount
cat /mnt/persist.txt
fsck.vancfs
poweroff
'
need "vancfs: primary superblock bad, trying backup"
need "vancfs: backup superblock used"
need "boot1-boot2"
need "fsck.vancfs: clean"

# Boot 9: final clean mount after all repairs.
run $'
mount
cat /mnt/persist.txt
poweroff
'
need "vancfs: fsck clean"
need "boot1-boot2"

if grep -Fq "System halted." "$OUT"; then fail "kernel halted"; fi
echo "VANCFS heavy SMP/journal/fsck smoke: PASS"
