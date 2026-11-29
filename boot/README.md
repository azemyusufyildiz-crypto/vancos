# `boot/` -- UEFI ELF yükleyici (A + B ortak kaynak)

Bu dizin, VancOs VancOs ağacının **dışına dokunmadan** oluşturulmuş bağımsız bir
UEFI uygulamasıdır. A çıktısı **`bootaa64.efi`**; B çıktısı aynı kaynak kodun
x86_64 derlemesi olan `kernel/x64/bootx64.efi` (uzantı `.efi`, `.exe` değil).

## Üretilenler

| Dosya | Açıklama |
|---|---|
| `efi_main.c` | UEFI tabloları, SimpleFileSystem, ELF yükleme akışı; harici header yok. `UCA_BOOT_FILE` / `UCA_ELF_MACHINE` ile A/B'ye uyarlanır |
| `elf64.h` / `elf64.c` | ET_EXEC / hedef makine ELF64 yükleyici (PT_LOAD + bss) |
| `elf_jump.S` | `ExitBootServices` sonrası ELF entry’ına dalan AArch64 kodu (x64 karşılığı `kernel/x64/efi_jump.S`) |
| `test_elf_loader.c` / `test.sh` | Gerçek AArch64 `generic/bios` ve x86_64 `uefi64.elf` üzerinde host testi + PE doğrulaması |
| `build.sh` | Derleme + PE doğrulama betiği (çalıştırılabilir) |
| `lld-link.rsp` | `lld-link` argümanları (`/subsystem:efi_application`, `/entry:efi_main`, `/nodefaultlib`, `/machine:arm64`, `/base:0x400000`) |
| `efi_main.o`, `elf64.o`, `elf_jump.o` | COFF ARM64 ara dosyalar |
| `bootaa64.efi` | **PE/COFF ARM64 UEFI uygulaması** (şu an 5120 bayt) |

Doğrulanmış özellikler:

- `MZ` imzası, `PE\0\0` imzası, `Machine = 0xAA64` (ARM64)
- `Subsystem = 0x0A` (`IMAGE_SUBSYSTEM_EFI_APPLICATION`)
- `Magic = 0x20B` (PE32+), `ImageBase = 0x400000`, giriş RVA `0x1000`
- Bölümler: `.text`, `.rdata` (mutlak yeniden konumlandırma gerekmediği için
  `.reloc` yok; kod `adrp`-tabanlı konum bağımsız)
- Giriş kodu `ldr x0,[x1,#0x40]` → `ConOut`, `ldr x8,[x0,#0x08]` →
  `OutputString`, `blr x8` çağrısını üretiyor (UEFI tablo ofsetleri doğru)

Uygulama artık UEFI konsoluna başlangıç satırı yazıyor, ESP kökünde
`\bios` (A) / `\kernel` (B) dosyasını `SimpleFileSystemProtocol` ile açıyor,
ELF64 başlığını doğruluyor (ET_EXEC, EM_AARCH64 / EM_X86_64), `PT_LOAD`
segmentlerini `AllocatePool` ile yükleyip bss’i sıfırlıyor,
`ExitBootServices` çağrısından sonra `uefi_jump_to_elf` ile girdi noktasına
dalıyor. Hata durumunda konsola mesaj basıp uygun `EFI_STATUS` döndürüyor.
B payload'u `kernel/x64/uefi64.elf` `-fPIE` ile derlenir; yükleyici ET_EXEC'u
rastgele pool'a taşıdığı için RIP-relative erişim zorunludur.

`LoadImage`/`StartImage` kullanılmıyor: onlar PE/COFF bekler, bizim
`bios` dosyamız uzantısız ELF64 olduğu için doğrudan dallanma gerekli.

## Derleme

Ortamda mevcut araçlar: `clang 21.1.8`, `lld-link 21.1.8`, `ld.lld`,
`llvm-objdump`, `llvm-readobj`. `gnu-efi` header'ları gerekmiyor.

```sh
cd /data/data/com.termux/files/home/vancos-dev/boot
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
- `EFI_BOOT_SERVICES` alanları ihtiyaç duyulan offsetlere kadar tanımlı;
  `RuntimeServices` hâlâ `void *`. `ExitBootServices` sonrası bellek haritası
  işletim sistemine geçirilmiyor (x0/x1 argümanı olarak sadece entry/base).
- Konsol mesajı ASCII: firmware fontu/charset sorunlarını önlemek için Türkçe
  karakter kullanılmadı.
- İmzalanmamıştır; Secure Boot açık firmware görüntüyü reddeder (testte
  Secure Boot'u kapatın veya kendi anahtarınızla imzalayın).
- Extensionless ELF64 `bios` yüklemesi var; ancak `LoadImage`/`StartImage`
  kullanılmıyor (PE/COFF beklerler). Dosya yolu sabit: ESP kökündeki `\bios`.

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
VancOs UEFI ELF loader: start
VancOs: ELF64 yuklendi, ExitBootServices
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

## Doğrulama

```sh
./test.sh                         # host testi + PE baglantı kontrolü
```

`test.sh`, `elf64.c`’yi gerçek `../generic/bios` dosyasına karşı çalıştırır:
entry adresi, segment kopyası, bss sıfırlama ve bozuk magic / x86_64 /
ET_DYN redleri kontrol edilir. QEMU/donanım testi bu cihazda yapılamadığı
için yalnızca kod ve veri yolu doğrulanmıştır.

## Sonraki adım önerisi

1. `ExitBootServices` sonrası UEFI bellek haritasını `bios`’a argüman olarak
   geçirmek (şu an yalnızca entry/base).
2. Farklı ESP düzenleri için dosya yolu yapılandırması.
3. Gerçek EDK2 AArch64 firmware ile QEMU/donanım boot testi.
