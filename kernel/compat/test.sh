#!/bin/bash
# Yapışık ikiz doğrulaması: iki çekirdek + iki UEFI + x64 derleyici.
set -e
cd "$(dirname "$0")"

echo "== UEFI (A: AArch64, B: x86_64) =="
./uefi.sh
../../boot/test.sh

echo "== gercek OVMF UEFI boot (x64) =="
./ovmf.sh

echo "== gercek OVMF UEFI GOP framebuffer (x64) =="
./ovmfvnc.sh

echo "== x64 user-mode (QEMU) =="
./x64run.sh ../x64-bin/hello64
./x64run.sh ../x64-compiler/hello64c

echo "== x64 derleyici ARM uzerinde =="
../x64-compiler/build.sh

echo "== x64 sistem cekirdegi (VHD) =="
python3 ./x64probe.py

echo "== kendi x64 ELF'imiz (PVH -> long mode) =="
./x64longboot.sh

echo "== x64 SMP AP ring3 + IPI =="
./x64ap.sh

echo "== x64 QEMU VNC (ekran + klavye + fare) =="
./x64vnc.sh

echo "== x64 ATA PIO + FAT16 disk =="
./x64diskboot.sh

echo "== x64 PCI + NE2000 + ARP/IPv4/UDP =="
./x64net.sh

echo "== x64 SB16 PCM + DMA5 =="
./x64audio.sh

echo "== paylasilan A<->B syscall ABI =="
../../compat/ucabi.sh

echo "Uyumluluk katmani testi tamam."
