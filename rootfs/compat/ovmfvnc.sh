#!/bin/bash
# Gercek OVMF + UEFI GOP framebuffer testi: VGA std + VNC uzerinden
# 1024x768x32 modunu ve cekirdegin cizdigi renk bloklarini dogrular.
set -e
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"

EFI="$ROOT/x64/bootx64.efi"
PAYLOAD="$ROOT/x64/kernel.elf"
[ -f "$EFI" ] && [ -f "$PAYLOAD" ] || {
    echo "ovmfvnc: bootx64.efi veya kernel.elf yok (once build.sh)" >&2
    exit 1
}

QEMU=$(command -v qemu-system-x86_64 || true)
for t in mformat mcopy mmd truncate timeout python3; do
    command -v "$t" >/dev/null 2>&1 || {
        echo "ovmfvnc: $t bulunamadi" >&2
        exit 1
    }
done
[ -n "$QEMU" ] || { echo "ovmfvnc: qemu-system-x86_64 yok" >&2; exit 1; }

CODE="${OVMF_CODE:-}"
if [ -z "$CODE" ]; then
    for p in /data/data/com.termux/files/usr/share/qemu/edk2-x86_64-code.fd \
             /usr/share/OVMF/OVMF_CODE.fd \
             /usr/share/qemu/edk2-x86_64-code.fd; do
        [ -f "$p" ] && { CODE="$p"; break; }
    done
fi
[ -n "$CODE" ] && [ -f "$CODE" ] || {
    echo "ovmfvnc: x86_64 OVMF kodu bulunamadi (OVMF_CODE ile verin)" >&2
    exit 1
}

TMP=$(mktemp -d "${TMPDIR:-/tmp}/vancos-ovmfvnc.XXXXXX")
QPID=""
cleanup() {
    [ -n "$QPID" ] && kill "$QPID" 2>/dev/null || true
    rm -rf "$TMP"
}
trap cleanup EXIT

truncate -s 16M "$TMP/esp.img"
mformat -i "$TMP/esp.img" -c 4 :: >/dev/null
mmd -i "$TMP/esp.img" ::/EFI >/dev/null
mmd -i "$TMP/esp.img" ::/EFI/BOOT >/dev/null
mcopy -i "$TMP/esp.img" "$EFI" ::/EFI/BOOT/BOOTX64.EFI
mcopy -i "$TMP/esp.img" "$PAYLOAD" ::/kernel
truncate -s 128K "$TMP/vars.fd"

echo "== gercek OVMF x64 UEFI GOP + VNC =="
"$QEMU" -machine pc -m 128 -vga std -display none \
    -drive if=pflash,format=raw,readonly=on,file="$CODE" \
    -drive if=pflash,format=raw,file="$TMP/vars.fd" \
    -drive file="$TMP/esp.img",format=raw,if=ide,index=0,media=disk \
    -serial "file:$TMP/serial.log" -monitor none \
    -vnc 127.0.0.1:1 > "$TMP/qemu.log" 2>&1 &
QPID=$!

ok=0
for _ in $(seq 1 100); do
    if grep -aq 'VancOs x64 kernel: boot OK' "$TMP/serial.log" 2>/dev/null; then
        ok=1
        break
    fi
    sleep 0.2
done
if [ "$ok" -ne 1 ]; then
    echo "ovmfvnc: cekirdek boot mesaji gelmedi" >&2
    tr -d '\033' < "$TMP/serial.log" 2>/dev/null | tail -20 >&2
    exit 1
fi
grep -aE 'VancOs|GOP|FB OK|FB BAD|DRIVERS' "$TMP/serial.log" \
    | tr -d '\r\033' | tail -20
if ! grep -aq 'FB OK: GOP framebuffer aktif' "$TMP/serial.log"; then
    echo "ovmfvnc: cekirdek GOP framebuffer readback bildirmdi" >&2
    exit 1
fi
python3 "$ROOT/compat/ovmfvnc.py" 5901
echo "ovmfvnc: UEFI GOP gercek framebuffer OK"
