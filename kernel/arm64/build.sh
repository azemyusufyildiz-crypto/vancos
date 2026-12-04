#!/bin/bash
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
D="$ROOT/kernel/arm64"
OUT="$D/kernel.if"
CC=${CC:-clang}
LD=${LD:-ld.lld}

CFLAGS="--target=aarch64-unknown-none -mstrict-align -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie -fno-common -Wall -Wextra -O2 -I$D"
LDFLAGS="-nostdlib -static -T $D/linker.ld"

OBJS=""
build_c() { echo "== arm64 kernel: $1 =="; $CC $CFLAGS -c "$D/$1" -o "$D/${1%.c}.o"; OBJS="$OBJS $D/${1%.c}.o"; }
build_s() { echo "== arm64 kernel: $1 =="; $CC --target=aarch64-unknown-none -ffreestanding -c "$D/$1" -o "$D/${1%.S}.o"; OBJS="$OBJS $D/${1%.S}.o"; }

build_s boot.S
build_s vectors.S
build_c uart.c
build_c lib.c
build_c klog.c
build_c kheap.c
build_c fdt.c
build_c probe.c
build_c pmm.c
build_c block.c
build_c vfs.c
build_c ramfs.c
build_c ramfs_seed.c
build_c procfs.c
build_c vancfs.c
build_c fs.c
build_c sched.c
build_c wm.c
build_c mmu.c
build_c mmio.c
build_c drivers.c
build_c virtio.c
build_c virtio_blk.c
build_c virtio_rng.c
build_c virtio_net.c
build_c virtio_input.c
build_c vancdisplay.c
build_c elf64.c
build_c diag.c
build_c syscall.c
build_c virtio_gpu.c
build_c fb_console.c
build_c gui.c
build_c gic.c
build_c timer.c
build_c irq.c
build_c smp.c
build_c exception.c
build_c psci.c
build_c cpu.c
build_c shell.c
build_c kernel.c

echo "== arm64 kernel: link =="
$LD $LDFLAGS -o "$OUT" $OBJS
echo "== arm64 kernel: verify =="
llvm-readelf -h "$OUT" | grep -E 'Machine:|Entry point address:|Type:'
ls -lh "$OUT"
echo "OK: $OUT"
