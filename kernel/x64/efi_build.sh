#!/bin/sh
# bootx64.efi -- PE/COFF x86_64 UEFI uygulamasi (ikiz B'nin UEFI girisi).
set -eu

DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SRC="$DIR/efi_main.c"
OBJ="$DIR/efi_main.o"
EFI="$DIR/bootx64.efi"
RSP="$DIR/lld-link.rsp"

CC=${CC:-clang}
LLD_LINK=${LLD_LINK:-lld-link}
LD_LLD=${LD_LLD:-ld.lld}

echo "==> C -> COFF (x86_64): $SRC"
rm -f "$OBJ"
"$CC" --target=x86_64-unknown-windows-msvc \
      -ffreestanding -fno-builtin -fno-stack-protector \
      -fno-pic -fno-pie -O2 -Wall -Wextra -Werror \
      -c "$SRC" -o "$OBJ"

echo "==> PE/COFF baglama: $EFI"
rm -f "$EFI"
if command -v "$LLD_LINK" >/dev/null 2>&1; then
    "$LLD_LINK" "@$RSP" "/out:$EFI" "$OBJ"
elif command -v "$LD_LLD" >/dev/null 2>&1; then
    echo "lld-link yok, ld.lld -m i386pep kullaniliyor"
    "$LD_LLD" -m i386pep --subsystem=efi_application --entry=efi_main \
              --image-base=0x400000 -o "$EFI" "$OBJ"
else
    echo "hata: lld-link ve ld.lld yok" >&2
    exit 1
fi

# PE dogrulama: MZ, PE\0\0, Machine=0x8664, Subsystem=EFI_APPLICATION(10)
mz=$(od -An -tx1 -N2 "$EFI" | tr -d ' \n')
[ "$mz" = "4d5a" ] || { echo "hata: MZ imzasi yok" >&2; exit 1; }
peoff=$(od -An -tu4 -j60 -N4 "$EFI" | tr -d ' \n')
sig=$(od -An -tx1 -j"$peoff" -N4 "$EFI" | tr -d ' \n')
[ "$sig" = "50450000" ] || { echo "hata: PE imzasi yok" >&2; exit 1; }
machine=$(od -An -tu2 -j$((peoff + 4)) -N2 "$EFI" | tr -d ' \n')
[ "$machine" = "34404" ] || { echo "hata: Machine 0x8664 degil ($machine)" >&2; exit 1; }
subsystem=$(od -An -tu2 -j$((peoff + 24 + 68)) -N2 "$EFI" | tr -d ' \n')
[ "$subsystem" = "10" ] || { echo "hata: Subsystem EFI_APPLICATION degil ($subsystem)" >&2; exit 1; }

echo "==> Dogrulama OK: MZ/PE, Machine=0x8664, Subsystem=10"
if command -v llvm-readobj >/dev/null 2>&1; then
    llvm-readobj --file-headers "$EFI" | grep -E 'Machine:|Subsystem:|Magic:' || true
fi
echo "URETILDI: $EFI"
