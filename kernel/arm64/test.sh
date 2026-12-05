#!/bin/bash
# ARM64 kernel smoke test. Skips gracefully if QEMU missing.
# Optional: VANCOS_QEMU_EXTRA="-device virtio-gpu-device -device virtio-rng-device ..."
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
. "$ROOT/tests/kernel/lib.sh"
K="$ROOT/kernel/arm64/kernel.if"
QEMU="${QEMU:-qemu-system-aarch64}"

if ! command -v "$QEMU" >/dev/null 2>&1; then
    echo "SKIP: $QEMU not found (ARM64 kernel smoke test)"
    exit 0
fi
if [ ! -f "$K" ]; then
    echo "Building kernel..."
    (cd "$ROOT/kernel/arm64" && ./build.sh)
fi

TMP="$(vancos_tmpdir)" || exit 1
OUT="$TMP/out.txt"
LAST_RC=0
trap 'if [ "${KEEP_LOG:-0}" = 1 ]; then echo "log kept: $OUT"; else rm -rf "$TMP"; fi' EXIT

EXTRA=()
if [ -n "${VANCOS_QEMU_EXTRA:-}" ]; then
    read -ra EXTRA <<< "$VANCOS_QEMU_EXTRA"
fi

echo "== ARM64 kernel smoke test =="
CMDS=$(cat <<'CMD'

help
ver
cpuinfo
smpinfo
meminfo
mmu
virtio
pwd
ls
ps
pmm
heap
memtest
mmutest
mmaptest
elftest
spawnuser
spawn
syscall
execelf /bin/forktest
sleep 400
execelf /bin/spawntest
sleep 400
execelf /bin/exectest
sleep 400
ps
gpuinfo
wm new demo
wm list
rng
virtio
rngreset
virtio
netinfo
vdinfo
fssave
fsload
poweroff
CMD
)
set +e
printf '%s\n' "$CMDS" | timeout 50 "$QEMU" -machine virt -cpu cortex-a57 -m 256M -nographic -no-reboot \
    -kernel "$K" -device virtio-rng-device "${EXTRA[@]}" -monitor none -serial stdio > "$OUT" 2>&1
LAST_RC=$?
set -e
vancos_qemu_rc_note "$LAST_RC" "$OUT" || vancos_fail "qemu did not shut down cleanly" "$OUT" "$LAST_RC"

for needle in "VancOs ARM64 kernel" "vancos-arm64#" "Commands:" "MMU (EL1)" \
              "PMM arena" "Virtio-MMIO scan" "PL011" "memtest: OK" \
              "mmutest: PASS" "mmaptest: PASS" "elftest: PASS" \
              "virtio-rng 32 bytes:" "rngreset: PASS" \
              "forkwait-child" "forkwait-parent" "forktest ppid=0 status=42" \
              "spawn-done" "exec: pid="; do
    if grep -Fq "$needle" "$OUT"; then
        echo "OK: $needle"
    else
        vancos_fail "missing expected output: $needle" "$OUT" "$LAST_RC"
    fi
done
if ! grep -Eq "virtio: [1-9][0-9]* IRQs acknowledged" "$OUT"; then
    vancos_fail "virtio IRQ not acknowledged" "$OUT" "$LAST_RC"
fi
if grep -Fq "exec-fail" "$OUT"; then
    vancos_fail "exec did not replace the image" "$OUT" "$LAST_RC"
fi
if grep -Fq "System halted." "$OUT"; then
    vancos_fail "kernel halted" "$OUT" "$LAST_RC"
fi
echo "ARM64 smoke test: PASS"
