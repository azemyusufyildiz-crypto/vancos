# VancOs

[English](README.md) | [Türkçe](README.tr.md)

<p align="center">
  <img src="docs/assets/vancos-banner.png" alt="VancOs banner" width="100%">
</p>

VancOs, PDOS kaynak ağacından türetilmiş **ARM-öncelikli bir işletim sistemi deneyidir**.

Bu GitHub deposu **VancOs ARM** deposudur (aktif/varsayılan, ARM-only). x64 yerel ağacı workspace'ten yedeklenip kaldırıldı; hybrid yerel ağaç varsa sadece **deneysel** yerel referanstır, GitHub ARM reposuna eklenmez.

## VancOs Varyantları (3 OS ağacı)

| Varyant | Yol (yerel workspace) | Durum | Amaç |
|---|---|---|---|
| **VancOs ARM** | `vancos-dev` | **Aktif** | ARM64 araç zinciri/userland + `bootaa64.efi`. Ana geliştirme deposu budur. |
| **VancOs x64** | yerel yedek kaldırıldı | Yedeklenip silindi | Yerel `../vancos-x64` yedek alındıktan sonra silindi; GitHub ARM reposunda yok. |
| **VancOs Hybrid** | `../vancos-hybrid` (yerel) | **Deneysel** | Birleştirilmiş ARM+x64 yerel ağaç; GitHub ARM reposuna eklenmez, sadece deneysel yerel çalışma için tutulabilir. |

> Yedek alınmadan hiçbir şey silinmedi. Bölme öncesi yedek: `/data/data/com.termux/files/usr/tmp/opencode/vancos-dev-backup-before-x64-split-20261201-013008.tar.gz`.

> **Dürüst durum özeti**
> - **Aktif:** VancOs ARM (`bios`, `pcomm`, `uemacs`, `cc64`, `pdas`, `pdld`, SDK `hello`, `bootaa64.efi`, rootfs).
> - **Deneysel:** `kernel/arm64` QEMU `virt` iskeleti derleniyor; bu cihazda `qemu-system-aarch64 11.1.3` ile smoke testi geçiyor. PPI30 timer IRQ preemption, per-process TTBR0/ASID, statik `ET_EXEC` `fork/wait/spawn/exec` ve Virtio-MMIO v1/v2 QEMU smoke’ta çalışıyor; kapsamlı stress/gerçek ARM donanım doğrulaması yok.
> - **Bu ARM-only repoda yok:** x64 çekirdek/sürücüler/SMP/networking/ucabi bridge. x64 yerel ağaç yedekten geri yüklenebilir; hybrid yalnız yerel/deneysel tutulabilir.
> - **Tam ARM OS iddiası yok.**

## Bu Repo Ne İçin?

Bu repo şunlar içindir:

- PDOS benzeri araçları ARM64 üzerinde derlemek/çalıştırmak
- AArch64 UEFI önyükleme yolunu deneysel olarak doğrulamak
- ARM userland ve araç zincirini küçük, test edilebilir adımlarla ilerletmek
- Gerçek durumunu dürüstçe belgeleyen bir öğrenme/deney platformu sunmak

Bu repo şunlar için **değildir**:

- Üretime hazır bir işletim sistemi
- Tam donanım desteği iddiası
- Bu ARM-only GitHub reposuna x64/hybrid kod eklemek

---

## Hızlı Başlangıç

### Gereksinimler

ARM tarafı için tipik araçlar:

- `clang`
- `lld` / `ld.lld`
- `llvm-objcopy` / `objcopy`
- `make`
- `python3`
- `git`

İnceleme için faydalı:

- `llvm-readelf` / `readelf` / `objdump`

### Derleme

```sh
# Varsayılan: ARM
./build.sh

# Açık ARM
./build.sh --target arm

# Yardım
./build.sh --help
```

### Temel Testler

```sh
# ARM UEFI loader kontrolleri
./boot/test.sh

# ARM rootfs/userland kontrolleri
./rootfs/test.sh

# Deneysel ARM64 kernel build + QEMU smoke
./kernel/arm64/build.sh
./kernel/arm64/test.sh
```

---

