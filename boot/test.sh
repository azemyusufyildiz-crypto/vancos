#!/bin/bash
# ARM UEFI ELF yukleyici dogrulamasi.
# x64/hybrid boot testleri ayri vancos-x64 agacinda tutulur.
set -e
cd "$(dirname "$0")"

CC=${CC:-clang}
ELF=${1:-../generic/bios}

echo "== elf64.c host testi (AArch64 ELF) =="
$CC -O2 -Wall -Wextra -Werror -o test_elf_loader test_elf_loader.c elf64.c
./test_elf_loader "$ELF"

echo "== PE/COFF yukleyici baglantisi (bootaa64.efi) =="
./build.sh >/dev/null
if ! llvm-nm elf64.o 2>/dev/null | grep -q 'uca_elf64_load'; then
    echo "boot: uca_elf64_load elf64.o icinde yok" >&2
    exit 1
fi
if ! llvm-nm elf_jump.o 2>/dev/null | grep -q 'uefi_jump_to_elf'; then
    echo "boot: uefi_jump_to_elf elf_jump.o icinde yok" >&2
    exit 1
fi
if ! python3 -c '
import sys
d = open("bootaa64.efi", "rb").read()
s = "ELF64 yuklendi".encode("utf-16le")
sys.exit(0 if s in d else 1)'; then
    echo "boot: ELF yukleyici mesaji (UTF-16) PE icinde yok" >&2
    exit 1
fi
if [ "$(stat -c %s bootaa64.efi)" -le 2048 ]; then
    echo "boot: PE buyumedigi icin yukleyici baglanmamis" >&2
    exit 1
fi

echo "elf64: ARM UEFI loader build + host test OK"
