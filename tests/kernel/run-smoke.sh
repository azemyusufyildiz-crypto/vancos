#!/bin/bash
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
rng
virtio
rngreset
spawnuser
spawnuser
sleep 300
ps
execelf /bin/forktest
sleep 400
execelf /bin/spawntest
sleep 400
execelf /bin/exectest
sleep 400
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
set +e
printf '%s\n' "$CMDS" | timeout 55 "$QEMU" -machine virt -cpu cortex-a57 -m 256M -nographic -no-reboot -kernel "$K" -device virtio-rng-device -monitor none -serial stdio > "$OUT" 2>&1
LAST_RC=$?
set -e
vancos_qemu_rc_note "$LAST_RC" "$OUT" || vancos_fail "qemu did not shut down cleanly" "$OUT" "$LAST_RC"

pass(){ echo "PASS: $1"; }
fail(){ vancos_fail "$1" "$OUT" "${LAST_RC:-}"; }
need(){ vancos_need "$1" "$OUT" "${LAST_RC:-}"; }
need "VancOs ARM64 kernel"
need "MMU (EL1):"
need "PMM arena:"
need "syscall test: getpid="
need "syscall test: fork="
need "memtest: OK"
need "mmutest: PASS"
need "mmaptest: PASS"
need "elftest: PASS"
need "virtio-rng 32 bytes:"
need "rngreset: PASS"
grep -Eq "virtio: [1-9][0-9]* IRQs acknowledged" "$OUT" && pass "virtio IRQ ack" || fail "virtio IRQ ack"
need "ELF OK"
need "execelf: spawned pid="
need "forkwait-child"
need "forkwait-parent"
need "forktest ppid=0 status=42"
need "spawn-done"
need "exec: pid="
if grep -Fq "exec-fail" "$OUT"; then fail "exec-fail (exec did not replace image)"; fi
need "per-process TTBR0"
need "User task terminated"
need "VancDisplay (EXPERIMENTAL, not Wayland)"
if grep -Fq "System halted." "$OUT"; then fail "kernel halted"; fi
echo "STAGE01 smoke: PASS"
