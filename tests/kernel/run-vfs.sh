#!/bin/bash
# VFS smoke test: mounts, /proc, file ops through VFS, snapshot.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
. "$ROOT/tests/kernel/lib.sh"
K="$ROOT/kernel/arm64/kernel.if"
QEMU="${QEMU:-qemu-system-aarch64}"
TMP="$(vancos_tmpdir)" || exit 1
OUT="$TMP/out.txt"
LAST_RC=0
trap 'if [ "${KEEP_LOG:-0}" = 1 ]; then echo "log kept: $OUT"; else rm -rf "$TMP"; fi' EXIT

if ! command -v "$QEMU" >/dev/null 2>&1; then echo "SKIP: qemu missing"; exit 0; fi
(cd "$ROOT/kernel/arm64" && ./build.sh >/dev/null)
dd if=/dev/zero of="$TMP/disk.img" bs=1M count=8 >/dev/null 2>&1

CMDS=$(cat <<'CMD'

mount
ls /
ls /proc
cat /proc/cpuinfo
cat /proc/meminfo
cat /proc/mounts
mkdir /tmp/vfst
write /tmp/vfst/a.txt hello-vfs
cat /tmp/vfst/a.txt
append /tmp/vfst/a.txt world
cat /tmp/vfst/a.txt
stat /tmp/vfst/a.txt
rm /tmp/vfst/a.txt
stat /tmp/vfst/a.txt
fssave
fsload
ls /bin
cat /etc/version
poweroff
CMD
)
set +e
printf '%s\n' "$CMDS" | timeout 45 "$QEMU" -machine virt -cpu cortex-a57 \
    -m 256M -nographic -no-reboot -kernel "$K" \
    -device virtio-blk-device,drive=hd -drive file="$TMP/disk.img",if=none,id=hd,format=raw \
    -monitor none -serial stdio > "$OUT" 2>&1
LAST_RC=$?
set -e
vancos_qemu_rc_note "$LAST_RC" "$OUT" || vancos_fail "qemu did not shut down cleanly" "$OUT" "$LAST_RC"

pass(){ echo "PASS: $1"; }
fail(){ vancos_fail "$1" "$OUT" "${LAST_RC:-}"; }
need(){ vancos_need "$1" "$OUT" "${LAST_RC:-}"; }

need "VancOs ARM64 kernel"
need "/ ramfs"
need "/proc proc"
need "cpuinfo"
need "meminfo"
need "hello-vfs"
need "hello-vfsworld"
need "type: file"
need "stat: not found: /tmp/vfst/a.txt"
need "fssave:"
need "fsload:"
need "helloelf"
need "0.4-arm64-dev"
if grep -Fq "System halted." "$OUT"; then fail "kernel halted"; fi
echo "VFS smoke: PASS"
