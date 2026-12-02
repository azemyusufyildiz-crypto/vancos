#!/bin/bash
# ARM64 kernel smoke test. Skips gracefully if QEMU missing.
# Optional: VANCOS_QEMU_EXTRA="-device virtio-gpu-device -device virtio-rng-device ..."
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
K="$ROOT/kernel/arm64/kernel.elf"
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
( printf 'help\nver\ncpuinfo\nsmpinfo\nmeminfo\nmmu\nvirtio\npwd\nls\nps\npmm\nheap\nspawnuser\nspawn\nsyscall\ngpuinfo\nwm new demo\nwm list\nrng\nnetinfo\nvdinfo\nfssave\nfsload\npoweroff\n'; sleep 12 ) | \
  timeout 30 "$QEMU" -machine virt -cpu cortex-a57 -m 256M -nographic -no-reboot -kernel "$K" "${EXTRA[@]}" -serial mon:stdio > "$OUT" 2>&1 || true

for needle in "VancOs ARM64 kernel" "vancos-arm64#" "Commands:" "MMU (EL1)" "PMM arena" "Virtio-MMIO scan" "PL011"; do
    if grep -q "$needle" "$OUT"; then
        echo "OK: $needle"
    else
        echo "MISS: $needle"
        tail -60 "$OUT" || true
        exit 1
    fi
done
echo "ARM64 smoke test: PASS"
