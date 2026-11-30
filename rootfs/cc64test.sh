#!/bin/bash
# cc64: x64 float/SIMD, PE32+ DLL import ve Win64 callback regresyonlari.
set -e
cd "$(dirname "$0")"

run() {
    printf 'pcomm\n%s\nexit\nexit\n' "$1" | timeout 40 ./bios >/dev/null 2>&1
}

echo "== cc64 x64 float/SIMD =="
run 'cc64 -s cc64float.c'
grep -Eq 'mulsd[[:space:]]+XMM0' cc64float.asm

echo "== cc64 PE32+ DLL import =="
run 'cc64 -exe cc64dll.c'
python3 ./cc64pe.py cc64dll.exe msvcrt.dll printf

echo "== cc64 qsort callback (#pragma \$callback) =="
run 'cc64 -s cc64cb.c'
grep -q 'm\$pushcallback' cc64cb.asm
grep -q 'm\$popcallback' cc64cb.asm
grep -q 'qsort' cc64cb.asm

echo "== cc64 \$callback attribute =="
run 'cc64 -s cc64cbattr.c'
grep -q 'm\$pushcallback' cc64cbattr.asm

echo "== cc64 -callback flag =="
run 'cc64 -callback -s cc64cbflag.c'
grep -q 'm\$pushcallback' cc64cbflag.asm

rm -f cc64float.asm cc64dll.exe cc64cb.asm cc64cbattr.asm cc64cbflag.asm bcclib.asm

echo "cc64 testi tamam."
