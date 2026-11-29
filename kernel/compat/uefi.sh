#!/bin/bash
# İki UEFI girişini de doğrular: bootaa64.efi (A) ve bootx64.efi (B).
# Kaynak dizinde de, rootfs kopyasında da çalışır.
set -e
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"

bul() {
    for p in "$ROOT/efi/$1" "$ROOT/../boot/$1" "$ROOT/x64/$1" "$ROOT/compat/$1"; do
        if [ -f "$p" ]; then echo "$p"; return 0; fi
    done
    return 1
}

a=$(bul bootaa64.efi) || { echo "uefi: bootaa64.efi bulunamadi" >&2; exit 1; }
b=$(bul bootx64.efi)   || { echo "uefi: bootx64.efi bulunamadi" >&2; exit 1; }

for efi in "$a" "$b"; do
    mz=$(od -An -tx1 -N2 "$efi" | tr -d ' \n')
    peoff=$(od -An -tu4 -j60 -N4 "$efi" | tr -d ' \n')
    sig=$(od -An -tx1 -j"$peoff" -N4 "$efi" | tr -d ' \n')
    mach=$(od -An -tu2 -j$((peoff + 4)) -N2 "$efi" | tr -d ' \n')
    sub=$(od -An -tu2 -j$((peoff + 24 + 68)) -N2 "$efi" | tr -d ' \n')
    [ "$mz" = "4d5a" ] && [ "$sig" = "50450000" ] || {
        echo "uefi: PE/COFF imzasi yok: $efi" >&2; exit 1;
    }
    printf '%s: MZ/PE OK, Machine=0x%04x, Subsystem=%s\n' \
        "$(basename "$efi")" "$mach" "$sub"
done
