# VancOs

<p align="center">
  <img src="docs/assets/vancos-banner.png" alt="VancOs banner" width="100%">
</p>

VancOs, PDOS kaynak ağacından türetilmiş **hibrit bir işletim sistemi deneği**dir.  
İki yayın hedefi vardır:

- **VancOs ARM** (`./build.sh --target arm`): ARM64/AArch64 yerel araçlar ve `bootaa64.efi`.
- **VancOs Hybrid** (`./build.sh --target hybrid`): ARM64 araçları + x86_64 çekirdeği, `bootx64.efi`, QEMU/OVMF uyumluluk ve ucabi köprüsü.

> Durum: öğrenme/doğrulama platformu. “Tamamlandı” iddiası yok; eksikler aşağıda dürüstçe yazılıdır.

## Hızlı Başlangıç

```sh
# Varsayılan: hibrit
./build.sh

# Sadece ARM hedefi
./build.sh --target arm

# Sadece hibrit hedefi
./build.sh --target hybrid

# Testler
./boot/test.sh
./rootfs/test.sh
./kernel/compat/test.sh
```

## VancOs Sürümleri

| Sürüm | Komut | İçerik | Ne zaman seçmeli? |
|---|---|---|---|
| **VancOs ARM** | `./build.sh --target arm` | `bios`, `pcomm`, `uemacs`, `cc64`, `pdas`, `pdld`, SDK örneği, `bootaa64.efi`, ARM rootfs | ARM64 araç zinciri, AArch64 UEFI denemesi, hafif derleme |
| **VancOs Hybrid** | `./build.sh --target hybrid` | ARM hedefi + x64 kernel.elf, `bootx64.efi`, x64-bin, x64 compiler, QEMU/OVMF uyumluluk, ucabi | x64 çekirdek/sürücü/SMP/ağ/disk testleri, hibrit geliştirme |

## Mimari

<p align="center">
  <img src="docs/assets/vancos-architecture.png" alt="VancOs mimarisi" width="100%">
</p>

## Ekran Görüntüsü (QEMU x64)

<p align="center">
  <img src="docs/assets/vancos-x64-screen.png" alt="VancOs x64 QEMU ekran goruntusu" width="100%">
</p>

> Bu görsel, `qemu-system-x86_64 -kernel kernel/x64/kernel.elf -vnc ...` ile alınan gerçek RFB/VNC framebuffer çıktısından üretilmiştir (QEMU ortamı; gerçek donanım değil).

## PDOS’tan farkı

- PDOS tek hedefli klasik dağıtımdır; VancOs **iki hedef** sunar: ARM ve Hybrid.
- `.exe` uzantısı yerine **uzantısız ELF64** kullanılır.
- ARM64 tarafı Termux’ta yerel `clang`/ld` ile derlenir.
- x64 tarafı PVH/QEMU ile açılır; ayrıca gerçek **x64 UEFI ELF yükleyici** vardır.
- A↔B için paylaşılan syscall ABI ve `pcomm bridge` eklendi.
- FAT16’da okuma, overwrite, küme ayırarak dosya büyütme, yeni 8.3 dosya oluşturma, LFN, dizin/silme/defrag çalışır.
- Genel amaçlı dağıtım değil; öğrenme/doğrulama platformudur.

## OS’te neler var?

- **ARM64:** `bios`, `pcomm`, `uemacs`, `cc64` (`-arm64` ile gerçek AArch64 assembly; scalar FP, sabit tablosu ve int↔float dönüşümleri dahil), SDK `hello`, `pdas`, `pdld`.
- **x86_64:** ELF64 yükleyici, ring3, IDT, PIT zamanlayıcı, süreç başına `CR3`, `brk`, `fork`/`exec`/`wait`, PIE ASLR, `#PF` izolasyon testi.
- **Çekirdek heap’i:** 64 KiB sabit `.bss` alanında 16 bayt hizalı `kmalloc`/`kfree` (boundary-tag, first-fit, birleştirme); self-test serial’de `HEAP OK`.
- **SMP:** LAPIC INIT/SIPI ile ikinci CPU 16-bit → 32-bit → 64-bit trampoline üzerinden ayağa kalkar; kendine ait GDT/TSS/IDT, syscall MSR'leri ve CR3'ü vardır. AP, BSP zamanlayıcısına dokunmadan ring3 `aphello` programını çalıştırır. AP syscall kapsamı bilinçli olarak sınırlıdır: `write/getpid/gettick/exit` + ekran/beep; disk/net/fork/exec/wait/brk gibi BSP syscall'ları AP'de reddedilir. BSP IPI tick sayacı ve AP exit temizliği doğrulanır (`kernel/compat/x64ap.sh`).
- **Sürücüler (x64):** VGA text ekran (80x25, kaydırma/imleç), UEFI GOP framebuffer (1024x768x32; temel 8x16 bitmap metin çizimi, renk blokları + pixel readback; `kernel/compat/ovmfvnc.sh`), PS/2 klavye (TR-Q, UTF-8 Türkçe karakterler), PS/2 fare (ters video imleç), PC speaker (`beep`), Sound Blaster 16 DSP + ISA DMA5 ile 16-bit PCM çalma ve IRQ5 ack (`kernel/compat/x64audio.sh`).
- **Uzaktan erişim:** QEMU VNC sunucusu (5900 RFB, 5700 websocket); gerçek RFB istemcisiyle ham framebuffer, klavye ve fare olayları doğrulandı (`kernel/compat/x64vnc.sh`). VNC QEMU tarafındadır, çekirdeğin kendi ağ yığını değildir.
- **Disk:** ATA PIO + FAT16; `open/create/read/write/close/lseek`, alt dizin, VFAT LFN, silme ve defrag (`syscall 19-22`), `DISK.TXT`, 2560 baytlık `NEW.TXT` (iki kümeye büyüme), diskten ELF `exec`.
- **UEFI:** `bootaa64.efi` `\bios`'u, `bootx64.efi` uzantısız `\kernel`'ı yükler. Gerçek OVMF'de x64 UEFI → ELF → gerçek `kernel.elf` boot'u doğrulandı (`kernel/compat/ovmf.sh`); ring3, FAT16 ve ELF `exec` UEFI yolunda da çalışır.
- **Ağ (x64):** PCI config taraması, NE2000 ISA (`0x300`), ARP, IPv4, UDP ve tek oturumluk TCP istemcisi; socket ABI (`socket`/`connect`/`send`/`recv`/`close`, syscall 29-32) gerçek kullanıcı sürecinden doğrulandı. QEMU socket netdev üzerinde ARP isteği/yanıtı, UDP ping/pong ve TCP connect/echo çalışır (`kernel/compat/x64net.sh`).
- **Köprü:** `compat/ucabi.h` (v2), `ucbridge`, `pcomm bridge`; sürüm, CRC ve monoton `seq` doğrulaması var. **Host shim**: sanal `fork`/`exec(pid)`/`wait`/`exit(pid)`, bridge fd tablosu (0/1/2 geçiş; dosya fd'leri bridge'a ait), paylaşımlı bellek (`shm_create/write/read/destroy`) ve IPC kuyruğu (`ipc_send/recv`, `to/from` filtresi) modellenir. Gerçek B-kernel transport/context switch değildir.

