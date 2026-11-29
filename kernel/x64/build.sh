#!/bin/bash
# Cekirdek B (x86_64) - ARM64 host uzerinde cross-derleme.
# Cikti: uzantisiz ELF64 x86_64 kernel.elf (PVH -> long mode -> ring3).
set -e
cd "$(dirname "$0")"

CC="clang --target=x86_64-none-elf -ffreestanding -fno-pic -fno-pie -fno-stack-protector -Wall -Wextra"

echo "== kernel.o / ramfs.o (ARM üzerinden x64) =="
$CC -c kernel.c -o kernel.o
$CC -c ramfs.c -o ramfs.o

echo "== boot.o (Multiboot2 + Xen/PVH notu) =="
$CC -c boot.S -o boot.o

echo "== pvh32.o (32-bit -> long mode gecisi) =="
$CC -c pvh32.S -o pvh32.o

echo "== usermode.o (ring3 + syscall + TSS) =="
$CC -c usermode.S -o usermode.o

echo "== idt.o (istisna + PIT stub'lari) =="
$CC -c idt.S -o idt.o

echo "== userprog / userprog2 / userbad (x64 user ELF) =="
$CC -c usercalls.S -o usercalls.o
$CC -Os -fPIE -c userprog.c -o userprog.o
$CC -Os -fPIE -c userprog2.c -o userprog2.o
$CC -Os -fPIE -c userbad.c -o userbad.o
ld -m elf_x86_64 -pie -e _start -nostdlib -T userprog.ld -o userprog \
   userprog.o usercalls.o
ld -m elf_x86_64 -pie -e _start -nostdlib -T userprog2.ld -o userprog2 \
   userprog2.o usercalls.o
ld -m elf_x86_64 -pie -e _start -nostdlib -T userbad.ld -o userbad \
   userbad.o usercalls.o
ld -m elf_x86_64 -r -b binary -o userprog_bin.o userprog
ld -m elf_x86_64 -r -b binary -o userprog2_bin.o userprog2
ld -m elf_x86_64 -r -b binary -o userbad_bin.o userbad
ld -m elf_x86_64 -r -b binary -o banner_bin.o banner.txt

echo "== kernel.elf =="
ld -m elf_x86_64 -T linker.ld -nostdlib -o kernel.elf \
   boot.o pvh32.o usermode.o idt.o kernel.o ramfs.o \
   userprog_bin.o userprog2_bin.o userbad_bin.o banner_bin.o

echo "== dogrulama =="
readelf -h kernel.elf | grep -E 'Class:|Machine:|Entry point'
printf 'Multiboot2 magic: '
od -An -tx4 -N 4 -j 4096 kernel.elf
printf 'User ELF entry: '
readelf -h userprog | grep 'Entry point'
