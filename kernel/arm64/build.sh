#!/bin/bash
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
D="$ROOT/kernel/arm64"
OUT="$D/kernel.elf"
CC=${CC:-clang}
LD=${LD:-ld.lld}

CFLAGS="--target=aarch64-unknown-none -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie -fno-common -Wall -Wextra -O2 -I$D"
LDFLAGS="-nostdlib -static -T $D/linker.ld"

echo "== arm64 kernel: boot.S =="
$CC --target=aarch64-unknown-none -ffreestanding -c "$D/boot.S" -o "$D/boot.o"
echo "== arm64 kernel: vectors.S =="
$CC --target=aarch64-unknown-none -ffreestanding -c "$D/vectors.S" -o "$D/vectors.o"
echo "== arm64 kernel: uart.c =="
$CC $CFLAGS -c "$D/uart.c" -o "$D/uart.o"
echo "== arm64 kernel: exception.c =="
$CC $CFLAGS -c "$D/exception.c" -o "$D/exception.o"
echo "== arm64 kernel: kernel.c =="
$CC $CFLAGS -c "$D/kernel.c" -o "$D/kernel.o"
echo "== arm64 kernel: link =="
$LD $LDFLAGS -o "$OUT" "$D/boot.o" "$D/vectors.o" "$D/uart.o" "$D/exception.o" "$D/kernel.o"
echo "== arm64 kernel: verify =="
llvm-readelf -h "$OUT" | grep -E 'Machine:|Class:|Type:|Entry point address:'
ls -lh "$OUT"
echo "OK: $OUT"
