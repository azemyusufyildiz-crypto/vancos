# Yapışık ikizler: iki ayrı çekirdek

Amaç: **A** (ARM64) ve **B** (x86_64) birbirinden bağımsız, ikisi de çalışan
iki çekirdek; aralarında QEMU tabanlı tek bir uyumluluk köprüsü. B, ARM
üzerinden derlenir.

```
   A: ARM64 native              B: x86_64
   rootfs/bios                  kernel/vancos-x64.vhd (VancOs)
   dos/pcomm, uemacs, cc64      kernel/x64/kernel.if (çapraz derleme)
   bootaa64.efi                 bootx64.efi
        |                            |
        +-------- QEMU köprüsü -------+
           compat/x64run.sh  (user-mode: tek x64 ELF)
           compat/x64boot.sh (system-mode: tüm x64 çekirdek/VHD)
           compat/x64probe.py (VGA -> PPM)
           x64-compiler/x64cc (ARM'de x64 derleyici)
```

İkizlik şu anlamda: iki çekirdeğin kendi kabuğu, kendi programları ve kendi
UEFI girişi var; ikisi de aynı `kernel/build.sh` ile derlenip doğrulanır.
Biri diğerinin içinde "process" değil, ayrı bir sistem imajıdır. Köprü
süreç/dosya düzeyindedir; paylaşılan syscall ABI yoktur.

## Çekirdek A — ARM64

- Kaynak: `generic/bios.c` → `rootfs/bios` (ELF64 AArch64, uzantısız).
- Kabuk: `dos/pcomm`; yerel programlar `PosExec()` ile çalışır.
- UEFI: `boot/bootaa64.efi` → PE32+ AArch64, `Machine=0xAA64`, `Subsystem=10`.

## Çekirdek B — x86_64

- **Çalışan sistem:** `kernel/vancos-x64.vhd` (orijinal x64 VancOs dağıtımı).
  QEMU system-mode ile boot olur ve `pcomm` kabuğuna düşer.
