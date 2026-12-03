#!/bin/bash
# ARM64 kernel smoke test. Skips gracefully if QEMU missing.
# Optional: VANCOS_QEMU_EXTRA="-device virtio-gpu-device -device virtio-rng-device ..."
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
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

TMP="$(mktemp -d /data/data/com.termux/files/usr/tmp/opencode/vancos-arm64-test.XXXXXX)"
OUT="$TMP/out.txt"
trap 'rm -rf "$TMP"' EXIT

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
timeout 50 "$QEMU" -machine virt -cpu cortex-a57 -m 256M -nographic -no-reboot \
    -kernel "$K" -device virtio-rng-device "${EXTRA[@]}" -serial mon:stdio \
    < <(printf '%s\n' "$CMDS"; sleep 18) > "$OUT" 2>&1
rc=$?
set -e
if [ "$rc" -ne 0 ] && [ "$rc" -ne 124 ]; then
    echo "FAIL: qemu exited with status $rc"
    tail -80 "$OUT" || true
    exit 1
fi

for needle in "VancOs ARM64 kernel" "vancos-arm64#" "Commands:" "MMU (EL1)" \
              "PMM arena" "Virtio-MMIO scan" "PL011" "memtest: OK" \
              "mmutest: PASS" "mmaptest: PASS" "elftest: PASS" \
              "virtio-rng 32 bytes:" "rngreset: PASS" \
              "forkwait-child" "forkwait-parent" "forktest ppid=0 status=42" \
              "spawn-done" "exec: pid="; do
    if grep -Fq "$needle" "$OUT"; then
        echo "OK: $needle"
    else
        echo "MISS: $needle"
        tail -80 "$OUT" || true
        exit 1
    fi
done
if ! grep -Eq "virtio: [1-9][0-9]* IRQs acknowledged" "$OUT"; then
    echo "FAIL: virtio IRQ not acknowledged"
    tail -80 "$OUT" || true
    exit 1
fi
if grep -Fq "exec-fail" "$OUT"; then
    echo "FAIL: exec did not replace the image"
    tail -80 "$OUT" || true
    exit 1
fi
if grep -Fq "System halted." "$OUT"; then
    echo "FAIL: kernel halted"
    tail -80 "$OUT" || true
    exit 1
fi
echo "ARM64 smoke test: PASS"
