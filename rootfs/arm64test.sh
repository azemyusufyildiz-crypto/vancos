#!/bin/bash
# cc64 -arm64: MCL -> gercek AArch64 assembly + native calisma testi.
set -e
cd "$(dirname "$0")"

printf 'pcomm\ncc64 -arm64 -s arm64tiny.c\ncc64 -arm64 -s arm64call.c\ncc64 -arm64 -s arm64more.c\nexit\nexit\n' \
  | timeout 40 ./bios >/dev/null 2>&1

# -arm64 + -exe artik bayrak sirasindan bagimsiz olarak reddediliyor.
negout=$(printf 'pcomm\ncc64 -arm64 -exe arm64tiny.c\nexit\nexit\n' \
  | timeout 40 ./bios 2>&1)
case "$negout" in
    *"-arm64 desteklenmeyen cikti modu"*) ;;
    *)
        echo "ARM64 test: -arm64 -exe reddedilmedi" >&2
        exit 1
        ;;
esac

for f in arm64tiny arm64more; do
    clang -O0 "${f}drv.c" "${f}.asm" -o "${f}test"
    out=$("./${f}test")
    rm -f "${f}test"
    case "$f" in
        arm64tiny) want='fact=120 twice=14' ;;
        arm64more) want='add3=6 fib=55 mixed14=6 mixed8=0' ;;
    esac
    if [ "$out" != "$want" ]; then
        echo "ARM64 test failed ($f): $out" >&2
        exit 1
    fi
    echo "  $f: $out"
done

rm -f arm64tiny.asm arm64call.asm arm64more.asm
