# VancOs

VancOs, PDOS kaynak ağacından türetilmiş **hibrit bir işletim sistemi deneği**dir.
ARM64 ana çekirdek, x86_64 yan çekirdek; iki taraf QEMU köprüsüyle konuşur.

## PDOS'tan farkı

- PDOS tek hedefli klasik dağıtımdır; VancOs **iki çekirdeği** birlikte taşır.
- `.exe` uzantısı yerine **uzantısız ELF64** kullanılır.
- ARM64 tarafı Termux'ta yerel `clang`/`ld` ile derlenir.
- x64 tarafı PVH/QEMU ile açılır; ayrıca gerçek **x64 UEFI ELF yükleyici** vardır.
- A↔B için paylaşılan syscall ABI ve `pcomm bridge` eklendi.
- FAT16'da okuma ve mevcut dosyaya overwrite yazma çalışır.
- Genel amaçlı dağıtım değil; öğrenme/doğrulama platformudur.

## OS'te neler var?

- **ARM64:** `bios`, `pcomm`, `uemacs`, `cc64` (`-arm64` ile gerçek AArch64 assembly), SDK `hello`, `pdas`, `pdld`.
- **x86_64:** ELF64 yükleyici, ring3, IDT, PIT zamanlayıcı, süreç başına `CR3`, `brk`, `fork`/`exec`/`wait`, PIE ASLR, `#PF` izolasyon testi.
- **Disk:** ATA PIO + FAT16; `open/read/write/close/lseek`, `DISK.TXT`, diskten ELF `exec`.
- **UEFI:** `bootaa64.efi` `\bios`'u, `bootx64.efi` uzantısız `\kernel`'ı yükler.
- **Köprü:** `compat/ucabi.h`, `ucbridge`, `pcomm bridge`.

## Derleme ve test

```sh
./build.sh
./boot/test.sh
./rootfs/test.sh
./kernel/compat/test.sh
```

Depo: https://github.com/azemyusufyildiz-crypto/vancos
