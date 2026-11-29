# `boot/` -- AArch64 UEFI iskeleti

Bu dizin, PDOS UCA64 ağacının **dışına dokunmadan** oluşturulmuş bağımsız bir
UEFI uygulama iskeletidir. Tek yürütülebilir çıktı **`bootaa64.efi`**
(uzantı `.efi`, `.exe` değil).

## Üretilenler

| Dosya | Açıklama |
|---|---|
| `efi_main.c` | Minimum UEFI uygulaması; UEFI tipleri elle tanımlı, harici header yok |
| `build.sh` | Derleme + PE doğrulama betiği (çalıştırılabilir) |
| `lld-link.rsp` | `lld-link` argümanları (`/subsystem:efi_application`, `/entry:efi_main`, `/nodefaultlib`, `/machine:arm64`, `/base:0x400000`) |
| `efi_main.o` | COFF ARM64 ara dosya |
| `bootaa64.efi` | **PE/COFF ARM64 UEFI uygulaması** (2048 bayt) |

Doğrulanmış özellikler:

- `MZ` imzası, `PE\0\0` imzası, `Machine = 0xAA64` (ARM64)
- `Subsystem = 0x0A` (`IMAGE_SUBSYSTEM_EFI_APPLICATION`)
- `Magic = 0x20B` (PE32+), `ImageBase = 0x400000`, giriş RVA `0x1000`
- Bölümler: `.text`, `.rdata` (mutlak yeniden konumlandırma gerekmediği için
  `.reloc` yok; kod `adrp`-tabanlı konum bağımsız)
- Giriş kodu `ldr x0,[x1,#0x40]` → `ConOut`, `ldr x8,[x0,#0x08]` →
  `OutputString`, `blr x8` çağrısını üretiyor (UEFI tablo ofsetleri doğru)

Uygulama şu an UEFI konsoluna ASCII bir satır yazıyor ve `EFI_SUCCESS`
döndürüyor. **ELF yükleyici henüz yok**: `bios` dosyasını okumuyor,
`LoadImage`/`StartImage` çağırmıyor. Yani bu bir "merhaba dünya" iskeleti,
UCA64'ü önyükleyen bir ürün değil.

## Derleme

Ortamda mevcut araçlar: `clang 21.1.8`, `lld-link 21.1.8`, `ld.lld`,
`llvm-objdump`, `llvm-readobj`. `gnu-efi` header'ları gerekmiyor.

```sh
cd /data/data/com.termux/files/home/uca64-dev/boot
./build.sh
```

Temel komutlar:

```sh
clang --target=aarch64-unknown-windows-msvc -ffreestanding -fno-builtin \
      -fno-stack-protector -fno-pic -fno-pie -O2 -Wall -Wextra -Werror \
      -c efi_main.c -o efi_main.o
lld-link @lld-link.rsp /out:bootaa64.efi efi_main.o
```

`lld-link` yoksa betik otomatik olarak şunu dener (test edildi, aynı tip PE
üretiyor):

```sh
ld.lld -m arm64pe --subsystem=efi_application --entry=efi_main \
       --image-base=0x400000 -o bootaa64.efi efi_main.o
```

Doğrulama:

```sh
od -An -tx1 -N2 bootaa64.efi                 # 4d 5a
llvm-readobj --file-headers bootaa64.efi | grep -E 'Machine|Subsystem'
llvm-objdump -d --section=.text bootaa64.efi
```

## Sınırlamalar (önemli)

- **Bu cihazda önyükleme testi yapılamadı**: Termux/Android altında QEMU ve
  UEFI firmware'i yok. Dosya biçimi ve kod üretimi doğrulandı; gerçek donanım
  davranışı doğrulanmadı.
- UEFI AArch64, Windows ARM64 (Win64) çağrı kuralını kullanır. `EFIAPI` olarak
  `ms_abi` yazıldı; `UINTN` 64 bit olarak tanımlandı (Windows LLP64 nedeniyle
  `unsigned long` kullanılmadı).
- Yalnızca `EFI_SYSTEM_TABLE.ConOut` ve `ConOut->OutputString` kullanılıyor;
  diğer tablo alanları `void *` olarak bırakıldı. Tam EFI tanımları için
  `BootServices`/`RuntimeServices` yapıları genişletilmeli.
- Konsol mesajı ASCII: firmware fontu/charset sorunlarını önlemek için Türkçe
  karakter kullanılmadı.
- İmzalanmamıştır; Secure Boot açık firmware görüntüyü reddeder (testte
  Secure Boot'u kapatın veya kendi anahtarınızla imzalayın).
- Extensionless ELF64 `bios` için henüz: dosya sistemi arama, `AllocatePool`,
  `LoadImage`/`StartImage` (ve ELF header doğrulaması) yok.

## Gerçek donanım / QEMU ARM64 ile test

### EFI System Partition (ESP)

Görüntüyü ARM64 "removable media" yoluna kopyalayın:

```sh
mkdir -p /mnt/esp/EFI/BOOT
cp bootaa64.efi /mnt/esp/EFI/BOOT/BOOTAA64.EFI
```

Firmware boot menüsünden `EFI/BOOT/BOOTAA64.EFI` seçin (veya `fs0:` kabuğundan
`BOOTAA64.EFI` çalıştırın). Beklenen çıktı:

```
UCA64 bootaa64.efi (ARM64): UEFI console OK; ELF loader yok
```

### QEMU (AArch64 `virt`)

EDK2 AArch64 firmware (`QEMU_EFI.fd`, `QEMU_VARS.fd`) gerekir; bu cihazda
yoktur, başka bir makinede kurulmalıdır:

```sh
truncate -s 64M QEMU_EFI.fd
dd if=/usr/share/qemu-efi-aarch64/QEMU_EFI.fd of=QEMU_EFI.fd conv=notrunc
truncate -s 64M QEMU_VARS.fd

mkdir -p esp/EFI/BOOT
cp bootaa64.efi esp/EFI/BOOT/BOOTAA64.EFI

qemu-system-aarch64 -M virt -cpu cortex-a57 -nographic \
  -pflash QEMU_EFI.fd -pflash QEMU_VARS.fd \
  -drive if=none,file=fat:rw:esp,format=raw,id=hd0 \
  -device virtio-blk-device,drive=hd0
```

Daha basit alternatif: `-pflash` yerine `-bios QEMU_EFI.fd` kullanılabilir
(NVRAM kalıcı olmaz). QEMU UEFI kabuğuna düşerse `fs0:` → `cd EFI\BOOT` →
`BOOTAA64.EFI` yazarak çalıştırın.

## Sonraki adım önerisi

1. `EFI_BOOT_SERVICES` yapısını (offsetleri UEFI spec'ten) tanımla.
2. `SimpleFileSystemProtocol` ile ESP üzerinde `bios` dosyasını aç.
3. ELF64 header'ını doğrula (`EM_AARCH64 = 183`, `ET_EXEC`), `AllocatePool`
   ile segmentleri yükle, `LoadImage`/`StartImage` veya doğrudan `entry`
   adresine dallan.
4. İlk aşamada `bios` yerine küçük bir test ELF'i çalıştır; serial/konsol
   çıktısını karşılaştır.
