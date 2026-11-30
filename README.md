# VancOs

VancOs, PDOS kaynak ağacından türetilmiş **hibrit bir işletim sistemi deneği**dir.
ARM64 ana çekirdek, x86_64 yan çekirdek; iki taraf QEMU köprüsüyle konuşur.

## PDOS'tan farkı

- PDOS tek hedefli klasik dağıtımdır; VancOs **iki çekirdeği** birlikte taşır.
- `.exe` uzantısı yerine **uzantısız ELF64** kullanılır.
- ARM64 tarafı Termux'ta yerel `clang`/`ld` ile derlenir.
- x64 tarafı PVH/QEMU ile açılır; ayrıca gerçek **x64 UEFI ELF yükleyici** vardır.
- A↔B için paylaşılan syscall ABI ve `pcomm bridge` eklendi.
- FAT16'da okuma, overwrite, küme ayırarak dosya büyütme ve yeni 8.3 dosya oluşturma çalışır.
- Genel amaçlı dağıtım değil; öğrenme/doğrulama platformudur.

## OS'te neler var?

- **ARM64:** `bios`, `pcomm`, `uemacs`, `cc64` (`-arm64` ile gerçek AArch64 assembly), SDK `hello`, `pdas`, `pdld`.
- **x86_64:** ELF64 yükleyici, ring3, IDT, PIT zamanlayıcı, süreç başına `CR3`, `brk`, `fork`/`exec`/`wait`, PIE ASLR, `#PF` izolasyon testi.
- **Çekirdek heap'i:** 64 KiB sabit `.bss` alanında 16 bayt hizalı `kmalloc`/`kfree` (boundary-tag, first-fit, birleştirme); self-test serial'de `HEAP OK`.
- **SMP:** LAPIC INIT/SIPI ile ikinci CPU 16-bit → 32-bit → 64-bit trampoline üzerinden ayağa kalkar; QEMU `-smp 2` ile `SMP OK: AP long mode` doğrulandı. AP çekirdek modunda sayaç tutar.
- **Disk:** ATA PIO + FAT16; `open/create/read/write/close/lseek`, `DISK.TXT`, 2560 baytlık `NEW.TXT` (iki kümeye büyüme), diskten ELF `exec`.
- **UEFI:** `bootaa64.efi` `\bios`'u, `bootx64.efi` uzantısız `\kernel`'ı yükler. Gerçek OVMF'de x64 UEFI → ELF → gerçek `kernel.elf` boot'u doğrulandı (`kernel/compat/ovmf.sh`); ring3, FAT16 ve ELF `exec` UEFI yolunda da çalışır.
- **Köprü:** `compat/ucabi.h`, `ucbridge`, `pcomm bridge`.

## Derleme ve test

```sh
./build.sh
./boot/test.sh
./rootfs/test.sh
./kernel/compat/test.sh
```

## Eksikler

- Gerçek donanım testi yok. x64 UEFI boot gerçek OVMF firmware'inde doğrulandı; AArch64 OVMF testi bu cihazda `qemu-system-aarch64` olmadığı için yapılamıyor.
- UEFI tarafındaki AArch64 `\bios` payload'u hâlâ yalnızca COM1'e mesaj yazan küçük bir test ELF'idir; ARM64 ana çekirdeğin UEFI'den açılması yok.
- USB, görüntü, ses ve ağ sürücüsü yok.
- FAT16'da alt dizin, dosya silme, uzun dosya adı (LFN) ve parça birleştirme yok; kümeler hep ilk boş alandan ayrılır.
- A↔B köprüsü host pipe relay'dir; `fork`/`exec`/`wait` tünellenmez, paylaşımlı bellek/IPC yok.
- `cc64 -exe` kırıktır; ARM64 backend integer altkümedir. Float/SIMD, DLL import ve Win64 callback yok.
- SMP sınırlı: AP yalnızca çekirdek modunda çalışır; kullanıcı zamanlayıcısı, PIT/IRQ ve syscall yolu hâlâ yalnızca BSP'de. Heap sabit 64 KiB ve first-fit; kilit yok, çok CPU'lu eşzamanlı kullanım güvenli değil (`brk` ayrı bir mekanizma). AP boot yalnızca QEMU'da doğrulandı.

Depo: https://github.com/azemyusufyildiz-crypto/vancos