## Ekran Görüntüsü

<p align="center">
  <img src="docs/assets/vancos-arm64-qemu-smoke.png" alt="VancOs ARM64 QEMU smoke" width="720">
</p>

<sub>QEMU `virt/cortex-a57`, seri smoke: `spawnuser`, `execelf /bin/helloelf`, `ps`, `fork/wait`, PPI30 timer IRQ preemption (deneysel). Bu görsel gerçek framebuffer yakalaması değil, seri smoke çıktısının görselleştirmesidir.</sub>

---

## Mimari

```text
                        +---------------------------+
                        |      VancOs ARM Repo      |
                        +-------------+-------------+
                                      |
                         +------------v-------------+
                         |        ARM64 Tarafı      |
                         |  araçlar + UEFI loader   |
                         |  + deneysel kernel/arm64 |
                         +--------------------------+
```

- **İki hedef felsefesi (tarihsel):** ARM-only veya ARM+x64 Hybrid. Bu repo ARM-only’dir.
- **`.if` uzantılı ELF64:** VancOs çalıştırılabilirleri `.if` uzantılı ELF64 binary formatı; dosyalar `.if` uzantısı kullanır. Windows PE çıktısı ayrı `cc64 -exe` hedefidir.
- **Öğrenme odaklı:** Büyük iddialar yerine küçük çalışan parçalar ve test betikleri.
- **Dürüst dokümantasyon:** “Çalışıyor” denilen şeyin hangi ortamda doğrulandığı yazılır.

### PDOS’tan Farklar

| Alan | PDOS | VancOs |
|---|---|---|
| Hedef | Klasik tek hedefli dağıtım yaklaşımı | Tarihsel olarak iki hedef; bu repo ARM-only |
| Çalıştırılabilir format | Klasik `.exe` odaklı kullanım | `.if` uzantılı ELF64; cc64 ayrı PE hedefi |
| ARM64 tarafı | - | Termux/aarch64 üzerinde `clang`/`ld` ile native build |
| x64 tarafı | - | Bu ARM-only repoda yok; yerel yedek/deneysel ağaçlarda |
| Dokümantasyon | - | Dürüst durum, sınırlar ve test kapsamı açık yazılır |

---

## Derleme Çıktıları

`build.sh --target arm` (varsayılan) ARM tarafını derler ve çıktıları rootfs’e koyar:

- `pdpclib` derler
- `pcomm`, `bios`, `uemacs`, `cc64` derler
- `pdas`, `pdld` derler (varsa `makefile.native`)
- SDK `hello` derler
- `boot/build.sh` ile `bootaa64.efi` üretir
- çıktıları `rootfs/` içine kopyalar, `rootfs/efi/bootaa64.efi` dahil

| Çıktı | Konum | Açıklama |
|---|---|---|
| `bootaa64.efi` | `boot/` | AArch64 UEFI uygulaması |
| `bios` | `generic/` / `rootfs/` | ARM64 BIOS bileşeni |
| `pcomm` | `generic/` / `rootfs/dos/` | Komut işlemci |
| `cc64` | `cc64/` / `rootfs/dos/` | C derleyicisi |
| `pdas` / `pdld` | `pdas/`, `pdld/`, `rootfs/dos/` | Assembler/linker |
| `kernel.if` | `kernel/arm64/` | Deneysel ARM64 kernel ELF64 |
| `rootfs/` | repo kökü | Build çıktısı / test çalışma alanı |

---

## Depo Yerleşimi

| Yol | İçerik |
|---|---|
| `boot/` | AArch64 UEFI loader (`efi_main.c`, `elf64.c`, `elf_jump.S`) |
| `kernel/arm64/` | Deneysel AArch64 kernel (bkz. `kernel/arm64/README.md`) |
| `cc64/` | cc64 derleyici ve backend kodu |
| `generic/` | `bios`, `pcomm` gibi çekirdek araçlar |
| `memacs/` | `uemacs` |
| `pdas/` | Assembler |
| `pdld/` | Linker |
| `pdpclib/` | C runtime/kütüphanesi |
| `sdk/` | Örnek uygulama/SDK |
| `rootfs/` | Build çıktıları ve test kökü |
| `docs/assets/` | README görselleri |

