#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
K="$ROOT/kernel/arm64/kernel.if"
QEMU="${QEMU:-qemu-system-aarch64}"
TMP="$(mktemp -d /data/data/com.termux/files/usr/tmp/opencode/vancos-stage01.XXXXXX)"
OUT="$TMP/out.txt"
trap 'rm -rf "$TMP"' EXIT

if ! command -v "$QEMU" >/dev/null 2>&1; then echo "SKIP: qemu missing"; exit 0; fi
(cd "$ROOT/kernel/arm64" && ./build.sh >/dev/null)

CMDS=$(cat <<'CMD'

help
ver
cpuinfo
mmu
pmm
syscall
memtest
mmutest
mmaptest
elftest
spawnuser
spawnuser
sleep 300
ps
execelf /bin/helloelf
sleep 300
execelf /bin/badread
sleep 300
ps
mmu
vdinfo
poweroff
CMD
)
( printf '%s\n' "$CMDS"; sleep 12 ) | timeout 35 "$QEMU" -machine virt -cpu cortex-a57 -m 256M -nographic -no-reboot -kernel "$K" -serial mon:stdio > "$OUT" 2>&1 || true

pass(){ echo "PASS: $1"; }
fail(){ echo "FAIL: $1"; tail -80 "$OUT"; exit 1; }
need(){ grep -Fq "$1" "$OUT" && pass "$1" || fail "$1"; }
need "VancOs ARM64 kernel"
need "MMU (EL1):"
need "PMM arena:"
need "syscall test: getpid="
need "syscall test: fork="
need "memtest: OK"
need "mmutest: PASS"
need "mmaptest: PASS"
need "elftest: PASS"
need "ELF OK"
need "execelf: spawned pid="
need "per-process TTBR0"
need "User task terminated"
need "VancDisplay (EXPERIMENTAL, not Wayland)"
if grep -Fq "System halted." "$OUT"; then fail "kernel halted"; fi
echo "STAGE01 smoke: PASS"
