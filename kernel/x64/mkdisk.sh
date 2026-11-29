#!/bin/bash
# QEMU IDE (ATA PIO) icin kucuk bir FAT16 imaj uretir.
# Kök dizinde DISK.TXT adiyla kisa bir test dosyasi bulunur.
set -e
cd "$(dirname "$0")"

if ! command -v mformat >/dev/null 2>&1 || ! command -v mcopy >/dev/null 2>&1; then
    echo "HATA: mtools (mformat/mcopy) gerekli" >&2
    exit 1
fi

printf 'UCA64 disk OK\n' > diskmsg.txt
rm -f disk.img
truncate -s 8M disk.img

# -4 = FAT16 (BPB: 512 B/sector, 4 sector/cluster, 2 FAT, 512 root girdi).
mformat -i disk.img -4 -v UCA64 >/dev/null
mcopy -i disk.img -o diskmsg.txt ::DISK.TXT >/dev/null

echo "== FAT16 disk image: disk.img (DISK.TXT, 14 bytes) =="
mdir -i disk.img :: | sed -n '1,6p'
