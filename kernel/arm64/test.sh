#!/bin/bash
# ARM64 kernel smoke test. Skips gracefully if QEMU missing.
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

TMP="$(mktemp -d /tmp/vancos-arm64-test.XXXXXX)"
OUT="$TMP/out.txt"
trap 'rm -rf "$TMP"' EXIT

echo "== ARM64 kernel smoke test =="
# Boot, send commands, capture serial
( printf 'help\nver\ncpuinfo\nmeminfo\nmmu\nvirtio\npwd\nls\nwm new demo\nwm list\nsyscall\npoweroff\n'; sleep 8 ) | \
  timeout 20 "$QEMU" -machine virt -cpu cortex-a57 -m 256M -nographic -kernel "$K" -serial mon:stdio > "$OUT" 2>&1 || true

for needle in "VancOs ARM64 kernel" "vancos-arm64#" "Commands:" "MMU (EL1)" "virtio" "PL011"; do
    if grep -q "$needle" "$OUT"; then
        echo "OK: $needle"
    else
        echo "MISS: $needle"
        tail -40 "$OUT" || true
        exit 1
    fi
done
echo "ARM64 smoke test: PASS"
