#!/bin/bash
# SB16 DSP + ISA DMA5 16-bit PCM dogrulama (QEMU wav kaydi).
set -e
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
KERNEL="$ROOT/x64/kernel.elf"
[ -f "$KERNEL" ] || { echo "x64audio: kernel.elf yok (once build.sh)" >&2; exit 1; }
command -v qemu-system-x86_64 >/dev/null 2>&1 || {
    echo "x64audio: qemu-system-x86_64 yok" >&2; exit 1; }
command -v python3 >/dev/null 2>&1 || {
    echo "x64audio: python3 yok" >&2; exit 1; }

TMP=$(mktemp -d "${TMPDIR:-/tmp}/vancos-x64audio.XXXXXX")
QPID=""
cleanup() {
    [ -n "$QPID" ] && kill "$QPID" 2>/dev/null || true
    rm -rf "$TMP"
}
trap cleanup EXIT

echo "== SB16 PCM + DMA5 + IRQ5 =="
timeout 20 qemu-system-x86_64 -kernel "$KERNEL" -m 128 \
    -display none -serial "file:$TMP/serial.log" \
    -monitor "unix:$TMP/mon.sock,server=on,wait=off" -no-reboot \
    -audiodev wav,id=a1,path="$TMP/out.wav" \
    -device sb16,iobase=0x220,irq=5,dma=1,dma16=5,audiodev=a1 \
    > "$TMP/qemu.log" 2>&1 &
QPID=$!

# QEMU wav cikisini kapatmak icin once boot'un PCM'yi kuyruga almasini bekle.
for _ in $(seq 1 100); do
    if grep -aq 'AUDIO OK: SB16 DMA5 16-bit PCM queued' "$TMP/serial.log" 2>/dev/null; then
        break
    fi
    sleep 0.1
done
python3 - "$TMP/mon.sock" <<'EOF' || true
import socket, sys, time
p = sys.argv[1]
s = socket.socket(socket.AF_UNIX)
for _ in range(50):
    try:
        s.connect(p)
        break
    except OSError:
        time.sleep(0.1)
s.sendall(b"quit\n")
EOF
wait "$QPID" || true
QPID=""

if [ ! -f "$TMP/serial.log" ]; then
    echo "x64audio: QEMU seri logu yok" >&2
    cat "$TMP/qemu.log" >&2
    exit 1
fi
tr -d '\r\033' < "$TMP/serial.log" | grep -E 'AUDIO|DRIVERS' | head -10
if ! grep -aq 'AUDIO OK: SB16 DSP' "$TMP/serial.log" ||
   ! grep -aq 'AUDIO OK: SB16 DMA5 16-bit PCM queued' "$TMP/serial.log"; then
    echo "x64audio: DSP/DMA programlanamadi" >&2
    cat "$TMP/qemu.log" >&2
    exit 1
fi

# QEMU wav basligindaki RIFF uzunluklari bu surumde 0 kalabiliyor;
# 44 baytlik baslik sonrasi gercek PCM verisini kontrol et.
python3 - "$TMP/out.wav" <<'EOF'
import sys
p = sys.argv[1]
try:
    d = open(p, "rb").read()[44:]
except OSError as e:
    print("x64audio: wav dosyasi yok:", e, file=sys.stderr)
    raise SystemExit(1)
nonzero = sum(1 for b in d if b)
print("x64audio: PCM bytes=%d nonzero=%d" % (len(d), nonzero))
if len(d) < 2048 or nonzero < 100:
    print("x64audio: PCM verisi bos", file=sys.stderr)
    raise SystemExit(1)
EOF
echo "x64audio: SB16 DSP/DMA5 16-bit PCM OK"
