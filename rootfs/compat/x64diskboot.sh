#!/bin/bash
# Gerçek IDE/FAT16 disk yolu: QEMU'ya raw imaj verilir, çekirdek ATA PIO
# ile okur/yazar; userdisk okur, userdiskw overwrite yazıp doğrular ve
# orijinal içeriği geri koyar; ebeveyn wait alır.
set -e
cd "$(dirname "$0")"

if [ ! -f ../x64/disk.img ]; then
    echo "HATA: ../x64/disk.img yok (kernel/x64/build.sh çalıştır)" >&2
    exit 1
fi

out=$(timeout 20 qemu-system-x86_64 \
      -kernel ../x64/kernel.elf -m 128 -nographic -no-reboot \
      -drive file=../x64/disk.img,format=raw,if=ide,index=0 2>&1 || true)

check() {
    if ! printf '%s\n' "$out" | grep -q "$1"; then
        printf '%s\n' "$out"
        echo "HATA: $2" >&2
        exit 1
    fi
}

check 'VancOs x64 kernel: boot OK' 'x64 boot başarısız'
check 'DISKFS ready: FAT16 root' 'ATA/FAT16 sürücüsü diski tanımadı'
check 'userdisk: open DISK.TXT' 'FAT16 kök dizin araması başarısız'
check 'VancOs disk OK' 'disk dosyasının içeriği okunamadı'
check 'userdisk: DISKFS read OK' 'disk read syscall zinciri başarısız'
check 'userdisk: lseek OK' 'lseek syscall zinciri başarısız'
check 'exec OK' 'disk ELF exec başarısız'
check 'userprog2: wait OK' 'disk child cikis kodu alınamadı'
check 'userdiskw: open DISK.TXT' 'yazma testi disk dosyasını açamadı'
check 'userdiskw: write OK' 'ATA PIO sektor yazması başarısız'
check 'userdiskw: verify OK' 'diskten geri okuma yazılan veriyi görmedi'
check 'userdiskw: restore OK' 'orijinal içerik geri yazılamadı'
check 'userprog2: disk write wait OK' 'yazma child cikis kodu alınamadı'

# Test imajı değiştirmeden bırakmalı; mtools ile doğrula.
if ! printf 'VancOs disk OK\n' | cmp -s - <(mtype -i ../x64/disk.img ::DISK.TXT); then
    echo "HATA: test sonrası DISK.TXT orijinal içerikte değil" >&2
    exit 1
fi

echo "x64 ATA PIO + FAT16 disk okuma/yazma testi OK"
