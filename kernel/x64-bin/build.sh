#!/bin/bash
# Statik x86_64 ELF üretir (uzantısız). QEMU user-mode ile çalıştırılır.
set -e
cd "$(dirname "$0")"
clang --target=x86_64-none-elf -c hello64.S -o hello64.o
ld -m elf_x86_64 -e _start -nostdlib -static -o hello64 hello64.o
readelf -h hello64 | grep -E 'Class:|Machine:|Type:'
