# VancOs araç zinciri — Termux/aarch64 notları

Kaynak: `/storage/emulated/0/Download/uca64` (custom.zip hariç kopyalandı).
Kurulum: `pkg install -y clang make binutils`

Orijinal make dosyaları gcc + VancOs'un `pdld` linker'ını bekliyor. Yerel clang/ld
ile çalışması için çalışma kopyasında şu değişiklikler yapıldı:

1. Tüm make dosyalarında `--no-pie` → `-fno-pie` (clang 21 artık `--no-pie` kabul etmiyor).
2. `generic/makebios.a64`:
   - CFLAGS'a `-D__NODECLSPEC__` eklendi (`windows.h` içindeki `__declspec(dllimport)` AArch64'te geçersiz).
   - `LD=ld -e __pdpent --emit-relocs`, bağlama satırından `-s` kaldırıldı
     (GNU ld `-s` ile `--emit-relocs`'u birlikte kabul etmiyor).
   - Tarif satırlarının baştaki 2 boşluğu tab'a çevrildi.
3. `generic/makecomm.a64`:
   - `LD=ld`, bağlamadan `-s` kaldırıldı, tarif satırları tab'a çevrildi.
4. `pdpclib/makefile.a64`:
   - `LD=ld --emit-relocs -e __pdpent`, `-s` kaldırıldı.
   - COPTS'a `-D__GENSHELL__ -DWINNEWMOD -DHAVE_DIR -DLINDIR` eklendi;
     aksi halde `__iob_func`, `__cwd`, `__getmainargs` eksik kalıyor.
5. Sıralama önemli: `pdpclib` önce derlenir (arşivde `a64supa.o` LINUX=1),
   sonra `pcomm` için `a64supa.o` LINUX=0 ile yeniden üretilir; `bios` arşivdeki
   LINUX=1 sürümünü kullanır.

## .exe uzantısı kaldırıldı

Derlenen dosyalar Windows executable değil, **ELF64 AArch64** (`7f 45 4c 46`,
e_machine `0xb7`). `.exe` yalnızca VancOs'un DOS geleneğiydi. Şu değişiklikler yapıldı:

- `generic/bios.c`: komut adı girildiğinde önce uzantısız dosyayı `fopen` ile dener;
  yoksa eski davranış olarak `.exe` ekler (geriye uyumluluk).
- `generic/makebios.a64`: çıktı `bios.exe` → `bios`.
- `generic/makecomm.a64`: çıktı `pcomm.exe` → `pcomm`.
- `generic/pcomm.c`: iki komut yolunda da önce uzantısız dosyayı dener; yoksa
  eski `\DOS\...exe` davranışına düşer.

`./build.sh` tüm sırayı tekrarlar.

Smoke test:
```
mkdir -p ~/vancos-smoke && cp generic/bios generic/pcomm memacs/uemacs ~/vancos-smoke/
cd ~/vancos-smoke && printf 'pcomm\ndir\nexit\nexit\n' | ./bios
```

## Kabuk (pcomm) iyileştirmeleri

- Bilinmeyen komut artık sessiz kalmıyor: `unknown command: <ad>`.
  `__os->XPosExec == NULL` kontrolü eklendi; bios bu vektörü sağlamadığı için
  eskiden sessizce çöküyordu.
- `help` açıklamalı komut listesi gösteriyor.
- Yeni komutlar: `echo [metin]`, `cls`, `ver`.

## uemacs (native editor)

- `memacs/makefile.native`: BIVA (`__USEBIVA__`) + `pgastart.o` + `pdplinux.a`
  ile derlenir; çıktı uzantısız `memacs/uemacs`.
- `bios/exeload.c`: ELF import thunk'ında `__getmainargs` artık bios'un
  `cmd` tabanlı `getmainargs` fonksiyonuna bağlanıyor. Böylece child
  programlar komut satırı argümanlarını alabiliyor (`uemacs dosya.txt`).
- Argüman aktarımı olmadan editör "No file name" diyordu; düzeltildi.

Test (editör dosyayı açıp kaydediyor, sonra bios'a dönüyor):
```
cd ~/vancos-smoke
( printf 'uemacs editme.txt\n'; sleep 1; printf 'merhaba\030\023\030\003'; sleep 1; printf 'exit\n' ) | ./bios
cat editme.txt   # merhaba
```

Not: Boru (pipe) ile tüm girdi aynı anda verilirse bios'un `fgets` tamponu
sonraki tuşları yutar; gerçek kullanımda (terminal) girdi parça parça geldiği
için sorun yok. Testte `sleep` kullanılması bu yüzden.

## Kabuktan program çalıştırma (XPosExec)

- `generic/bios.c`: `run_program()` yardımcı fonksiyonu ana döngüdeki
  yükleme/çalıştırma kodundan ayrıldı.
- Yeni `PosExec()` şunları yapıyor: `parmblock->cmdtail` değerini `cmd`
  globaline kopyalar (child argümanları böyle alır), dosyayı önce verilen
  yolda sonra `./dos/`, `../dos/`, `../` altında bulur, `run_program()` ile
  çalıştırır.
- OS vektöründeki boş `XPosExec`, `PosGetCommandLine`, `PosGetReturnCode`
  girdileri dolduruldu. Böylece `pcomm` içinden başka programlar açılabiliyor.

Test:
```
( printf 'pcomm\n'; sleep 1; printf 'uemacs deneme.txt\n'; sleep 1; \
  printf 'merhaba\030\023\030\003'; sleep 2; printf 'exit\nexit\n' ) | ./bios
cat deneme.txt   # merhaba
```

## cc64 — kendi derleyicisi (native)

Kaynak: `cc64/cc64.c` (~36 bin satır, public domain). Windows/x64 odaklı
"BCC" toy C derleyicisi; AArch64 backend'i yok. Yine de **kendisi** yerel
ELF AArch64 olarak derlenip bios altında çalışıyor:

- `cc64/makefile.native`: clang + BIVA + `pgastart.o` + `pdplinux.a`.
- `cc64/cc64.c` içinde `#undef time` / `#undef ctime` eklendi; pdpclib'in
  `__os->Xtime` makroları kaynaktaki alan adlarıyla çakışıyordu.
- Çıktı: uzantısız `cc64/cc64` (~2.4 MB ELF64 AArch64).

Test:
```
cp cc64/cc64 ~/vancos-smoke/
cd ~/vancos-smoke
printf 'cc64\nexit\n' | ./bios      # BCC usage mesaji
printf 'cc64 -s hello.c\nexit\n' | ./bios   # hello.asm (x64)
```

Kısıt: varsayılan `-exe` modu `msvcrt.dll` vb. için `LoadLibraryA`
çağırıyor; Linux/AArch64'te DLL olmadığı için "Can't load search lib"
hatası veriyor. `-s` (assembly) ve `-obj` yolu çalışıyor. Tam exe üretimi
için DLL yükleyicisinin taklit edilmesi veya x64 linker'a geçilmesi lazım.

## Kabuk: komut geçmişi

- `generic/pcomm.c`: 32 kayıtlık geçmiş eklendi.
  - `Ctrl-P` / `Ctrl-N` (ve ok tuşları `\033[A` / `\033[B`) geri/ileri.
  - `history` listeler, `!!` son komutu, `!n` n'inci komutu tekrarlar.
  - pişmiş terminalde ok tuşları Enter'a kadar gelmediği için Ctrl-P/N
    önerilen yöntem.
- Test: `pcomm → echo merhaba → history → !! → !1` çalıştı.

## Uygulama SDK'sı ve rootfs

- `sdk/makefile.app`: `make -f makefile.app APP=hello SRCS=hello.c`
  ile `pgastart.o` + `pdplinux.a` kullanarak uzantısız ELF64 AArch64 üretir.
- `sdk/hello.c`: argümanları `argv[]` ile alan örnek uygulama.
  `pcomm → hello Merhaba dunya` test edildi (`argv[1] = Merhaba`).
- `rootfs/`: bios buradan başlatılır, programlar `dos/` altındadır.
  `build.sh` son adımda tüm binary'leri buraya kopyalar.

## rootfs arama düzeltmesi

- `generic/bios.c`: ana döngü, komutu önce `""`, `./dos/`, `../dos/`, `../`
  yollarında arıyor; yoksa `.exe` ekliyor. Böylece `rootfs/dos/pcomm`
  uzantısız çalışıyor.
- `generic/pcomm.c`: artık kendi başına `.exe` / `\DOS\` üretmiyor;
  aramayı `PosExec()`'e bırakıyor.
- `rootfs/test.sh`: ver/help, SDK hello, geçmiş ve cc64 testlerini tek
  komutla çalıştırıyor (hepsi geçti).

## Yerel assembler / linker (pdas, pdld)

- `pdas/makefile.native`, `pdld/makefile.native`: clang + GNU as + ld ile
  uzantısız ELF64 AArch64 araçlar üretir.
- `pdld/src/elf.h`: `Elf32_*` tipleri `unsigned long` → `unsigned int`
  düzeltildi (AArch64 LP64'te 32-bit ELF başlıkları bozuluyordu).
- İkisi de `pgastart.o` + `-e __crt0` ile bağlanır; bios altında argümanları
  `cmd` üzerinden alırlar (`pdas --help`, `pdld --version` doğrulandı).
- `pdas` içindeki `gen` tablo üreticisi doğrudan Linux'ta çalıştığı için
  `linstart.o` + `_start` ile ayrı bağlanır.
- Sınır: `pdas` i386/x86-64 sentaksı üretir; AArch64 assembler değil.
  `pdld` ise yerel AArch64 host'ta i386/ELF/COFF/Mach-O çıktı yapabilir.

## AArch64 UEFI boot iskeleti

- `boot/efi_main.c`: elle tanımlanmış minimal UEFI tipleri; `ConOut->
  OutputString` ile konsola mesaj basar.
- `boot/build.sh` + `lld-link.rsp`: clang `--target=aarch64-unknown-windows-msvc`
  + lld-link `/subsystem:efi_application /machine:arm64` ile PE32+ üretir.
- Çıktı `boot/bootaa64.efi` (2048 bayt): `MZ`, `PE\0\0`, `Machine=0xAA64`,
  `Subsystem=0x0A`, ImageBase `0x400000`. Kod tablo ofsetleri disassembly
  ile doğrulandı (`ldr x0,[x1,#0x40]`, `ldr x8,[x0,#0x08]`, `blr x8`).
- **Sınır:** ELF yükleyici yok; sadece "merhaba" basıyor. Bu cihazda
  QEMU/UEFI olmadığı için gerçek boot testi yapılamadı. Secure Boot için
  imza da yok. Ayrıntı `boot/README.md`.

Multiboot2 x86/GRUB protokolüdür; ayrı `~/x64-multiboot2-dev` dizininde
deneme ELF'i var (orada da boot testi yapılamadı).

## Yapışık ikizler: iki ayrı çekirdek + iki UEFI + ARM'de x64 derleyici

Mimari ayrıntıları `kernel/README.md`, tek komutluk derleme `kernel/build.sh`.

- **Çekirdek A (ARM64):** `rootfs/bios` + `dos/pcomm`; UEFI girişi
  `boot/bootaa64.efi` (PE32+, Machine=0xAA64, Subsystem=10).
- **Çekirdek B (x86_64):** çalışan sistem `kernel/vancos-x64.vhd` (VancOs); UEFI
  girişi `kernel/x64/bootx64.efi` (PE32+, Machine=0x8664, Subsystem=10).
  Artık PE iskeleti değil: ESP'den uzantısız `\kernel` ELF'ini okuyup
  PT_LOAD + bss yükler, ExitBootServices sonrası entry'a dallar.
  Ayrıca ARM host'ta çapraz derlenen `kernel/x64/kernel.elf` var; PVH ile
  long mode'a geçip **iki** gömülü ELF64'ü ring3'te çalıştırıyor
  (`write`/`exit`), PIT ile round-robin zamanlayıcı yapıyor.
- **ARM üzerinde x64 derleyici:** `kernel/x64-compiler/x64cc` → uzantısız
  statik x86_64 ELF; `-S` x64 assembly, `-c` obje üretir.
- **Köprü:** QEMU user-mode (`compat/x64run.sh`) + system-mode
  (`compat/x64boot.sh`, `compat/x64probe.py`).

 Kurulum: `pkg install -y qemu-user-x86-64 qemu-system-x86-64-headless`.

`pcomm` komutları: `x64 <program>`, `x64boot`, `x64cc <src> [out]`, `uefi`.

Doğrulama — `kernel/build.sh` (12 adım + 2 test paketi) tamamı geçti:
```
compat/uefi.sh                       → bootaa64.efi 0xAA64 + bootx64.efi 0x8664
kernel/compat/test.sh                → hello64 + hello64c + VHD boot + derleyici
                                       + x64longboot.sh (long mode + ring3)
pcomm → x64 compat/hello64           → "hello from x64"
pcomm → x64cc ... → x64 ...          → "x64 C, ARM uzerinde derlendi"
pcomm → uefi                         → iki PE/COFF doğrulaması
rootfs/test.sh                       → ARM64 testleri + köprü testleri
```
VHD boot'u QEMU monitor `screendump` ile doğrulandı (864015 bayt PPM;
ekranda VancOs `welcome to pcomm` kabuğu).

PVH stub hatası: `EFER.LME` bit 8 (0x100) yerine 0x1000 (SVME) yazılmıştı;
sayfalama 4-level yerine PAE yürüyüşü yapıp `0x100159` talimat getirmesinde
#PF veriyordu. 0x100 + 4KB kimlik eşlemesiyle düzeltildi: serial `1` → `3`
→ `VancOs x64 kernel: boot OK (VGA + COM1)`. `compat/x64longboot.sh` bunu
otomatik doğruluyor.

Ring3/syscall zinciri: GDT'ye DPL=3 kod/veri segmentleri, PT2/PT3'e U/S=1,
`MSR_STAR` (high=0x20 → SYSRET CS=0x30/SS=0x28; low=0x08 → SYSCALL CS=0x08),
`MSR_LSTAR` ve `MSR_FMASK` eklendi. İki tuzak: (1) `syscall_entry` içinde AX
segment yüklemesi syscall numarasını 0x20'ye bozuyordu — numara artık AX
değişmeden önce yığına kaydediliyor; (2) SYSRET segmentleri STAR[63:48] =
0x20 olmadan CS=0x13/SS=0x0b dönüyordu. Serial çıktısı:
`boot OK` → `entering ring3` → `user mode OK: syscall write/exit from x64 kernel`
→ `user exit`. `x64longboot.sh` bunları doğruluyor.

2. adım (IDT + zamanlayıcı): `idt.S` istisna (0/6/13/14) ve PIT (0x20) stub'ları;
`idt_init()` 256 gate + `lidt`; 8259A IRQ0 → 0x20, PIT ~100 Hz; GDT 0x38 64-bit
TSS (`ltr`) ile ring3'ten kernel yığınına geçiş. FMASK=0x200 syscall sırasında
IF'ı kapatıyor. `next_frame()` round-robin: IRQ cercevesini sürecin `frame`'ine
kaydedip sıradakinin cercevesine `sched_iret()` ile iretq yapıyor. İki süreç:
`userprog` @0x400000 / yığın 0x47F000 / kernel yığın 0x150000; `userprog2`
@0x500000 / 0x57F000 / 0x154000. Serial: iki mesaj → `TTTT...` tick'leri →
iki `user exit`. Ayrıca `sys_write` artık tamponun 4-8MB user aralığında
olduğunu doğruluyor (kernel belleği okuma açığı kapandı).

3. adım (adres uzayı izolasyonu): her süreç için ayrı `proc_pml4/pdpt/pd/pt`
dizileri kuruldu. 0-4MB kernel eşlemesi (pt0/pt1) ortak; 4-6MB sanal aralık
sürecin kendi 2MB fiziksel sayfasına gidiyor. `userprog2.ld` artik 0x400000'i
kullanıyor; ikinci ELF fiziksel 0x600000'e yükleniyor. `paging_init()` boot CR3
aktifken tabloları dolduruyor; ilk girişte ve `next_frame()` içinde `load_cr3()`
çağrılıyor. QEMU `-d int` log'unda long-mode sırasında iki farklı CR3
(0x14e000 / 0x14f000) doğrulandı. `user #PF` yolu kullanicidan gelen 14.
vektörü yakalayıp ihlal eden süreci sonlandırıyor (şu an tetiklenmiyor,
altyapı hazır). `x64longboot.sh` iki ELF'in de 0x400000 entry'sini ve iki
farklı CR3'ü doğruluyor.

4. adım (syscall ABI): nr=1 `write`, nr=3 `getpid`, nr=4 `gettick`,
nr=5 `brk`, nr=60 `exit`. `brk` sanal `0x410000`'den başlar; yeni sayfalar
sıfırlanır ve sanal adres üzerinden yazılır (CR3 o sürecindir). Kullanıcı
tarafında inline asm yerine `usercalls.S` C-ABI wrapper'ları var: syscall
caller-saved yazmaçları bozduğu için inline asm ile C, RAX/RDI değerlerini
yanlış okuyordu. Ayrıca `syscall_entry` artık C'ye çağırmadan **önce**
`current_kernel_top` ile kernel yığınına geçiyor; eskiden `call` ve C
prologue kullanıcı yığınının üzerine yazıyordu. Bu iki hata `brk` ve
`put_hex` çıktısını bozuyordu; düzeltme sonrası serial:
`userprog pid=0x...0 ticks=0x...2`, `userprog2: brk heap OK`, iki `user exit`.

5. adım (süreç yönetimi): nr=6 `fork`, nr=7 `exec`, nr=8 `wait`; `MAX_PROCS=4`,
süreç başına 2MB fiziksel user bölgesi (0x400000,0x600000,0x800000,0xA00000),
ayrı PML4/PDPT/PD/PT, `CR3`, kernel yığını (`KSTACK(n)`, 16KB aralıklı) ve
`frame`. `fork` 0-12MB boot kimlik eşlemesinde `rep movsb` ile user sayfalarını
kopyalar, çocuk için `sys_rip`/`sys_rfl` ve kaydedilmiş 15 GPR'den yeni
`iretq` çerçevesi kurar. `exec` gömülü `userprog`/`userprog2` ELF'ini hedef
sürecin fiziksel bölgesine yükler. `wait` ebeveyni `state=2` yapıp bloklar;
`exit` çocuk bitince `frame[14]`'e çıkış kodunu yazıp ebeveyni uyandırır.
Yeni tuzak: syscall'ın kullandığı kernel yığını ile yeni çerçeve çakışmasın
diye çerçeveler `FRAME_SAFE_OFF` (8KB) aşağıya alındı; aksi halde RIP=3,
CS=8 ile #UD (vec=6) geliyordu. Serial: `exec OK`, `userprog2: wait OK`,
üç `user exit`.

Tuzaklar: 64-bit TSS tanımlayıcısında taban bit 16'da (segment like bit 32
değil); IDT gate CS'i 0x08 (32-bit) değil 0x18 (64-bit) olmalı; `sched_iret`
yığın düzeninde GPR'lar f[0..14], yer tutucular f[15..16], RIP f[19]. ELF
yükleme/yığın hazırlığı boot CR3 kimlik eşlemesiyle yapılır; PIE ASLR'de
sanal taban `vbase` eklenir, fiziksel adres ayrı tutulur. Kernel yığınları
`.bss`/sayfa tablolarının üzerine yazmasın diye `KSTACK0_TOP=0x180000`.

Yeni tuzaklar: PIE `call` yığına mutlak dönüş adresi bırakır; `fork` child'ı
başka sanal tabana taşınırsa bu adres bozulur ve #PF gelir. Çözüm: child
ebeveynin `vbase`'ini miras alır, yalnız fiziksel sayfaları kopyalanır ve
sayfa tablosu (`remap_proc_window`) child'in bölgesine göre kurulur. PIE ELF
`ET_DYN`, entry `0x0` olmalı; yükleyici `e_type=2` veya `3` kabul eder.
Rastgele `vbase` eklenince `paging_init` de page table'ları **slot indeksine
değil** `win[i]` penceresine göre kurmalı; aksi halde boot'ta ilk süreçler
#PF alır (5/5 test geçti). Entropi PIT ch0 latch okumasından gelir; QEMU'da
çalıştırmalar arası değişir ama aynı çıkması da olası (kriptografik değil).

Kendi x64 çekirdeğinde gerçek disk yolu da var: ATA PIO (IDE primary master,
28-bit LBA) + tek bölümlü FAT16 kök dizini. `disk.img` 16 MB olarak
`mformat -i disk.img -c 4` ile üretilir: 8 MB/4 sektör mtools'u FAT12'ye
düşürüyor, 16 MB gerçek FAT16 veriyor (`-F` FAT32 üretir, `-4` tek başına
FAT16 garanti etmez). `open/read/close/lseek` RAM fs'e ek olarak diskten de
okur; `write(fd,...)` disk fd'sine ATA `CMD_WRITE_SECTORS` ile **yerinde
overwrite** yapar (mevcut boyutu aşmaz, yeni küme/dosya ayırmaz). `exec` disk
fallback'i diskten 7 KB'lık `UWRITE` ELF'ini yükler. `cc64` artık `-arm64`
seçeneğiyle **gerçek AArch64 assembly** üretiyor: lexer/parser/MCL aynen
kalır, son metin katmanı MCL opcode'larını AArch64'e çevirir; tamsayı altküme
(aritmetik, yerel değişken, döngü, karşılaştırma, çağrı, bölme/mod, string
tablosu) native ELF olarak derlenip çalıştırılıyor (`rootfs/arm64test.sh`).
Float/SIMD, DLL import'ları ve raw x86/Win64 parçaları henüz çevrilmiyor.

Sınır: x64 sanallaştırılmış çalışır. A ve B artık **aynı syscall numaralarını**
(`compat/ucabi.h`) ve 48/24 baytlık CRC'li frame protokolünü paylaşıyor;
`compat/ucbridge` ARM64 host'ta bu frame'leri gerçek host syscall'lerine
çeviriyor, `pcomm bridge` komutu testi çalıştırıyor. `fork`/`exec`/`wait`
köprü üzerinden taşınmaz (-1); B çekirdeği bunları yerel uygular.
`boot/` tarafında A ve B'nin paylaştığı UEFI ELF64 yükleyici var: A ESP'den
`\bios` (EM_AARCH64), B `\kernel` (EM_X86_64) okur; ET_EXEC doğrulanır,
PT_LOAD + bss yüklenir, ExitBootServices sonrası entry'a dallanır. Host testi
`boot/test.sh` iki gerçek ELF üzerinde çalışır; donanım/OVMF boot testi yok.
Süreçler ayrı CR3 ile izole; RAM fs, dosya syscall'leri, PIE ASLR,
heap/fork/exec/wait ve kasıtlı #PF izolasyon testi var.

## Hâlâ eksik olan (bu ortamda tam yapılamayan)

- **Süreç izolasyonu / bellek koruması:** kendi x64 çekirdeğinde U/S sayfa
  ayrımı, ring3, IDT, PIT, 4 süreğe kadar round-robin, süreç başına CR3,
  `brk` heap, `fork`/`exec`/`wait`, RAM fs + FAT16 disk, PIE ASLR ve kasıtlı
  ihlalde #PF var. Diskte mevcut dosyalara overwrite yazma var; büyüme,
  yeni dosya ve alt dizin yok.
- **Sürücüler:** UEFI ELF yükleyici ve ATA PIO/FAT16 okuma/yazma var;
  USB/görüntü/ağ sürücüsü yok.
- **ARM64 kod üreten derleyici:** `cc64 -arm64` tamsayı altküme için gerçek
  AArch64 üretiyor ve native testten geçiyor; float/SIMD, DLL import'ları ve
  Win64 callback/shadow-space kuralları eksik. Self-hosting henüz yok.
- **ARM64 tarafında gerçek donanım önyüklemesi:** UEFI ELF yükleyici kod ve
  host testi düzeyinde doğrulandı; EDK2 firmware / donanım yokluğundan gerçek
  boot testi yapılamadı. ARM64 çekirdek hâlâ Termux içinden başlatılıyor.
  (x64 tarafı QEMU'da boot ediliyor.)