- **Kendi çapraz derlenmiş ELF'imiz:** `kernel/x64/kernel.if` — ARM host'ta
  `clang --target=x86_64-none-elf` ile üretilir. Multiboot2 başlığı + PVH
  notu taşır; QEMU `-kernel` ile yüklenir. `pvh32.S` GDT → 4KB kimlik eşlemesi
  → PAE + `EFER.LME` (bit 8) + `CR0.PG` → 64-bit CS sırasını izler; serial
  üzerinde `1` (32-bit), `3` (64-bit) ve `boot OK` mesajını basar. Sayfa
  tablolarında 0-4MB supervisor, 4-8MB user (U/S=1); GDT'de ring3 segmentleri
  var. `kernel.c` RAM fs'deki ELF64 dosyalarını yükler, `syscall`
  (MSR_STAR/LSTAR/FMASK) üzerinden syscall sunar ve `usermode.S` ile ring3'e
  geçer. İlk kullanıcı programı `userprog.c`: `user mode OK: syscall write/exit`.
  2. adım: `idt.S` (istisna/PIT stub'ları), 8259A yeniden eşleme (IRQ0 →
  vektör 0x20), PIT ~100 Hz, TSS (ring3'ten kernel yığınına geçiş) ve
  `next_frame()` round-robin zamanlayıcı eklendi. `sys_write` kullanıcı
  tamponunu doğruluyor. 3. adımda her sürece ayrı PML4/PDPT/PD/PT ve `CR3`
  verildi; başlangıç sanal tabanları `0x400000/0x500000/0x600000/0x700000`,
  fiziksel bölgeler ayrı. Zamanlayıcı `CR3` değiştirerek adres uzayı
  izolasyonu sağlıyor. 4. adımda syscall ABI'si büyüdü: `write`(1),
  `getpid`(3), `gettick`(4), `brk`(5), `exit`(60). `usercalls.S` gerçek bir
  C-ABI wrapper katmanı; `userprog2` `brk` ile heap ayırıp oraya yazıyor.
  5. adımda `fork`(6), `exec`(7), `wait`(8) eklendi: 4 süreğe kadar yuva,
  ayrı fiziksel user bölgesi, page table, `CR3`, kernel/user yığını var.
  6. adımda `ramfs.c` RAM dosya sistemi kuruldu: `userprog`, `userprog2`,
  `userbad`, `banner` dosyaları; `open`(9)/`read`(10)/`close`(11) syscall'leri.
  `exec` artık isimle RAM fs'den okuyor. `userbad` kasıtlı olarak kernel
  yığınına yazıp `#PF` tetikliyor; çekirdek ihlali loglayıp süreci öldürüyor.
  7. adımda user ELF'leri PIE (`ET_DYN`, entry `0x0`) oldu; yükleyici sürecin
  sanal tabanını ekliyor. `fork` child'ı ebeveynin tabanında tutuyor çünkü
  PIE yığınındaki mutlak dönüş adresleri farklı tabanda geçersiz olur.
  Sanal pencereler (`0x400000`–`0x700000`) PIT sayacından alınan boot
  entropisiyle rastgele permute edilir; her süreç farklı pencerede, fiziksel
  bölge ve `CR3` ayrı.
  8. A↔B paylaşılan ABI: `compat/ucabi.h` aynı syscall numaralarını ve 48/24
  baytlık CRC'li frame formatını tanımlar. `compat/ucbridge` ARM64 host'ta
  frame'leri gerçek syscall'lere çevirir; `pcomm bridge` testi çalıştırır.
  x64 çekirdeği `UC_SYS_*` sabitlerini doğrudan kullanır.
- UEFI: `kernel/x64/bootx64.efi` → PE32+ x86_64, `Machine=0x8664`, `Subsystem=10`.
  B tarafı ESP'den `.if` uzantılı `kernel` ELF'ini (`uefi64.if`) yükleyip
  çalıştırıyor; A tarafı `boot/bootaa64.efi` aynı kaynak kodu `bios` ELF'iyle
  kullanıyor (`boot/test.sh` iki host testiyle doğrulanır; donanım testi yok).

## ARM üzerinde x64 derleyici

`kernel/x64-compiler/x64cc`:

```sh
./x64cc -o hello64c hello64c.c   # statik x86_64 ELF, uzantısız
./x64cc -S hello64c.c            # x86_64 assembly
qemu-x86_64 ./hello64c           # ARM host üzerinde çalıştırma
```

`pcomm` içinden: `x64cc -o compat/deneme64 compat/hello64c.c` → `x64 compat/deneme64`.

ARM64 hedefi için `cc64 -arm64 -s dosya.c` MCL'yi korur, son katmanı
AArch64 assembly olarak yazar; tamsayı altküme native testi `rootfs/arm64test.sh`.

## Kabuk komutları (pcomm)

```
x64 <program>      x64 ELF'yi qemu-x86_64 ile çalıştırır
x64boot            ikinci çekirdeği QEMU'da boot edip ekran dökümü alır
x64cc <src> [out]  ARM üzerinde x64 ELF derler
uefi               iki UEFI görüntüsünü doğrular
```

## Derleme / test

```sh
kernel/build.sh        # 12 adımlık ana derleme + iki test paketi
kernel/compat/test.sh  # UEFI, user-mode, x64 derleyici, VHD boot
rootfs/test.sh         # ARM64 uygulamaları + köprü komutları
```

## Dürüst sınırlar

- x64 donanımda değil, **QEMU'da sanallaştırılmış** çalışır.
- Kendi x64 `kernel.if`'imiz long mode'a geçip ring3'te süreçleri çalıştırır;
  PIT ile preemptive round-robin, süreç başına `CR3`, `getpid`/`gettick`/`brk`,
  `fork`/`exec`/`wait`, RAM fs ve FAT16 disk (`open`/`read`/`write`/
  `close`/`lseek`, `exec` disk fallback), PIE ASLR ve #PF izolasyon testi var.
  Disk yazma mevcut dosya içine overwrite ile sınırlı; büyüme/yeni dosya/alt
  dizin yok; USB/görüntü/ağ sürücüsü yok. VHD'deki VancOs ayrı,
  daha eksiksiz bir B çekirdeği.
- UEFI: `bootaa64.efi` ESP'den `\bios`, `bootx64.efi` uzantısız `\kernel`
  ELF'ini yükler (`boot/test.sh` iki host testi geçer). Gerçek donanım/OVMF
  boot testi bu cihazda yok; x64 sistem boot'u PVH/QEMU `-kernel` ile yapılır.
- A↔B paylaşılan ABI (48/24 bayt CRC frame) ve `pcomm bridge` var; ancak
  `fork`/`exec`/`wait` tünellenmez, gerçek paylaşımlı bellek/IPC yok.
- `cc64 -arm64` tamsayı altkümede gerçek AArch64 assembly üretir
  (`rootfs/arm64test.sh` native testi geçer); float/SIMD ve Win64 import'ları
  henüz desteklenmez.
