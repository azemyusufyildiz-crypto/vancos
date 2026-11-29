# VancOs

VancOs, public-domain tabanlı PDOS kaynak ağacından türetilen ve Termux/AArch64
üzerinde geliştirilen **hibrit bir işletim sistemi deneği**dir. Ana çekirdek
ARM64, yan çekirdek x86_64'tir; iki çekirdek arasındaki uyumluluk katmanı
QEMU üzerinden çalışır.

## Kimin eseri?

- **Orijinal PDOS (Public Domain Operating System):** Paul Edwards
  (`mutazilah@gmail.com`). Kaynak dağıtım `readme.txt` içinde public domain
  olarak yayımlanmıştır.
- **VancOs uyarlaması ve bu depodaki yeni modüller:** GitHub kullanıcısı
  **azemyusufyildiz-crypto** yönlendirmesiyle OpenCode yardımcı ajanı
  geliştirmiştir. ARM64 derleme düzeni, uzantısız ELF64 geçişi, x64 çekirdek,
  ATA/FAT16 okuma-yazma, x64 UEFI ELF yükleyici ve A↔B ABI burada eklenmiştir.

## Tarihçe

- **Orijinal PDOS:** Paul Edwards'ın public-domain dağıtımı; üst sürüm
  tarihi kaynakta `YYYY-MM-DD` yer tutucusu olarak duruyor, somut bir gün
  belirtilmemiş.
- **29 Kasım 2026:** VancOs adı benimsendi. Aynı gün ARM64 native `bios`,
  `pcomm`, `uemacs`, `cc64`; x64 ELF64 çekirdek, ring3/PIT/CR3 izolasyonu,
  FAT16 overwrite yazma, gerçek x64 UEFI ELF yükleyici ve paylaşılan syscall
  ABI çalışır durumda doğrulandı.

## Ne çalışıyor?

- `rootfs/bios`: ARM64 ana çekirdek/kabuk; `dos/pcomm`, `dos/cc64`, `dos/hello`.
- `kernel/x64`: uzantısız ELF64 x86_64 çekirdek; `write`, `open/read/close`,
  `lseek`, `brk`, `fork`/`exec`/`wait`, PIE ASLR, sayfa izolasyonu ve #PF testi.
- `kernel/x64/disk.img`: ATA PIO + FAT16 kök dizini; okuma ve mevcut dosya
  içine overwrite yazma.
- `boot/`: UEFI ELF64 yükleyici. `bootaa64.efi` `\bios`, `bootx64.efi`
  uzantısız `\kernel` dosyasını yükler.
- `compat/`: A↔B syscall ABI, QEMU köprüsü ve testler.

## Derleme ve test

```sh
./build.sh
./boot/test.sh
./rootfs/test.sh
./kernel/compat/test.sh
```

## Sınırlar

Bu bir genel amaçlı masaüstü/OS dağıtımı değil, öğrenme ve doğrulama
platformudur. Gerçek donanım/OVMF UEFI boot testi yapılmadı; x64 sistem boot'u
QEMU `-kernel`/PVH ile çalışır. USB, görüntü ve ağ sürücüsü yok; FAT16'da
yeni dosya/küme ayırma ve alt dizin desteği yok.

Depo: https://github.com/azemyusufyildiz-crypto/vancos
