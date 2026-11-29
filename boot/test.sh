#!/bin/bash
# UEFI ELF yukleyici dogrulamasi: ayni kaynak kod AArch64 ve x86_64 ELF'leri
# uzerinde host testi + uretilen PE'lerde yukleyici mesajinin bulunmasi.
set -e
cd "$(dirname "$0")"

CC=${CC:-clang}
ELF=${1:-../generic/bios}

echo "== elf64.c host testi (A: AArch64 ELF) =="
$CC -O2 -Wall -Wextra -Werror -o test_elf_loader test_elf_loader.c elf64.c
./test_elf_loader "$ELF"

echo "== elf64.c host testi (B: x86_64 ELF) =="
../kernel/x64/efi_build.sh >/dev/null
$CC -O2 -Wall -Wextra -Werror -DUCA_ELF_MACHINE=62 \
    -o test_elf_loader_x64 test_elf_loader.c elf64.c
./test_elf_loader_x64 ../kernel/x64/uefi64.elf

echo "== PE/COFF yukleyici baglantisi =="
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
if ! python3 -c '
import sys
d = open(sys.argv[1], "rb").read()
s = "ELF64 yuklendi".encode("utf-16le")
sys.exit(0 if s in d and len(d) > 2048 else 1)' ../kernel/x64/bootx64.efi; then
    echo "boot: bootx64.efi yukleyici mesaji/buyuklugu dogrulanamadi" >&2
    exit 1
fi

echo "elf64: UEFI loader build + A/B host test OK"
