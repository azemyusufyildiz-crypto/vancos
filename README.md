# VancOs

<p align="center">
  <img src="docs/assets/vancos-banner.png" alt="VancOs banner" width="100%">
</p>

VancOs, **PDOS kaynak ağacından türetilmiş hibrit bir işletim sistemi deneği ve öğrenme platformu**dur.

Bu depo “bitmiş bir işletim sistemi” iddiası taşımaz. Amaç; ARM64 ve x86_64 taraflarını aynı ağaçta tutmak, boot akışını, çekirdek temelini, sürücüleri, syscall ABI’sini ve araç zincirini **küçük, test edilebilir adımlarla** geliştirmektir.

> **Dürüst durum özeti**
> - Çalışan parçalar var: ARM64 araç zinciri, x64 çekirdeği, UEFI yükleyiciler, FAT16/disk, temel ağ/ses, SMP başlangıcı, ucabi köprüsü.
> - Üretim/günlük kullanım OS’i değil.
> - Çoğu doğrulama QEMU/OVMF üzerinde; gerçek donanım kapsamı sınırlı.
> - Eksikler bilerek gizlenmez; [Bilinen Eksikler](#bilinen-eksikler) bölümünde yazılıdır.

---

## İçindekiler

- [VancOs Nedir?](#vancos-nedir)
- [Sürümler](#sürümler)
- [Ekran Görüntüsü](#ekran-görüntüsü-qemu-x64)
- [Mimari](#mimari)
- [Bellek Modeli ve PDOS Mirası](#bellek-modeli-ve-pdos-mirası)
- [Hızlı Başlangıç](#hızlı-başlangıç)
- [Build Hedefleri](#build-hedefleri)
- [Depo Düzeni](#depo-düzeni)
- [ARM64 Tarafı](#arm64-tarafı)
- [x86_64 Tarafı](#x86_64-tarafı)
- [Sürücüler ve Donanım Desteği](#sürücüler-ve-donanım-desteği)
- [SMP (Çok Çekirdek)](#smp-çok-çekirdek)
- [Ağ](#ağ)
- [A↔B Köprüsü / UCABI](#ab-köprüsü--ucabi)
- [cc64 Derleyicisi](#cc64-derleyicisi)
- [Test ve Doğrulama](#test-ve-doğrulama)
- [Bilinen Eksikler ve Sınırlar](#bilinen-eksikler-ve-sınırlar)
- [Güvenlik/Lisans Notu](#güvenliklisans-notu)
- [Lisans](#lisans)

---

## VancOs Nedir?

VancOs, PDOS’tan esinlenmiş ama farklı hedeflerle ilerleyen bir deneysel OS deposudur:

- **Hibrit yapı:** ARM64 araçları + x86_64 çekirdeği aynı depoda.
- **İki yayın hedefi:** Sadece ARM veya ARM+x64 Hybrid.
- **Uzantısız ELF64:** VancOs çalıştırılabilirleri uzantısız ELF64 olarak ele alınır; Windows PE üretimi cc64’ün ayrı `-exe` hedefidir.
- **Öğrenme odaklı:** Büyük iddialar yerine, çalışan küçük parçalar ve test scriptleri.
- **Dürüst belgeleme:** “Var” denilen şeyin hangi ortamda doğrulandığı belirtilir.

### PDOS’tan Farkı

| Konu | PDOS | VancOs |
|---|---|---|
| Hedef | Tek hedefli klasik dağıtım yaklaşımı | ARM ve Hybrid olmak üzere iki hedef |
| Çalıştırılabilir biçimi | Klasik `.exe` odaklı kullanım | Uzantısız ELF64; cc64 ayrı PE hedefi |
| ARM64 tarafı | - | Termux/aarch64 üzerinde yerel `clang`/`ld` ile derleme |
| x64 tarafı | - | PVH/QEMU ve gerçek OVMF UEFI boot yolu |
| A↔B iletişimi | - | `ucabi.h` wire ABI + `ucbridge` host shim + `pcomm bridge` |
| Disk/FS | - | FAT16 okuma/yazma/büyüme/LFN/dizin/silme/defrag test akışları |
| Kapsam | Genel amaçlı dağıtım mirası | Öğrenme/doğrulama platformu |

---

## Sürümler

VancOs iki hedefle derlenir. Varsayılan hedef **Hybrid**’dir.

| Sürüm | Komut | İçerik | Ne zaman seçilmeli? |
|---|---|---|---|
| **VancOs ARM** | `./build.sh --target arm`<br>`./build-arm.sh` | `bios`, `pcomm`, `uemacs`, `cc64`, `pdas`, `pdld`, SDK `hello`, `bootaa64.efi`, rootfs | ARM64 araç zinciri, AArch64 UEFI denemesi, daha hızlı/odaklı derleme |
| **VancOs Hybrid** | `./build.sh --target hybrid`<br>`./build-hybrid.sh` | ARM hedefi + x64 `kernel.elf`, `bootx64.efi`, x64-bin, x64-compiler, QEMU/OVMF uyumluluk, ucabi | x64 çekirdek, sürücü, SMP, disk, ağ, ses, OVMF, ABI testleri |

### Sürüm Seçim Rehberi

- **Sadece araçları/ARM tarafını geliştireceksen:** `arm`.
- **x64 çekirdeği, sürücü, syscall, SMP, ağ, disk, OVMF testleri yapacaksan:** `hybrid`.
- **README/test akışlarının tamamını doğrulayacaksan:** `hybrid` + `kernel/compat/test.sh`.

---

## Ekran Görüntüsü (QEMU x64)

<p align="center">
  <img src="docs/assets/vancos-x64-screen.png" alt="VancOs x64 QEMU ekran goruntusu" width="100%">
</p>

Bu görsel, `qemu-system-x86_64 -kernel kernel/x64/kernel.elf ...` çalıştırması sırasında QEMU monitor `screendump` ile alınmıştır.

- **Ortam:** QEMU x86_64
- **Çekirdek:** `kernel/x64/kernel.elf`
- **Anlamı:** Çekirdeğin QEMU’da görsel çıktı üretebildiğini gösterir
- **Anlamadığı:** Gerçek donanımda aynı davranışın garanti olduğunu göstermez

---

## Mimari

<p align="center">
  <img src="docs/assets/vancos-architecture.png" alt="VancOs mimarisi" width="100%">
</p>

### Yüksek Seviye Akış

```text
                        +---------------------------+
                        |        VancOs Repo        |
                        +-------------+-------------+
                                      |
                 +--------------------+--------------------+
                 |                                         |
        +--------v---------+                      +--------v---------+
        |    ARM64 Tarafı  |                      |   x86_64 Tarafı  |
        |  (A / araçlar)   |                      |  (B / çekirdek)  |
        +--------+---------+                      +--------+---------+
                 |                                         |
      bios/pcomm/uemacs/cc64                    kernel.elf + bootx64.efi
      pdas/pdld/sdk/bootaa64.efi                 user ELF + sürücüler
                 |                                         |
                 +--------------------+--------------------+
                                      |
                             +--------v---------+
                             |  UCABI / Bridge  |
                             |  wire ABI + shim |
                             +------------------+
```

### Tasarım Prensipleri

1. **Küçük doğrulanabilir adımlar:** Büyük refactor yerine hedefli değişiklik + test.
2. **Ayrık hedefler:** ARM-only derleme, hibrit yükü taşımadan çalışabilsin.
3. **Ortak ABI:** A ve B aynı syscall numaralarını/wire formatını konuşsun.
4. **Dürüst sınırlar:** Host shim, gerçek kernel transportu değildir; sürücüler kapsamlı ama tam değil.

---

## Bellek Modeli ve PDOS Mirası

Bu bölüm, PDOS geçmişinden gelen “küçük bellek modeli” terimini VancOs bağlamında netleştirir.

### PDOS/16-bit mirası (küçük bellek modeli)

PDOS ve PDPCLIB, 16-bit x86 dünyasından miras aldığı **memory model** kavramını taşır: `tiny`, `small`, `medium`, `compact`, `large`, `huge` vb. Bu modellerde kod ve veri pointerlarının 16/32-bit far-near davranışı değişir.

- **Small memory model (16-bit):** Tipik olarak kod ve veri ayrı segmentlerde tutulur; her biri tek segment içinde 16-bit offset ile erişilir (yaklaşık 64K kod + 64K veri varsayımı). PDOS/PDPCLIB kaynaklarında `tiny/small/medium` ayrımı için segment/pointer varsayımları açıkça görülür.
- **Tiny/COM benzeri:** Kod+veri+stack aynı segmentte daha sıkı yerleşir.
- **Large/Huge:** Daha büyük veri/kod için far pointer/segment hesapları gerekir; `exeload.c`, DOS start-up ve bazı makefile’larda bu miras görünür.

Bu miras, VancOs’un kökünde bulunan eski PDPCLIB/BIOS/generic dosyalarında hâlâ görülebilir; **VancOs’un modern x64 çekirdek bellek modeli değildir**.

### VancOs x64 çekirdek bellek modeli (güncel)

VancOs x86_64 çekirdeği 16-bit segment memory model kullanmaz; **64-bit long mode + sanal adresleme** kullanır.

| Katman | Model | Not |
|---|---|---|
| **x64 kullanıcı süreci** | Süreç başına sanal pencere + ayrı `CR3` | 4 süreç slotu, her biri `0x200000` fiziksel pencere; `vbase` 1MB aralığı |
| **User stack** | Sabit offset | `USTACK_OFF = 0x7F000` |
| **User heap (`brk`)** | Basit büyüyen sınır | `HEAP_OFF = 0x10000` başlangıç; gelişmiş VMA yok |
| **Kernel stack** | Sabit fiziksel top + stride | `KSTACK0_TOP = 0x1D0000`; BSP süreçleri ve AP için ayrık yuvalar |
| **Kernel heap** | 64 KiB statik `.bss` | `kmalloc/kfree`, 16B hizalama, boundary-tag, first-fit, coalescing, spinlock |
| **Fiziksel/haritalama** | Basit pencere eşlemesi | Tam VMM/paging yöneticisi değil; mevcut tasarım test odaklı |

### Neden “küçük bellek modeli” ifadesi kafa karıştırabilir?

Aynı depoda iki farklı anlam bir arada bulunur:

1. **PDOS/16-bit small memory model** — eski x86 segment/pointer modeli (miras).
2. **VancOs’un küçük/sabit bellek alanları** — 64 KiB kernel heap, 4 süreç slotu, 1MB sanal pencere gibi kasıtlı olarak küçük/sınırlı düzenler.

VancOs dokümanlarında “küçük bellek modeli” denince, 16-bit far/near segment modeli kastedilmiyorsa bunun **“küçük/sabit bellek düzeni”** olarak okunması gerekir.

---

## Hızlı Başlangıç

### 1) Gereksinimler

Tipik Termux/aarch64 geliştirme ortamında:

- `clang`
- `ld.lld` / `lld`
- `make`
- `python3`
- `git`

Hibrit/x64 testleri için:

- `qemu-system-x86_64`
- OVMF firmware dosyaları (scriptler bilinen konumlarda arar)
- `mtools` (FAT16 imaj/disk testleri için faydalı)
- `llvm-readelf` / `readelf` / `objdump` gibi araçlar (debug/inceleme)

> Not: `qemu-system-aarch64` bu cihazda yoksa AArch64 OVMF testleri atlanır/çalıştırılamaz.

### 2) Derleme

```sh
# Varsayılan: Hybrid
./build.sh

# Sadece ARM
./build.sh --target arm

# Sadece Hybrid
./build.sh --target hybrid

# Yardım
./build.sh --help
```

Kısa wrapper’lar:

```sh
./build-arm.sh
./build-hybrid.sh
```

### 3) Temel Testler

```sh
# UEFI dosya/boot bileşenleri
./boot/test.sh

# Rootfs araçları, cc64, pdas/pdld, ucabi, ARM64 testleri
./rootfs/test.sh

# x64 çekirdek + OVMF + sürücüler + SMP + ağ + ses + ucabi
./kernel/compat/test.sh
```

### 4) Yararlı Tekil Testler

```sh
# Gerçek OVMF boot
./kernel/compat/ovmf.sh

# OVMF GOP/VNC
./kernel/compat/ovmfvnc.sh

# SMP/AP
./kernel/compat/x64ap.sh

# ATA/FAT16
./kernel/compat/x64diskboot.sh

# PCI/NE2000/TCP socket
./kernel/compat/x64net.sh

# SB16 PCM
./kernel/compat/x64audio.sh

# UCABI/bridge
./compat/ucabi.sh
```

---

## Build Hedefleri

### `arm` hedefi ne yapar?

`build.sh --target arm` ARM tarafını derler ve rootfs’e koyar:

- `pdpclib` derlenir
- `pcomm`, `bios`, `uemacs`, `cc64` derlenir
- `pdas`, `pdld` (varsa `makefile.native`) derlenir
- SDK `hello` derlenir
- `boot/build.sh` ile `bootaa64.efi` üretilir
- rootfs içine `bios`, `pcomm`, `hello`, `uefi/bootaa64.efi` kopyalanır

**Atlananlar:** `kernel/x64-bin`, `kernel/x64-compiler`, `kernel/x64`, x64 uyumluluk test akışları.

### `hybrid` hedefi ne yapar?

`arm` adımlarına ek olarak:

- `kernel/x64-bin/build.sh`
- `compat/` + `kernel/compat/` dosyalarını `rootfs/compat` altına hazırlar
- `kernel/x64-compiler/build.sh`
- `kernel/x64/build.sh` ve `kernel/x64/efi_build.sh`
- `bootaa64.efi`, `bootx64.efi`, `kernel.elf` rootfs/efi içine yerleştirilir
- `kernel/compat/uefi.sh` ile ikiz UEFI/çekirdek doğrulaması yapılır

### Build Çıktıları (önemli)

| Çıktı | Konum | Açıklama |
|---|---|---|
| `bootaa64.efi` | `boot/` | AArch64 UEFI uygulaması |
| `bootx64.efi` | `kernel/x64/` | x86_64 UEFI uygulaması |
| `kernel.elf` | `kernel/x64/` | x64 çekirdeği (ELF64) |
| `bios` | `generic/` / `rootfs/` | ARM64 BIOS bileşeni |
| `pcomm` | `generic/` / `rootfs/` | Komut işleyici |
| `cc64` | `cc64/` | C derleyicisi |
| `rootfs/` | repo kökü | Derleme çıktılarının çalışma alanı |

---

## Depo Düzeni

| Yol | Ne var? |
|---|---|
| `boot/` | AArch64 UEFI loader (`efi_main.c`, `elf64.c`, `elf_jump.S`) |
| `kernel/x64/` | x64 çekirdek, sürücüler, user programları, linker script, disk araçları |
| `kernel/x64-bin/` | Basit x64 binary/örnekleri |
| `kernel/x64-compiler/` | ARM üzerinde x64 derleyici aracı/demosu |
| `kernel/compat/` | QEMU/OVMF/VNC/SMP/disk/net/audio test scriptleri |
| `compat/` | UCABI wire formatı, bridge, testler |
| `cc64/` | cc64 derleyicisi ve backend kodu |
| `generic/` | `bios`, `pcomm` gibi temel araçlar |
| `memacs/` | `uemacs` |
| `pdas/` | assembler |
| `pdld/` | linker |
| `pdpclib/` | C runtime/kütüphane |
| `sdk/` | örnek uygulama/SDK |
| `rootfs/` | build çıktıları ve test kökü |
| `docs/assets/` | README görselleri |

---

## ARM64 Tarafı

ARM64 tarafı, VancOs’un yerel araç zinciri ve AArch64 UEFI giriş noktasıdır.

### Ana Bileşenler

| Bileşen | Rolü | Durum |
|---|---|---|
| `bios` | Temel BIOS/çalışma ortamı bileşeni | Build/test akışında mevcut |
| `pcomm` | Komut işleyici; `bridge` komutu ile ucabi | Build/test akışında mevcut |
| `uemacs` | Metin editörü | Build/test akışında mevcut |
| `cc64` | C derleyicisi (`-arm64` dahil) | Build/test akışında mevcut; bazı backend sınırları var |
| `pdas` | Assembler | Build akışında mevcut |
| `pdld` | Linker | Build akışında mevcut |
| SDK `hello` | Örnek uygulama | Build akışında mevcut |

### AArch64 UEFI Boot

`boot/bootaa64.efi` bir PE/COFF AArch64 UEFI uygulamasıdır.

- Ortak kaynak: `boot/efi_main.c`
- Makine: AArch64/UEFI akışı
- Amaç: ESP/FAT içinden `\bios` (uzantısız ELF) yüklemek
- Hedef dosya adı `UCA_BOOT_FILE` ile seçilir

`kernel/x64/efi_main.c` aynı ortak loader’ı `\kernel` ve x86_64 makinesi için kullanır.

### ARM-only Hedefin Sınırı

ARM-only hedef, x64 çekirdek/sürücü/OVMF/ucabi testlerini bilerek dışarıda bırakır. Bu bir eksik değil, hedef ayrımıdır. Hibrit özelliklere ihtiyaç varsa `hybrid` seçilmelidir.

---

## x86_64 Tarafı

x86_64 tarafı, VancOs’un “B” çekirdeği ve deneysel OS çekirdeğidir. Çekirdek kaynakları `kernel/x64/` altındadır.

### Boot Yolları

| Yol | Nasıl? | Nerede doğrulandı? |
|---|---|---|
| **PVH / Direct kernel** | `qemu-system-x86_64 -kernel kernel/x64/kernel.elf ...` | `kernel/compat/x64*` testleri |
| **UEFI / OVMF** | `bootx64.efi` ESP’ten `\kernel` ELF’ini yükler, GOP bilgisi aktarır | `kernel/compat/ovmf.sh`, `ovmfvnc.sh` |

### Bellek ve Çalışma Modeli (özet)

`kernel/x64/kernel.c` içindeki temel sabitler:

| Alan | Değer/Anlam |
|---|---|
| User region | `0x400000 .. 0x800000` |
| Process slot | 4 user süreç |
| User page span | süreç başına `0x200000` fiziksel pencere |
| User stack offset | `USTACK_OFF = 0x7F000` |
| Heap başlangıcı (`brk`) | `HEAP_OFF = 0x10000` |
| Kernel stack base | `KSTACK0_TOP = 0x1D0000` (BSS çakışmasından kaçınmak için düzenlenmiş) |

### Kernel Heap

- 64 KiB sabit `.bss` alanı
- 16 bayt hizalı `kmalloc/kfree`
- Boundary-tag + first-fit + coalescing
- Basit spinlock
- Boot self-test: `HEAP OK: kmalloc/kfree reuse`

Bu, gelişmiş bir sanal bellek yöneticisi değildir; küçük çekirdek içi tahsisler için tasarlanmıştır.

### Süreç ve İzolasyon

- ELF64 user program yükleme
- Süreç başına `CR3`/sanal pencere
- `fork`, `exec`, `wait`, `brk`
- PIE ASLR (sanal taban slotları)
- Kullanıcı `#PF` hatasında süreç sonlandırma (çekirdek panik yerine izolasyon)
- `exit` yolunda fd/sock temizliği ve wait eden süreci uyandırma

> Bellek notu: user penceresi exit sırasında agresif `kmemzero` ile temizlenmez; bu yol CR3/map hassasiyeti nedeniyle güvenli minimuma çekildi. Temizlik/yeniden kullanım sonraki exec/load akışına bırakılır.

### Syscall Tablosu (x64 çekirdeği)

Numaralar `compat/ucabi.h` ile paylaşılır. Tüm numaralar her CPU bağlamında aynı kapsamda değildir.

| No | Syscall | BSP x64 çekirdek | AP | Not |
|---:|---|---:|---:|---|
| 1 | `write` | Var | Var | stdout/stderr serial+ekran; fd/socket yazımı |
| 3 | `getpid` | Var | Var | AP özel slot kimliği döner |
| 4 | `gettick` | Var | Var | BSP tick / AP IPI tick |
| 5 | `brk` | Var | Sınırlı/Red | Basit heap büyütme |
| 6 | `fork` | Var | Red | User süreç fork |
| 7 | `exec` | Var | Red | RAM fs veya FAT16’dan ELF |
| 8 | `wait` | Var | Red | Çocuk çıkış kodu |
| 9 | `open` | Var | Red | RAM fs/disk |
| 10 | `read` | Var | Red | Dosya/socket |
| 11 | `close` | Var | Red | fd/socket |
| 12 | `lseek` | Var | Red | Basit seek |
| 13 | `create` | Var | Red | FAT16 yeni dosya |
| 14 | `screen_write` | Var | Var | VGA text |
| 15 | `screen_clear` | Var | Var | VGA clear |
| 16 | `screen_color` | Var | Var | VGA attr |
| 17 | `beep` | Var | Var | PC speaker |
| 18 | `mouse_read` | Var | Red | PS/2 mouse |
| 19 | `mkdir` | Var | Red | FAT16 dizin |
| 20 | `unlink` | Var | Red | FAT16 sil |
| 21 | `rmdir` | Var | Red | FAT16 boş dizin sil |
| 22 | `defrag` | Var | Red | Basit FAT16 defrag |
| 23-28 | `shm/ipc` | Çekirdekte yok | Red | ucabi/bridge host shim tarafında modellenir |
| 29 | `socket` | Var | Red | AF_INET/SOCK_STREAM |
| 30 | `connect` | Var | Red | TCP connect |
| 31 | `send` | Var | Red | TCP send |
| 32 | `recv` | Var | Red | TCP recv |
| 60 | `exit` | Var | Var | Süreç/AP çıkışı |
| 240 | `ping` | Bridge/ABI | - | ucabi test/bridge semantiği |

> “Var” satırları, ilgili testlerin geçtiği kapsam için geçerlidir; genel amaçlı tam POSIX/Windows semantiği anlamına gelmez.

---

## Sürücüler ve Donanım Desteği

| Bileşen | Durum | Kapsam | Sınır |
|---|---|---|---|
| **VGA text** | Çalışıyor | 80x25, kaydırma, imleç, renk attr | Grafik UI değil |
| **UEFI GOP framebuffer** | Kısmi | 1024x768x32, 8x16 bitmap metin çizimi, pixel readback | Tam font atlası, pencere yöneticisi, compositing yok |
| **PS/2 klavye** | Çalışıyor | TR-Q, UTF-8 Türkçe karakterler, VNC keysym uyumu | Tüm klavye düzenleri yok |
| **PS/2 fare** | Çalışıyor | Paket okuma, ters video imleç | Gelişmiş gesture/scroll protokolleri yok |
| **PC speaker** | Çalışıyor | `beep(freq,ms)` | Basit ton |
| **SB16** | Kısmi | DSP, ISA DMA5, 16-bit PCM, IRQ5 ack | Kayıt, mixer, stereo, DSP efektleri yok |
| **ATA PIO + FAT16** | Çalışıyor | open/create/read/write/close/lseek, büyüme, LFN, mkdir/unlink/rmdir/defrag | Modern FS/journaling değil |
| **PCI + NE2000** | Kısmi | PCI tarama, NE2000 ISA, ARP/IPv4/UDP, tek TCP client | Tek kart/tek akış varsayımları |
| **USB** | Yok | - | Sürücü yok |

---

## SMP (Çok Çekirdek)

SMP desteği “deneysel ama doğrulanmış başlangıç” seviyesindedir.

### Ne çalışıyor?

- BSP, LAPIC INIT/SIPI ile AP’yi başlatır.
- AP: 16-bit → 32-bit → 64-bit trampoline.
- AP’nin kendi GDT/TSS/IDT/syscall MSR/CR3 yapısı var.
- AP ring3’te `aphello` çalıştırır.
- AP syscall kapsamı: `write/getpid/gettick/exit` + `screen_write/screen_clear/screen_color/beep`.
- BSP IPI tick sayacı ve AP kullanıcı çıkışı `kernel/compat/x64ap.sh` ile doğrulanır.

### Bilinçli Sınırlar

- AP’de disk/FAT16, ağ, fork/exec/wait/brk yok.
- AP, BSP zamanlayıcısına tam entegre genel amaçlı scheduler değil.
- LAPIC timer bu QEMU ortamında güvenilir ateşlenmediği için tick BSP IPI ile gelir.
- Bu, “tam SMP OS” iddiası değildir.

---

## Ağ

x64 ağ yığını küçük ve test odaklıdır.

### Desteklenenler

- PCI config taraması
- NE2000 ISA (`0x300`)
- ARP
- IPv4
- UDP
- Tek oturumluk TCP istemcisi
- Socket syscall ABI: `socket`, `connect`, `send`, `recv`, `close`

### Test Edilen Senaryo

`kernel/compat/x64net.sh`:

- QEMU socket netdev
- ARP isteği/yanıtı
- UDP ping/pong
- TCP connect/echo

### Eksikler

- DHCP
- DNS
- TCP sunucusu
- Retransmit/windowing
- Çoklu soket/eşzamanlı bağlantı yönetimi
- Gerçek NIC çeşitliliği
- VNC’nin OS içinden sunulması (mevcut VNC QEMU tarafındadır)

---

## A↔B Köprüsü / UCABI

`compat/ucabi.h` ve `compat/ucbridge.c`, ARM64 araçları ile x64 tarafı arasında ortak syscall/wire sözleşmesi sağlar.

### Wire Formatı

| Yapı | Boyut | Alanlar |
|---|---:|---|
| `ucabi_req` | 48 B | `magic`, `version`, `op`, `flags`, `seq`, `arg1..arg4`, `len`, `crc32`, `reserved` |
| `ucabi_resp` | 24 B | `magic`, `version`, `op`, `flags`, `seq`, `status`, `len`, `crc32`, `reserved` |

- Little-endian
- `magic = 'UCAB'`
- `version = 2`
- CRC32 kontrolü
- Monoton `seq` kontrolü

### Köprü Ne Yapıyor?

`ucbridge` bir **host shim**’dir:

- stdin/stdout: 48/24 baytlık frame + payload
- stderr: tanılama
- `pcomm bridge` içinden kullanılabilir

Modellenenler:

- Sanal `fork` / `exec(name,len,pid)` / `wait(pid)` / `exit(code,pid)`
- Bridge fd tablosu (0/1/2 host geçişi; dosya fd’leri bridge’a ait)
- SHM: `shm_create/write/read/destroy`
- IPC: `ipc_send/recv` + `to/from` filtreleri
- Dosya işlemleri: host dosya sistemi üzerinden

### Köprü Ne Değil?

- Gerçek B-kernel transportu değil
- Gerçek context switch/scheduler değil
- Gerçek kernel fd/pid ad alanı değil
- Gerçek paylaşımlı bellek/IPC çekirdek nesnesi değil

Bu ayrım önemlidir: ucabi, protokol/araç entegrasyonu içindir; “iki çekirdek aynı anda tam entegre koşuyor” kanıtı değildir.

---

## cc64 Derleyicisi

`cc64/`, VancOs içinde kullanılan C derleyicisidir. Bazı parçaları generated C olduğundan büyük kalıcı değişiklikler dikkatle yapılmalıdır.

### Desteklenen/Doğrulanan Yönler

- Yerel derleme ve rootfs test akışı
- `-arm64 -s`: AArch64 assembly üretimi
- Scalar FP, sabit tablosu, int↔float dönüşümleri (ARM64 backend kapsamında)
- PE32+ import tablosu ve hesaplanan import directory size
- Bilinmeyen import: fatal yerine uyarı + `kernel32.dll` fallback
- `-arm64` ile `-exe/-obj/-c/-run` bayrak sırasından bağımsız reddedilir
- Win64 callback/x64 float kod üretimi assembly/import düzeyinde test edilir

### Sınırlar

- `cc64.c` generated: büyük yapı değişiklikleri upstream kaynak gerektirebilir.
- Win64 callback ABI tam değil: XMM6-15, rbp korunumu, global stack/taşma, thread-safety eksikleri.
- ARM64: sabit frame varsayımları, NaN float koşulları, NEON/SIMD yok.
- Gerçek Windows’ta PE/DLL/callback çalıştırma bu Termux/QEMU ortamında doğrulanmadı.

---

## Test ve Doğrulama

### Ana Test Komutları

| Komut | Kapsam | Bağımlılık |
|---|---|---|
| `./build.sh --target arm` | ARM-only derleme | clang/make/binutils |
| `./build.sh --target hybrid` | Tam hibrit derleme | + x64/QEMU araçları |
| `./boot/test.sh` | UEFI imaj/bileşen testi | build çıktıları |
| `./rootfs/test.sh` | rootfs araçları, cc64, ARM64 backend, ucabi | build çıktıları |
| `./kernel/compat/test.sh` | x64 kernel, OVMF, GOP, SMP, VNC, disk, net, ses, ucabi | QEMU/OVMF |

### Compat Test Matrisi

| Script | Odak |
|---|---|
| `kernel/compat/uefi.sh` | A/B UEFI/çekirdek ikiz doğrulama |
| `kernel/compat/ovmf.sh` | Gerçek OVMF UEFI boot |
| `kernel/compat/ovmfvnc.sh` | GOP framebuffer/VNC readback |
| `kernel/compat/x64run.sh` | x64 user-mode çalıştırma |
| `kernel/compat/x64longboot.sh` | PVH -> long mode ELF boot |
| `kernel/compat/x64ap.sh` | SMP AP ring3 + IPI |
| `kernel/compat/x64vnc.sh` | QEMU VNC ekran/klavye/fare |
| `kernel/compat/x64diskboot.sh` | ATA PIO + FAT16 |
| `kernel/compat/x64net.sh` | PCI/NE2000 + ARP/IPv4/UDP/TCP socket |
| `kernel/compat/x64audio.sh` | SB16 DSP + DMA5 + IRQ5 |
| `compat/ucabi.sh` | UCABI wire/protokol/bridge/numara uyumu |

### Doğrulama Yorumu

- “Test geçti” = o scriptin kapsadığı senaryo geçti.
- “Gerçek donanımda çalışır” anlamına gelmez.
- “Tam sürücü desteği var” anlamına gelmez.
- VancOs README’si bu ayrımı özellikle korur.

---

## Bilinen Eksikler ve Sınırlar

Bu liste bilerek ayrıntılıdır.

### Donanım/Boot

- Gerçek donanım testi yok. x64 OVMF QEMU’da doğrulandı; AArch64 OVMF bu cihazda `qemu-system-aarch64` yokluğu nedeniyle çalıştırılamadı.
- AArch64 `bootaa64.efi` tam bir ARM64 çekirdeği boot etmiyor; `\bios` ELF yolunu hedefleyen daha küçük bir akış var.
- UEFI GOP temel metin var; tam grafik yığını yok.

### Çekirdek/Bellek/SMP

- AP syscall kapsamı sınırlı; disk/net/fork/exec/wait/brk AP’de yok.
- AP zamanlayıcısı BSP’nin genel scheduler’ı gibi tam entegre değil.
- LAPIC timer yerine BSP IPI tick’i kullanılıyor (QEMU gözlemi).
- Kernel heap 64 KiB sabit; gelişmiş VMM/VMA/ayrı user heap yönetimi yok.
- Exit temizliği güvenli minimumda; tam kaynak ömrü yönetimi değil.

### Sürücüler

- USB yok.
- SB16: PCM çalma var; kayıt/mixer/stereo/efekt yok.
- Ağ: NE2000 + ARP/IPv4/UDP + tek TCP istemci; DHCP/DNS/TCP server/retransmit/windowing/çoklu soket yok.
- Disk: FAT16 odaklı; journaling/modern FS yok.

### A↔B / ABI

- `ucbridge` host shim’dir; gerçek B-kernel transport/context switch değildir.
- Bridge fd/pid/SHM/IPC gerçek kernel nesneleri değildir; protokol modeli olarak çalışır.

### cc64

- Win64 callback ABI tam değil.
- ARM64 NEON/SIMD yok; frame/NaN koşullarında sınırlar var.
- Gerçek Windows’ta PE/DLL/callback çalıştırması bu ortamda doğrulanmadı.
- `cc64.c` generated C; büyük kalıcı düzeltmeler upstream kaynak ister.

---

## Güvenlik/Lisans Notu

VancOs kaynak kodu görülebilir olabilir; bu, her kullanımın otomatik serbest olduğu anlamına gelmez.

- **Gerçek kişiler:** VOKL-1.0 kapsamında geniş kullanım hakkına sahiptir.
- **Şirketler/kurumlar:** değiştirilmemiş kullanım dışında yazılı izin gerekir.
- VOKL-1.0, OSI onaylı açık kaynak lisansı değildir.
- Bu bölüm hukuki tavsiye değildir; bağlayıcı metin `LICENSE` dosyasıdır.

---

## Lisans

Bu depo [`LICENSE`](LICENSE) dosyasındaki **VancOs Özel Kullanım Lisansı (VOKL-1.0)** ile lisanslıdır.

Kısa özet:

- Gerçek kişiler yazılımı kullanabilir, değiştirebilir, dağıtabilir ve satabilir.
- Şirketler yazılımı yalnızca değiştirilmemiş haliyle kullanabilir.
- Şirketlerin kodu/değişiklikleri/türev ürünleri için yazılı izin gerekir.
- Kaynak görünürlüğü, şirketlere ek lisans hakkı vermez.

Depo: <https://github.com/azemyusufyildiz-crypto/vancos>
