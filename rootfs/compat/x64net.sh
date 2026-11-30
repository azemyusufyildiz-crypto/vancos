#!/bin/bash
# PCI + NE2000 ISA + ARP + IPv4 + UDP dogrulama (QEMU user-mode ag).
set -e
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
KERNEL="$ROOT/x64/kernel.elf"
[ -f "$KERNEL" ] || { echo "x64net: kernel.elf yok (once build.sh)" >&2; exit 1; }
command -v qemu-system-x86_64 >/dev/null 2>&1 || {
    echo "x64net: qemu-system-x86_64 yok" >&2; exit 1; }
command -v python3 >/dev/null 2>&1 || {
    echo "x64net: python3 yok" >&2; exit 1; }

TMP=$(mktemp -d "${TMPDIR:-/tmp}/vancos-x64net.XXXXXX")
PYPID=""
QPID=""
cleanup() {
    [ -n "$QPID" ] && kill "$QPID" 2>/dev/null || true
    [ -n "$PYPID" ] && kill "$PYPID" 2>/dev/null || true
    rm -rf "$TMP"
}
trap cleanup EXIT

echo "== PCI + NE2000 ISA + ARP/IPv4/UDP =="
python3 "$ROOT/compat/x64net.py" 9997 > "$TMP/udp.log" 2>&1 &
PYPID=$!

timeout 30 qemu-system-x86_64 -kernel "$KERNEL" -m 128 \
    -display none -serial "file:$TMP/serial.log" -monitor none \
    -no-reboot \
    -netdev socket,id=n1,listen=127.0.0.1:9997 \
    -device ne2k_isa,netdev=n1,iobase=0x300,irq=10,mac=52:54:00:12:34:56 > "$TMP/qemu.log" 2>&1 \
    || true

cat "$TMP/udp.log"
grep -aE 'PCI OK|NET OK|NET BAD|NET: NIC|TCP OK|TCP BAD|NETDBG' "$TMP/serial.log" \
    | tr -d '\r\033' | head -10

if [ ! -f "$TMP/serial.log" ]; then
    echo "x64net: QEMU seri logu yok" >&2
    cat "$TMP/qemu.log" >&2
    exit 1
fi
if ! grep -aq 'NET OK: NE2000 ISA' "$TMP/serial.log"; then
    echo "x64net: NIC baslatilmadi" >&2
    cat "$TMP/qemu.log" >&2
    exit 1
fi
if ! grep -aq 'NET OK: UDP ping/pong + TCP connect/echo' "$TMP/serial.log"; then
    echo "x64net: UDP/TCP ping-pong dogrulanmadi" >&2
    tr -d '\r\033' < "$TMP/qemu.log" | tail -20 >&2
    exit 1
fi
if ! grep -aq 'USER TCP OK' "$TMP/serial.log"; then
    echo "x64net: socket ABI user testi dogrulanmadi" >&2
    tr -d '\r\033' < "$TMP/serial.log" | tail -25 >&2
    exit 1
fi
echo "x64net: PCI/NE2000/ARP/IPv4/UDP/TCP + socket ABI OK"