Bu ARM-only repoda olmayanlar: x64 artifact’leri yalnız yedeklerde/yerel deneysel ağaçlarda bulunur; açık karar olmadan GitHub ARM reposuna geri eklenmez.

---

## ARM64 Tarafı

ARM64 tarafı, VancOs’un aktif native araç zinciri ve AArch64 UEFI giriş noktasıdır.

### Ana Bileşenler

| Bileşen | Rol | Durum |
|---|---|---|
| `bios` | Temel BIOS/runtime ortam bileşeni | Build/test akışında mevcut |
| `pcomm` | Komut işlemci | Build/test akışında mevcut |
| `uemacs` | Metin editörü | Build/test akışında mevcut |
| `cc64` | C derleyicisi (`-arm64` dahil) | Build/test akışında mevcut; backend sınırları var |
| `pdas` | Assembler | Build akışında mevcut |
| `pdld` | Linker | Build akışında mevcut |
| SDK `hello` | Örnek uygulama | Build akışında mevcut |

### AArch64 UEFI Boot

`boot/bootaa64.efi`, PE/COFF AArch64 UEFI uygulamasıdır.

- Ortak kaynak: `boot/efi_main.c`
- Amaç: ESP/FAT üzerinden `\bios` (uzantısız ELF) yüklemek
- `boot/test.sh` ELF loader davranışını ve PE/COFF paketlemeyi doğrular

Bu, deneysel `kernel/arm64` ağacından ayrı bir UEFI loader yoludur. **Tam ARM64 kernel boot değildir.**

---

## Deneysel ARM64 Kernel (`kernel/arm64`)

`kernel/arm64`, QEMU `virt` için deneysel AArch64 kernel ağacıdır.

### Dürüst Durum

- `clang --target=aarch64-unknown-none` + `ld.lld` ile temiz derleniyor.
- Bu Termux cihazında `qemu-system-aarch64 11.1.3` ile `./kernel/arm64/build.sh` ve `./kernel/arm64/test.sh` geçiyor.
- PPI30 timer IRQ preemption QEMU smoke’ta açık/deneysel; kapsamlı stress ve gerçek ARM donanım testi yok.
- Minimal ELF64 loader (`execelf`) QEMU smoke’ta `ELF OK` üretiyor; `SYS_EXEC` aynı adres alanında statik `ET_EXEC` imajını değiştiriyor. Loader, dosya-destekli yürütülebilir bir `PT_LOAD` içinde 4-byte hizalı giriş ister ve RWX segmentleri reddeder (katı W^X). argv/env, relokasyon ve dinamik linker yok.
- **Stage 01/02 sertleştirme (deneysel, smoke-tested):** PMM istatistikleri + invalid/double-free kontrolleri; MMU user map/unmap/adres doğrulaması ve W^X reddi; 16-bit generation/slot şemalı TTBR0/ASID ile per-process user address space (generation rollover ve canlı AS varken wrap reddi smoke-tested); SMP ASID teardown için SGI TLB shootdown (4 CPU’da 3 ack); EL0 sync fault’ları kernel’ı durdurmak yerine ilgili task’ı sonlandırır; syscall ABI doğrulaması ve `-errno` dönüşleri; 1MB user penceresinde anonymous `mmap/munmap/brk`, rollback ve geri kazanım testleriyle; statik `ET_EXEC` üzerinde gerçek `fork/wait/spawn/exec` (fork tam sayfa kopyası, COW yok; exec sabit VA’da yerinde değiştirme; argv/env yok); ELF64 loader magic/class/machine/version/phdr/bounds/alignment/overlap, girişin yürütülebilir segmentte olması ve katı W^X kontrolleri; başarısız yüklemenin sayfa/ASID rollback’i smoke-tested (`elftest` bozuk/girişi dışarıda/RWX imajları da reddeder); ortak kilitli task tablosundan tüm online CPU’larda SMP runtime scheduling (CPU başına current + idle task) ve `-smp 4` altında `tests/kernel/run-smp.sh`. Eksik: COW/demand paging, argv/env, per-CPU runqueue/load balancing, guard page, tam resource ownership.
- **VancFS v3 (deneysel kalıcı FS):** `/mnt`’e mount edilen, virtio-blk üzerinde çalışan özel dosya sistemi; birincil+yedek superblock, inode/data bitmap’leri, inode tablosu, direct+single-indirect bloklar, metadata redo journal ve mount’ta journal replay + fsck (dangling dirent, `/lost+found`’a orphan bağlama, bitmap/link sayısı yeniden kurma). `tests/kernel/run-vancfs-smp.sh` 4 CPU stress, dirty-journal replay, bozulma onarımı ve yedek superblock kurtarmasını kapsar. Başarısız bir journal hedef yazması journal’ı dirty bırakır ve sonraki mount tekrar dener; replay başarısızsa mount eksik metadata ile devam etmek yerine reddedilir. ext2/FAT değil; izin, symlink, rename, hardlink, write barrier ve üretim crash garantisi yok.
- Üretim OS değildir; virtio/RAMFS/VancDisplay yolları best-effort/deneyseldir.