## Lisans

[`LICENSE`](LICENSE) dosyasındaki **VancOs Özel Kullanım Lisansı (VOKL-1.0)** geçerlidir.

- Gerçek kişiler Yazılımı istedikleri gibi kullanabilir, değiştirebilir, dağıtabilir ve satabilir; izin gerekmez.
- Şirketler Yazılımı yalnızca değiştirilmemiş hâliyle kullanabilir. Kod, herhangi bir özellik veya türev ürün için Yazar'dan **yazılı izin** alınmalıdır.
- Bu, OSI onaylı bir açık kaynak lisansı değildir; kaynak kodun görülebilir olması şirketlere ek hak vermez.

## Eksikler

- Gerçek donanım testi yok. x64 UEFI boot gerçek OVMF firmware'inde doğrulandı; AArch64 OVMF testi bu cihazda `qemu-system-aarch64` olmadığı için yapılamıyor.
- UEFI tarafındaki AArch64 `\bios` payload'u hâlâ yalnızca COM1'e mesaj yazan küçük bir test ELF'idir; ARM64 ana çekirdeğin UEFI'den açılması yok.
- USB sürücüsü yok. Grafik mod UEFI GOP ile çalışır; temel 8x16 bitmap metin var ama tam font atlası/pencere yöneticisi yok. Ses: PC speaker `beep` ve SB16 16-bit PCM/DMA5 var; DSP efektleri, stereo, ses kaydı ve kullanıcı ses API'si yok. Bu sürücüler x86 I/O portlarına bağlıdır ve ARM64 tarafında bulunmaz.
- Ağ yığını ARP/IPv4/UDP + tek oturumluk TCP istemcisi ve tek NE2000 ISA kartıyla sınırlı; DHCP, DNS, TCP sunucusu, yeniden iletim/pencereleme, çoklu soket ve kendi VNC sunucusu yok; VNC QEMU tarafında çalışır.
- A↔B köprüsü host pipe shim'dir; `fork`/`exec`/`wait` gerçek süreç/context switch değil, sanal kayıtlar. Bridge fd'leri host fd'lerinden ayrılır ama gerçek B-kernel fd/pid ad alanı değildir; paylaşımlı bellek/IPC host taklididir.
- `cc64 -exe` PE32+ DLL import tablosu ve stub kataloğu çalışıyor (`msvcrt.dll!printf` doğrulandı); `-arm64 -exe` bayrak sırasından bağımsız olarak açıkça reddediliyor (`-s` gerekir). x64 float/SIMD ve Win64 callback kodu (`#pragma $callback`, `$callback`, `-callback`, `qsort`) assembly düzeyinde doğrulandı. Gerçek Windows'ta DLL/callback çalıştırması bu ortamda yok; ARM64'te scalar FP var, NEON vektör işlemleri ve SIMD intrinsic'leri yok.
- SMP sınırlı: AP tek bir ring3 programını kendi sabit CR3'ünde çalıştırır; AP syscall kapsamı bilinçli olarak sınırlı (`write/getpid/gettick/exit` + ekran/beep). AP'de zamanlayıcı, `fork`/`exec`, disk/FAT16 ve ağ/ses syscall'leri yok. LAPIC timer bu QEMU'da ateşlenmediği için AP tick'leri BSP IPI'leriyle gelir. Heap sabit 64 KiB, first-fit ve spinlock'lu; `brk` ayrı bir mekanizma. AP boot yalnızca QEMU'da doğrulandı.

Depo: https://github.com/azemyusufyildiz-crypto/vancos
