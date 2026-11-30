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

# Testi tekrarlanabilir kılmak için taze FAT16 imajı: NEW.TXT her seferinde
# çekirdek tarafından sıfırdan oluşturulmalı.
../x64/mkdisk.sh >/dev/null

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
check 'userdiskw: create NEW.TXT OK' 'yeni FAT16 dosyası oluşturulamadı'
check 'userdiskw: grow 2560 bytes OK' 'küme ayırarak dosya büyütme başarısız'
check 'userdiskw: new file verify OK' 'yeni dosya diskten geri okunamadı'
check 'userdiskw: mkdir OK' 'alt dizin oluşturulamadı'
check 'userdiskw: nested create OK' 'alt dizinde dosya oluşturulamadı'
check 'userdiskw: nested read OK' 'alt dizindeki dosya okunamadı'
check 'userdiskw: unlink OK' 'dosya silinemedi'
check 'userdiskw: rmdir OK' 'boş dizin silinemedi'
check 'userdiskw: LFN create OK' 'uzun dosya adı oluşturulamadı'
check 'userdiskw: LFN read OK' 'uzun dosya adlı dosya okunamadı'
check 'userdiskw: defrag OK' 'FAT16 parça birleştirme başarısız'
check 'userprog2: disk write wait OK' 'yazma child cikis kodu alınamadı'

# Test imajını mtools ile doğrula: DISK.TXT eski halinde, NEW.TXT ise
# çekirdeğin ayırdığı iki kümede 2560 baytlık içerikle durmalı.
if ! printf 'VancOs disk OK\n' | cmp -s - <(mtype -i ../x64/disk.img ::DISK.TXT); then
    echo "HATA: test sonrası DISK.TXT orijinal içerikte değil" >&2
    exit 1
fi
expected=$(for i in $(seq 160); do printf 'VancOs NEW FILE\n'; done)
if ! printf '%s\n' "$expected" | cmp -s - <(mtype -i ../x64/disk.img ::NEW.TXT); then
    echo "HATA: NEW.TXT beklenen 2560 bayt içerikte değil" >&2
    exit 1
fi
if ! printf 'LFN OK\n' | cmp -s - <(mtype -i ../x64/disk.img ::uzunad.txt); then
    echo "HATA: VFAT LFN dosyası mtools tarafından görülemiyor" >&2
    exit 1
fi
if mdir -i ../x64/disk.img :: | grep -q 'TESTDIR'; then
    echo "HATA: silinen TESTDIR hâlâ dizinde" >&2
    exit 1
fi

echo "x64 ATA PIO + FAT16 okuma/yazma/büyüme/yeni dosya/alt dizin/LFN/silme/defrag testi OK"