### SMP çalışma zamanı scheduler’ı (ayrıntılar ve doğrulama)

- **Task modeli**: IRQ-save spinlock ile korunan tek tablo (`TASK_MAX=16`) ve `running_on`, `is_idle`, `affinity` alanları; her CPU’nun kendi `current_id`, `need_switch`, adres alanı ve idle task’ı var. Secondary CPU’lar scheduler’a girmeden önce `mmu_cpu_init`, `gic_secondary_init`, `timer_cpu_start` ve `sched_cpu_online` çalıştırır.
- **Güvenli geçiş**: `sched_resume` SP’yi sonraki task’ın kalıcı kernel stack’ine çeker ve `sched_switch_complete` çağrısını orada yapar; çıkan task’ın `running_on` alanı geçiş tamamlanınca temizlenir, böylece CPU’lar arası stack yeniden kullanım yarışı önlenir. `TASK_EXITING` durumu, task’ı kendi CPU’su geçişi bitene kadar hayatta tutar; exit/reap güvenli olur.
- **Zaman ve paylaşılan durum**: her CPU kendi CNTP PPI30’unu programlar, `timer_ticks()` ortak CNTPCT sayacını okur; uyku işlemleri tek duvar saatinı kullanır. PMM, kheap ve ASID ayırma IRQ-save spinlock kullanır; AS teardown async SGI TLB shootdown yapar ve scheduler/MMU kilidi tutulurken çağrılmaz.
- **Konsol**: `kprintf` mesajı 512 baytlık yerel buffer’a formatlayıp tek `uart_write` ile, global console lock altında gönderir; UART TX ring’in ayrı kilidi var. Bu, CPU’lar arası satır iç içe geçmesini ve eski ring içeriğinin tekrar basılmasını (ikinci boot gibi görünen durumu) düzeltti. `mmutest`/`mmaptest` tanılama kodları elle TTBR0 değişimi etrafında artık IRQ maskeliyor.
- **Derleme zorunlulukları**: `-mstrict-align` açık kalmalı; olmadan `sched_init` içindeki hizasız 64-bit store QEMU’da data abort üretiyordu. `-mgeneral-regs-only` de zorunlu: trap frame yalnızca `x0..x30` kaydediyor; olmadan derleyici C kodunu SIMD/FP register’larıyla vektörleştirebilir ve timer IRQ/context switch canlı bir vektörü bozabilir. `build.sh` SIMD/FP komutu içeren kernel’i reddeder.

Bu ortamda doğrulama (`qemu-system-aarch64 11.1.3`, `virt/cortex-a57`, 256 MB, `-smp 4`):

| Komut | Sonuç |
|---|---|
| `./kernel/arm64/build.sh` | PASS, uyarı yok |
| `./kernel/arm64/test.sh` (1 CPU) | PASS |
| `./tests/kernel/run-smoke.sh` (1 CPU) | PASS |
| `./tests/kernel/run-smp.sh` (4 CPU) | PASS, 5 ardışık çalışmanın 5’i |

