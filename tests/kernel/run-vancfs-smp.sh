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
K="$ROOT/kernel/arm64/kernel.if"
QEMU="${QEMU:-qemu-system-aarch64}"
TMP="$(mktemp -d /data/data/com.termux/files/usr/tmp/opencode/vancos-vfs-smp.XXXXXX)"
OUT="$TMP/out.txt"
DISK="$TMP/disk.img"
trap 'rm -rf "$TMP"' EXIT
if ! command -v "$QEMU" >/dev/null 2>&1; then echo "SKIP: qemu missing"; exit 0; fi
(cd "$ROOT/kernel/arm64" && ./build.sh >/dev/null)
dd if=/dev/zero of="$DISK" bs=1M count=8 >/dev/null 2>&1

run(){
    local cmds="$1" cpus="${2:-4}"
    : > "$OUT"
    printf '%s\n' "$cmds" | timeout 90 "$QEMU" -machine virt -cpu cortex-a57 \
        -smp "$cpus" -m 256M -nographic -no-reboot -kernel "$K" \
        -device virtio-blk-device,drive=hd \
        -drive file="$DISK",if=none,id=hd,format=raw \
        -serial mon:stdio > "$OUT" 2>&1 || true
}
pass(){ echo "PASS: $1"; }
fail(){ echo "FAIL: $1"; tail -160 "$OUT"; exit 1; }
need(){ grep -Fq "$1" "$OUT" && pass "$1" || fail "$1"; }
need_n(){ local n; n=$(grep -Fc "$1" "$OUT" || true); [ "$n" -ge "${2:-1}" ] && pass "$1 (x$n)" || fail "$1 (x$n, want >=$2)"; }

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
