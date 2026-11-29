#!/bin/bash
# ARM64 host üzerinde x64 derleyici zincirini ve örnek programını sınar.
set -e
cd "$(dirname "$0")"
chmod +x x64cc

echo "== x64cc: C -> statik x86_64 ELF =="
./x64cc -o hello64c hello64c.c
readelf -h hello64c | grep -E 'Class:|Machine:'
echo "== qemu-x86_64 ile çalıştırma =="
qemu-x86_64 ./hello64c

echo "== x64cc -S (x64 assembly) =="
./x64cc -S -o hello64c.s hello64c.c
head -3 hello64c.s