`run-smp.sh`; CPU1-3 online, 3 ack’lı `tlbshoot`, `asidtest`, CPU’lar arası demo task’ları (`[k* cpu*]`), status 42 ile `forkwait`, `spawntest`, `exectest` ve beklenmeyen exception/halt olmamasını kontrol eder.

Sınırlar: per-CPU runqueue, work stealing, IPI tabanlı preemption veya load balancing yok; secondary CPU hata kurtarması yok; yalnız QEMU smoke, gerçek donanım/uzun stress yok. COW/demand paging, argv/env, tam IRQ-driven Virtio ve VancDisplay IPC/client izolasyonu hâlâ açık. VancFS deneysel: write barrier/FUA, izinler, symlink, rename, hardlink ve dizin indeksleme yok.

Detaylar: [`kernel/arm64/README.md`](kernel/arm64/README.md)

---

## cc64 Derleyicisi

`cc64/`, VancOs’ta kullanılan C derleyicisidir. Bazı parçalar üretilmiş C olduğu için büyük kalıcı değişiklikler dikkatle yapılmalıdır.

### Desteklenen/Doğrulanan Alanlar (ARM odağı)

- Native build ve rootfs test akışı
- `-arm64 -s`: AArch64 assembly üretimi
- `rootfs/arm64test.sh` ile ARM64 backend testleri

### Sınırlar

- `cc64.c` üretilmiş: büyük yapısal düzeltmeler upstream kaynak gerektirebilir.
- ARM64: sabit frame varsayımları, NaN float koşul sınırları, NEON/SIMD yok.
- Gerçek Windows üzerinde PE/DLL/callback yürütmesi bu ortamda doğrulanmadı.
- Eski x64/Win64’a özel cc64 test dosyaları bu ARM-only repoda tutulmaz; x64 yedek/yerel deneysel ağaçtadır.

---

## Test ve Doğrulama

| Komut | Kapsam | Bağımlılık |
|---|---|---|
| `./build.sh` | ARM build | clang/make/binutils |
| `./boot/test.sh` | AArch64 UEFI loader/PE kontrolleri | build çıktıları |
| `./rootfs/test.sh` | ARM rootfs araçları, cc64 ARM64 backend | build çıktıları |
| `./kernel/arm64/build.sh` | Deneysel ARM64 kernel build | clang/lld |
| `./kernel/arm64/test.sh` | ARM64 kernel QEMU smoke (yoksa SKIP) | `qemu-system-aarch64` |
| `./tests/kernel/run-smoke.sh` | Stage 01/02 tek CPU smoke (QEMU yoksa SKIP) | `qemu-system-aarch64` |
| `./tests/kernel/run-smp.sh` | ARM64 SMP smoke (`-smp 4`) | `qemu-system-aarch64` |
| `./tests/kernel/run-vfs.sh` | ARM64 VFS/procfs smoke | `qemu-system-aarch64` |
| `./tests/kernel/run-vancfs.sh` | VancFS 2 boot kalıcılık smoke | `qemu-system-aarch64` |
| `./tests/kernel/run-vancfs-smp.sh` | VancFS journal/fsck + ağır SMP smoke (`-smp 4`) | `qemu-system-aarch64` |
| `./tests/kernel/run-vancfs-modern.sh` | Modern virtio-mmio v2 + VancFS smoke (`-smp 4`) | `qemu-system-aarch64` |

### Doğrulama Yorumu

- “Test geçti” = o betiğin kapsadığı senaryo geçti.
- “Gerçek donanımda çalışıyor” anlamına gelmez.
- “Tam ARM OS var” anlamına gelmez.
- VancOs README’si bu ayrımı özellikle korur.
- Kernel test harness’i `$TMPDIR`, `$PREFIX/tmp`, `/tmp` sırasıyla yazılabilir geçici dizin seçer; Termux’e özel bir yol sabitlenmez. QEMU dönüş kodu kontrol edilir (timeout yalnızca `PSCI: system_off` sonrası kabul edilir); başarısız koşuda tam log korunur, fault marker’ları ve son 160 satır basılır.
- Harness ayrıntıları, ortam değişkenleri ve betik kapsamları: [`tests/kernel/README.tr.md`](tests/kernel/README.tr.md).

