#!/bin/bash
# QEMU IDE (ATA PIO) icin kucuk bir FAT16 imaj uretir.
# Kök dizinde DISK.TXT adiyla kisa bir test dosyasi bulunur.
set -e
cd "$(dirname "$0")"

if ! command -v mformat >/dev/null 2>&1 || ! command -v mcopy >/dev/null 2>&1; then
    echo "HATA: mtools (mformat/mcopy) gerekli" >&2
    exit 1
fi

printf 'VancOs disk OK\n' > diskmsg.txt
rm -f disk.img
# 8MB/4sector = 4081 cluster -> mtools FAT12 secer (BPB FAT16 sandigimiz
# icin cok kumeli dosyalar bozuluyordu). 16MB -> 8192 cluster => gercek FAT16.
truncate -s 16M disk.img

# -c 4 = 4 sector/cluster (512 B/sector, 2 FAT, 512 root girdi).
mformat -i disk.img -c 4 -v VancOs >/dev/null
mcopy -i disk.img -o diskmsg.txt ::DISK.TXT >/dev/null
mcopy -i disk.img -o userdiskw ::UWRITE >/dev/null

echo "== FAT16 disk image: disk.img (DISK.TXT + UWRITE ELF) =="
mdir -i disk.img :: | sed -n '1,6p'
