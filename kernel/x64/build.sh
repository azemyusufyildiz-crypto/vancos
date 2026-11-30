#!/bin/bash
# Cekirdek B (x86_64) - ARM64 host uzerinde cross-derleme.
# Cikti: uzantisiz ELF64 x86_64 kernel.elf (PVH -> long mode -> ring3).
set -e
cd "$(dirname "$0")"

CC="clang --target=x86_64-none-elf -ffreestanding -fno-pic -fno-pie -fno-stack-protector -Wall -Wextra"

echo "== kernel.o / ramfs.o / diskfs.o (ARM üzerinden x64) =="
$CC -c kernel.c -o kernel.o
$CC -c ramfs.c -o ramfs.o
$CC -c diskfs.c -o diskfs.o
$CC -c kmalloc.c -o kmalloc.o
$CC -c smp.c -o smp.o
$CC -c i8042.c -o i8042.o
$CC -c screen.c -o screen.o
$CC -c keyboard.c -o keyboard.o
$CC -c mouse.c -o mouse.o
$CC -c speaker.c -o speaker.o
$CC -c drivers.c -o drivers.o
$CC -c net.c -o net.o
$CC -c audio.c -o audio.o

echo "== smp_trampoline.o (AP: real mode -> long mode) =="
$CC -c smp_trampoline.S -o smp_trampoline.o

echo "== boot.o (Multiboot2 + Xen/PVH notu) =="
$CC -c boot.S -o boot.o

echo "== uefi_entry.o (gercek cekirdegin UEFI girisi) =="
$CC -c uefi_entry.S -o uefi_entry.o

echo "== pvh32.o (32-bit -> long mode gecisi) =="
$CC -c pvh32.S -o pvh32.o

echo "== usermode.o (ring3 + syscall + TSS) =="
$CC -c usermode.S -o usermode.o

echo "== idt.o (istisna + PIT stub'lari) =="
$CC -c idt.S -o idt.o

echo "== userprog / userprog2 / userbad / userdisk / aphello / usertcp (x64 user ELF) =="
$CC -c usercalls.S -o usercalls.o
$CC -Os -fPIE -c aphello.c -o aphello.o
$CC -Os -fPIE -c usertcp.c -o usertcp.o
$CC -Os -fPIE -c userprog.c -o userprog.o
$CC -Os -fPIE -c userprog2.c -o userprog2.o
$CC -Os -fPIE -c userbad.c -o userbad.o
$CC -Os -fPIE -c userdisk.c -o userdisk.o
$CC -Os -fPIE -c userdiskw.c -o userdiskw.o
ld -m elf_x86_64 -pie -e _start -nostdlib -T userprog.ld -o aphello \
   aphello.o usercalls.o
ld -m elf_x86_64 -pie -e _start -nostdlib -T userprog.ld -o usertcp \
   usertcp.o usercalls.o
ld -m elf_x86_64 -pie -e _start -nostdlib -T userprog.ld -o userprog \
   userprog.o usercalls.o
ld -m elf_x86_64 -pie -e _start -nostdlib -T userprog2.ld -o userprog2 \
   userprog2.o usercalls.o
ld -m elf_x86_64 -pie -e _start -nostdlib -T userbad.ld -o userbad \
   userbad.o usercalls.o
ld -m elf_x86_64 -r -b binary -o aphello_bin.o aphello
ld -m elf_x86_64 -r -b binary -o usertcp_bin.o usertcp
ld -m elf_x86_64 -r -b binary -o userprog_bin.o userprog
ld -m elf_x86_64 -r -b binary -o userprog2_bin.o userprog2
ld -m elf_x86_64 -r -b binary -o userbad_bin.o userbad
ld -m elf_x86_64 -pie -e _start -nostdlib -T userdisk.ld -o userdisk \
   userdisk.o usercalls.o
ld -m elf_x86_64 -pie -e _start -nostdlib -T userdisk.ld -o userdiskw \
   userdiskw.o usercalls.o
ld -m elf_x86_64 -r -b binary -o userdisk_bin.o userdisk
ld -m elf_x86_64 -r -b binary -o banner_bin.o banner.txt

echo "== FAT16 disk image =="
./mkdisk.sh

echo "== kernel.elf =="
ld -m elf_x86_64 -T linker.ld -nostdlib -o kernel.elf \
   boot.o uefi_entry.o pvh32.o usermode.o idt.o kernel.o ramfs.o diskfs.o \
   kmalloc.o smp.o smp_trampoline.o \
   i8042.o screen.o keyboard.o mouse.o speaker.o drivers.o net.o audio.o \
   aphello_bin.o usertcp_bin.o userprog_bin.o userprog2_bin.o userbad_bin.o \
   userdisk_bin.o banner_bin.o

echo "== dogrulama =="
readelf -h kernel.elf | grep -E 'Class:|Machine:|Entry point'
printf 'Multiboot2 magic: '
od -An -tx4 -N 4 -j 4096 kernel.elf
printf 'User ELF entry: '
readelf -h userprog | grep 'Entry point'
printf 'Disk ELF entry: '
readelf -h userdisk | grep 'Entry point'
