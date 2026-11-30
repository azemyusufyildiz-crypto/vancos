#!/bin/bash
# cc64 -arm64: MCL -> gercek AArch64 assembly + native calisma testi.
set -e
cd "$(dirname "$0")"

printf 'pcomm\ncc64 -arm64 -s arm64tiny.c\ncc64 -arm64 -s arm64call.c\ncc64 -arm64 -s arm64more.c\ncc64 -arm64 -s arm64float.c\nexit\nexit\n' \
  | timeout 40 ./bios >/dev/null 2>&1

# -arm64 + -exe/-obj artik bayrak sirasindan bagimsiz olarak reddediliyor.
for bad in "-arm64 -exe arm64tiny.c" "-exe -arm64 arm64tiny.c" "-obj -arm64 arm64tiny.c"; do
    negout=$(printf "pcomm\ncc64 %s\nexit\nexit\n" "$bad" \
      | timeout 40 ./bios 2>&1)
    case "$negout" in
        *"-arm64 desteklenmeyen cikti modu"*) ;;
        *)
            echo "ARM64 test: reddedilmedi: $bad" >&2
            exit 1
            ;;
    esac
done

for f in arm64tiny arm64more arm64float; do
    clang -O0 "${f}drv.c" "${f}.asm" -o "${f}test"
    out=$("./${f}test")
    rm -f "${f}test"
    case "$f" in
        arm64tiny) want='fact=120 twice=14' ;;
        arm64more) want='add3=6 fib=55 mixed14=6 mixed8=0' ;;
        arm64float) want='fmul64=3 faddsub64=5 fdiv64=4 fcmp64=1 fmul32=3 fneg64=-2 ifloat64=6 ufloat64=4 fwiden=1.500000 fnarrow=2' ;;
    esac
    if [ "$out" != "$want" ]; then
        echo "ARM64 test failed ($f): $out" >&2
        exit 1
    fi
    echo "  $f: $out"
done

rm -f arm64tiny.asm arm64call.asm arm64more.asm arm64float.asm
