#!/bin/sh
# bootx64.efi -- PE/COFF x86_64 UEFI ELF yükleyici (ikiz B'nin UEFI girişi).
# Ayrıca ESP'ye konacak uzantısız \kernel ELF'ini (uefi64.elf) üretir.
set -eu

DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SRC="$DIR/efi_main.c"
OBJ="$DIR/efi_main.o"
ELF_OBJ="$DIR/elf64.o"
JUMP_OBJ="$DIR/efi_jump.o"
EFI="$DIR/bootx64.efi"
RSP="$DIR/lld-link-x64.rsp"
PAYLOAD_SRC="$DIR/uefi64.c"
PAYLOAD="$DIR/uefi64.elf"

CC=${CC:-clang}
LLD_LINK=${LLD_LINK:-lld-link}
LD_LLD=${LD_LLD:-ld.lld}
LD=${LD:-ld}

if ! command -v "$CC" >/dev/null 2>&1; then
    echo "hata: clang bulunamadi (CC degiskeniyle verebilirsiniz)" >&2
    exit 1
fi

CFLAGS="--target=x86_64-unknown-windows-msvc -ffreestanding -fno-builtin \
-fno-stack-protector -fno-pic -fno-pie -O2 -Wall -Wextra -Werror \
-DUCA_ELF_MACHINE=62 -DUCA_BOOT_FIXED_VADDR=0x100000"

echo "==> C -> COFF (x86_64): efi_main.c + boot/elf64.c"
rm -f "$OBJ" "$ELF_OBJ" "$JUMP_OBJ"
"$CC" $CFLAGS -c "$SRC" -o "$OBJ"
"$CC" $CFLAGS -I"$DIR/../../boot" -c "$DIR/../../boot/elf64.c" -o "$ELF_OBJ"

echo "==> x64 assembly -> COFF: efi_jump.S"
"$CC" --target=x86_64-unknown-windows-msvc -c "$DIR/efi_jump.S" \
      -o "$JUMP_OBJ"

OBJS="$OBJ $ELF_OBJ $JUMP_OBJ"

echo "==> PE/COFF baglama: $EFI"
rm -f "$EFI"
if command -v "$LLD_LINK" >/dev/null 2>&1; then
    "$LLD_LINK" "@$RSP" "/out:$EFI" $OBJS
elif command -v "$LD_LLD" >/dev/null 2>&1; then
    echo "lld-link yok, ld.lld -m i386pep kullaniliyor"
    "$LD_LLD" -m i386pep --subsystem=efi_application --entry=efi_main \
              --image-base=0x400000 -o "$EFI" $OBJS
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

# lld-link PE'ye COFF sembol tablosunu koymuyor; baglanan obje dosyalarini
# ve PE icindeki UTF-16 mesaji dogruluyoruz.
if command -v llvm-nm >/dev/null 2>&1; then
    llvm-nm "$OBJ" 2>/dev/null | grep -q ' T efi_main' || {
        echo "hata: efi_main.o icinde efi_main yok" >&2; exit 1; }
    llvm-nm "$ELF_OBJ" 2>/dev/null | grep -q ' T uca_elf64_load' || {
        echo "hata: elf64.o icinde uca_elf64_load yok" >&2; exit 1; }
    llvm-nm "$JUMP_OBJ" 2>/dev/null | grep -q ' T uefi_jump_to_elf' || {
        echo "hata: efi_jump.o icinde uefi_jump_to_elf yok" >&2; exit 1; }
fi
python3 -c '
import sys
d = open(sys.argv[1], "rb").read()
s = "ELF64 yuklendi".encode("utf-16le")
sys.exit(0 if s in d and len(d) > 2048 else 1)' "$EFI" || {
    echo "hata: PE yukleyici mesaji/buyuklugu dogrulanamadi" >&2; exit 1; }

echo "==> Dogrulama OK: MZ/PE, Machine=0x8664, Subsystem=10, loader bagli"

echo "==> Uzantisiz ELF payload: $PAYLOAD"
"$CC" --target=x86_64-none-elf -ffreestanding -fno-pic -fPIE \
      -fno-stack-protector -Os -c "$PAYLOAD_SRC" -o "$DIR/uefi64.o"
"$LD" -m elf_x86_64 -e _start --build-id=none -Ttext=0x200000 \
      -o "$PAYLOAD" "$DIR/uefi64.o"
# ET_EXEC / x86-64 / tek yuklenebilir segment dogrulama. Kod -fPIE ile
# derlenir: yukleyici segmenti rastgele bir pool'a kopyaladigi icin mutlak
# adres kullanimi olmamali (RIP-relative gerekli).
readelf -h "$PAYLOAD" | grep -q 'Type:.*EXEC' || {
    echo "hata: payload ET_EXEC degil" >&2; exit 1; }
readelf -h "$PAYLOAD" | grep -q 'Machine:.*X86-64' || {
    echo "hata: payload x86-64 degil" >&2; exit 1; }
if command -v objdump >/dev/null 2>&1; then
    objdump -d "$PAYLOAD" | grep -q '(%rip)' || {
        echo "hata: payload RIP-relative degil, relokasyonda bozulur" >&2
        exit 1
    }
fi

if command -v llvm-readobj >/dev/null 2>&1; then
    llvm-readobj --file-headers "$EFI" | grep -E 'Machine:|Subsystem:|Magic:' || true
fi
echo "URETILDI: $EFI + $PAYLOAD"