---

## Bilinen Sınırlar ve Boşluklar

Bu liste bilinçli olarak ayrıntılıdır.

### ARM OS olgunluğu

- **Üretim ARM64 kernel yok.** `kernel/arm64` deneysel iskelet: MMU, page/heap allocator, preemptive çok çekirdekli scheduler, EL0 SVC/ELF demo ve best-effort virtio sürücüleri var; tam OS değil.
- **Gerçek donanım doğrulaması yok.** QEMU smoke yararlıdır ama yeterli değildir.
- **AArch64 UEFI boot sınırlı.** `bootaa64.efi` küçük BIOS/ELF akışını yükler; `kernel/arm64`’ten ayrı.
- **ELF64 loader minimal.** Statik `ET_EXEC`; argv/env/relokasyon/dinamik linker yok. `fork/wait/spawn/exec` var; `fork` tüm sayfaları kopyalar (COW yok), `exec` sabit VA’da imajı değiştirir. W^X ve per-process TTBR0/ASID uygulanıyor; başarısız PT_LOAD’ın sayfa/ASID rollback’i smoke-tested.

### Araç zinciri / userland

- **cc64 sınırları.** Üretilmiş C, ARM64 backend boşlukları (NEON/SIMD, frame/NaN edge case).
- **PDOS legacy karmaşıklığı.** Eski memory-model terimleri ve platform ifdef’leri legacy kodda kalabilir.
- **Test kapsamı dar.** Daha fazla runtime/boot smoke gerekir.

### Ayrılan x64/hybrid

- **x64 kernel, sürücüler, SMP, networking, ucabi bridge bu ARM-only repoda yok.** x64 yerel ağaç yedeklendi ve workspace’ten kaldırıldı.
- Bu alanlar gerekirse ayrı yerel ağaca yedekten geri yüklenmeli; bu ARM-only GitHub reposuna merge edilmemeli.

---

## Önerilen Odak

| Öncelik | Odak | Neden | Beklenen fayda |
|---:|---|---|---|
| **1** | **ARM build/test güvenilirliği** | ARM bu repodaki tek hedeftir. | Hızlı iterasyon, daha az regresyon. |
| **2** | **ARM userland/toolchain kalitesi** | `bios/pcomm/uemacs/cc64/pdas/pdld` ana çıktılardır. | Daha kullanılabilir ARM release. |
| **3** | **AArch64 boot smoke testleri** | Mümkün olduğunda QEMU AArch64+OVMF smoke; yoksa neden ile SKIP. | Statik kontrolün ötesinde güven. |
| **4** | **`kernel/arm64` QEMU doğrulaması** | Deneysel kernel büyüyor; kenar durumları ve stress açık. | İskelet değil, doğrulanmış davranış. |

**Öneri:** #1+#2 ile ilerle, sonra #3, sonra #4. x64/hybrid’i bu repoya geri çekme; yerel/deneysel tut.

---

## Güvenlik / Lisans Notu

VancOs kaynak kodunun görünür olması, her kullanımın otomatik serbest olduğu anlamına gelmez.

- **Bireyler:** VOKL-1.0 altında geniş kullanım haklarına sahiptir.
- **Şirketler/kuruluşlar:** Değiştirilmemiş kullanım dışında yazılı izin gerekir.
- VOKL-1.0, OSI onaylı açık kaynak lisansı değildir.
- Bu bölüm hukuki tavsiye değildir; bağlayıcı metin `LICENSE` dosyasıdır.

---

## Lisans

Bu depo [`LICENSE`](LICENSE) içindeki **VancOs Özel Kullanım Lisansı (VOKL-1.0)** ile lisanslıdır.

Kısa özet:

- Bireyler yazılımı kullanabilir, değiştirebilir, dağıtabilir ve satabilir.
- Şirketler yazılımı yalnız değiştirilmemiş biçimde kullanabilir.
- Şirketler kod/değişiklik/türev ürünler için yazılı izin almalıdır.
- Kaynak görünürlüğü şirketlere ek lisans hakkı vermez.

Depo: <https://github.com/azemyusufyildiz-crypto/vancos>
