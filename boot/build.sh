#!/bin/sh
# boot/build.sh -- bootaa64.efi (PE/COFF ARM64 UEFI uygulamasi) uretir.
set -eu

DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SRC="$DIR/efi_main.c"
OBJ="$DIR/efi_main.o"
EFI="$DIR/bootaa64.efi"
RSP="$DIR/lld-link.rsp"

CC=${CC:-clang}
LLD_LINK=${LLD_LINK:-lld-link}
LD_LLD=${LD_LLD:-ld.lld}

if ! command -v "$CC" >/dev/null 2>&1; then
    echo "hata: clang bulunamadi (CC degiskeniyle verebilirsiniz)" >&2
    exit 1
fi

echo "==> C -> COFF: efi_main.c, elf64.c"
rm -f "$OBJ" "$DIR/elf64.o" "$DIR/elf_jump.o"
"$CC" --target=aarch64-unknown-windows-msvc \
      -ffreestanding -fno-builtin -fno-stack-protector \
      -fno-pic -fno-pie -O2 -Wall -Wextra -Werror \
      -c "$SRC" -o "$OBJ"
"$CC" --target=aarch64-unknown-windows-msvc \
      -ffreestanding -fno-builtin -fno-stack-protector \
      -fno-pic -fno-pie -O2 -Wall -Wextra -Werror \
      -c "$DIR/elf64.c" -o "$DIR/elf64.o"

echo "==> AArch64 assembly -> COFF: elf_jump.S"
"$CC" --target=aarch64-unknown-windows-msvc -c "$DIR/elf_jump.S" \
      -o "$DIR/elf_jump.o"

OBJS="$OBJ $DIR/elf64.o $DIR/elf_jump.o"

echo "==> PE/COFF baglama: $EFI"
rm -f "$EFI"
if command -v "$LLD_LINK" >/dev/null 2>&1; then
    "$LLD_LINK" "@$RSP" "/out:$EFI" $OBJS
elif command -v "$LD_LLD" >/dev/null 2>&1; then
    echo "lld-link yok, ld.lld -m arm64pe kullaniliyor"
    "$LD_LLD" -m arm64pe --subsystem=efi_application --entry=efi_main \
              --image-base=0x400000 -o "$EFI" $OBJS
else
    echo "hata: lld-link ve ld.lld yok; yalnizca COFF uretildi" >&2
    exit 1
fi

# PE/COFF dogrulama: MZ, PE\0\0, Machine=0xAA64, Subsystem=EFI_APPLICATION(10)
check_pe() {
    f=$1
    mz=$(od -An -tx1 -N2 "$f" | tr -d ' \n')
    [ "$mz" = "4d5a" ] || { echo "hata: MZ imzasi yok" >&2; return 1; }

    peoff=$(od -An -tu4 -j60 -N4 "$f" | tr -d ' \n')
    sig=$(od -An -tx1 -j"$peoff" -N4 "$f" | tr -d ' \n')
    [ "$sig" = "50450000" ] || { echo "hata: PE imzasi yok" >&2; return 1; }

    machine=$(od -An -tu2 -j$((peoff + 4)) -N2 "$f" | tr -d ' \n')
    [ "$machine" = "43620" ] || { echo "hata: Machine 0xAA64 degil ($machine)" >&2; return 1; }

    subsystem=$(od -An -tu2 -j$((peoff + 24 + 68)) -N2 "$f" | tr -d ' \n')
    [ "$subsystem" = "10" ] || { echo "hata: Subsystem EFI_APPLICATION degil ($subsystem)" >&2; return 1; }
}

check_pe "$EFI"
echo "==> Dogrulama OK: MZ/PE, Machine=0xAA64, Subsystem=10"
if command -v llvm-readobj >/dev/null 2>&1; then
    llvm-readobj --file-headers "$EFI" | grep -E 'Machine:|Subsystem:|Magic:' || true
fi
echo "URETILDI: $EFI"
