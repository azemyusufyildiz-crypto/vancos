#!/bin/bash
# Yapışık ikizler: iki özerk çekirdeği tek bir komutla derle ve doğrula.
#   A: ARM64 native  (rootfs/bios, bootaa64.efi)
#   B: x86_64        (kernel/vancos-x64.vhd, bootx64.efi, çapraz derlenmiş kernel.elf)
#   Köprü: QEMU + kernel/compat/*
set -e
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"

echo "=============================================="
echo " Çekirdek A + B / yapışık ikiz derlemesi"
echo "=============================================="

"$ROOT/build.sh"                 # 12 adım: A, B, derleyici, UEFI, rootfs
"$ROOT/kernel/compat/test.sh"    # user-mode + VHD boot + UEFI
"$ROOT/rootfs/test.sh"           # ARM64 kabuk/uygulama + x64 köprü testleri

echo "İkiz çekirdekler hazır: A=ARM64 bios, B=x64 VancOs, köprü=QEMU."
