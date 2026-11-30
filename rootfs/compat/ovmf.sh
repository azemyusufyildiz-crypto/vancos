#!/bin/bash
# Gercek OVMF firmware ile x64 UEFI boot testi.
# ESP: EFI/BOOT/BOOTX64.EFI + uzantisiz \kernel (gercek kernel.elf).
# Basari olcutu: UEFI loader mesaji + gerçek cekirdegin COM1 "boot OK" mesaji.
set -e
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"

EFI="$ROOT/x64/bootx64.efi"
PAYLOAD="$ROOT/x64/kernel.elf"
[ -f "$EFI" ] && [ -f "$PAYLOAD" ] || {
    echo "ovmf: bootx64.efi veya kernel.elf yok (once build.sh)" >&2
    exit 1
}

QEMU=$(command -v qemu-system-x86_64 || true)
for t in mformat mcopy mmd truncate timeout; do
    command -v "$t" >/dev/null 2>&1 || {
        echo "ovmf: $t bulunamadi, test atlanamadi" >&2
        exit 1
    }
done
[ -n "$QEMU" ] || { echo "ovmf: qemu-system-x86_64 yok" >&2; exit 1; }

CODE="${OVMF_CODE:-}"
if [ -z "$CODE" ]; then
    for p in /data/data/com.termux/files/usr/share/qemu/edk2-x86_64-code.fd \
             /usr/share/OVMF/OVMF_CODE.fd \
             /usr/share/qemu/edk2-x86_64-code.fd; do
        [ -f "$p" ] && { CODE="$p"; break; }
    done
fi
[ -n "$CODE" ] && [ -f "$CODE" ] || {
    echo "ovmf: x86_64 OVMF kodu bulunamadi (OVMF_CODE ile verin)" >&2
    exit 1
}

TMP=$(mktemp -d "${TMPDIR:-/tmp}/vancos-ovmf.XXXXXX")
trap 'rm -rf "$TMP"' EXIT

truncate -s 16M "$TMP/esp.img"
mformat -i "$TMP/esp.img" -c 4 :: >/dev/null
mmd -i "$TMP/esp.img" ::/EFI >/dev/null
mmd -i "$TMP/esp.img" ::/EFI/BOOT >/dev/null
mcopy -i "$TMP/esp.img" "$EFI" ::/EFI/BOOT/BOOTX64.EFI
mcopy -i "$TMP/esp.img" "$PAYLOAD" ::/kernel
truncate -s 128K "$TMP/vars.fd"

echo "== gercek OVMF x64 UEFI boot =="
timeout 45 "$QEMU" -machine pc -m 128 \
    -drive if=pflash,format=raw,readonly=on,file="$CODE" \
    -drive if=pflash,format=raw,file="$TMP/vars.fd" \
    -drive file="$TMP/esp.img",format=raw,if=ide,index=0,media=disk \
    -nographic -monitor none -no-reboot > "$TMP/serial.log" 2>&1 || true

if ! grep -aq 'VancOs: ELF64 yuklendi' "$TMP/serial.log"; then
    echo "ovmf: UEFI ELF yukleme mesaji gelmedi" >&2
    tr -d '\033' < "$TMP/serial.log" | tail -20 >&2
    exit 1
fi
if ! grep -aq 'VancOs x64 kernel: boot OK' "$TMP/serial.log"; then
    echo "ovmf: gercek cekirdek boot mesaji gelmedi" >&2
    tr -d '\033' < "$TMP/serial.log" | tail -30 >&2
    exit 1
fi
grep -aE 'VancOs|GOP' "$TMP/serial.log" | tr -d '\r\033' | head -20
echo "ovmf: gercek firmware UEFI -> ELF -> gercek cekirdek OK"
