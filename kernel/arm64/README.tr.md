# VancOs ARM64 Kernel (`kernel/arm64`)

[English](README.md) | [Türkçe](README.tr.md)

QEMU `virt` için deneysel AArch64 kernel ağacı. Build hedefi: .if uzantılı
ELF64, giriş `0x40080000`.

## Durum (dürüst)

- **Temiz derleniyor**: `clang --target=aarch64-unknown-none` + `ld.lld`.
- **QEMU smoke**: bu Termux cihazında `qemu-system-aarch64 11.1.3` ile `./kernel/arm64/build.sh` ve `./kernel/arm64/test.sh` geçiyor.
- **Timer IRQ/preemption (deneysel)**: `enable_irqs()` açık; CNTP PPI30 GIC’te etkin. Handler akışı `tval reload -> gic_eoi -> sched_tick/schedule`. Shell polling tick kaldırıldı. QEMU smoke’ta `spawn/sleep/spawnuser/execelf` çalışıyor; kapsamlı stress/uzun koşu ve gerçek ARM donanım doğrulaması yok.
- **ELF64 loader (deneysel, minimal)**: RAMFS’ten statik `ET_EXEC` AArch64 segmentlerini yükleyen `execelf` var; user stack ayrı RW+NX sayfa olarak map ediliyor. Loader politikası: yalnız ELF64 little-endian/version ve AArch64 `ET_EXEC`; giriş adresi 4-byte hizalı ve dosya-destekli, yürütülebilir bir `PT_LOAD` segmentinin içinde olmalı; RWX (`PF_W|PF_X`) segmentler sessizce X’i kaldırmak yerine doğrudan reddedilir (katı W^X). `fork/wait/spawn/exec` çalışıyor; `fork` tüm sayfaları kopyalar (COW yok), `exec` sabit VA’da imajı yerinde değiştirir. argv/env, relokasyon ve dinamik linker yok. Per-process TTBR0/ASID izolasyonu ve SMP TLB shootdown var; scheduler tüm online CPU’larda ortak kilitli task tablosundan çalışıyor (CPU başına current task + idle task).
- **Stage 01/02 sertleştirme (deneysel, smoke-tested)**: PMM istatistikleri + invalid/double-free kontrolleri; MMU user map/unmap/adres doğrulaması ve W^X reddi; 16-bit generation/slot şemalı TTBR0/ASID ile per-process user address space (generation rollover ve canlı AS varken wrap reddi test edildi); SMP ASID teardown için SGI TLB shootdown (4 CPU’da 3 ack); EL0 sync fault’ları kernel’ı durdurmak yerine ilgili task’ı sonlandırır; syscall ABI doğrulaması ve `-errno` dönüşleri; 1MB user penceresinde anonymous `mmap/munmap/brk`, rollback/geri kazanım testleriyle; statik `ET_EXEC` üzerinde gerçek `fork/wait/spawn/exec` (fork tam sayfa kopyası/COW yok, exec sabit VA’da yerinde, argv/env yok); ELF64 loader magic/class/machine/version/phdr/bounds/alignment/overlap, girişin yürütülebilir segmentte olması ve katı W^X kontrolleri; başarısız yükleme sayfa/ASID rollback’i. `elftest` bozuk `filesz>memsz`, girişin hiçbir yürütülebilir segmentte olmaması, girişin yürütülemez segmentte olması ve RWX segment durumlarını kapsar. Eksik: COW/demand paging, argv/env, guard page, tam resource ownership, per-CPU runqueue/load balancing.
- **VancFS v3 (deneysel)**: virtio-blk üzerinde `/mnt`’e mount edilen özel kalıcı dosya sistemi; 1 KB blok, birincil+yedek superblock, inode/data bitmap’leri, inode tablosu, direct+single-indirect bloklar, metadata redo journal ve mount’ta journal replay + fsck. ext2/FAT değil; izin/uid-gid, symlink, rename, hardlink ve write-barrier/FUA crash garantisi yok.
- **Gerçek ARM donanım testi yok**.
- **Öğrenme/deneysel iskelet**; üretim OS değil. Virtio IRQ/timeout ve RAMFS snapshot sağlamlaştırması tamamlanmadı. SMP scheduling QEMU `-smp 4` smoke’ta çalışıyor; load balancing yok ve stress kapsamı sınırlı.

## Uygulananlar

- **Boot**: EL1h (`SP_EL1`), BSS temizleme, VBAR vektör tablosu.
- **Konsol**: PL011 UART, `kprintf`, `klog`/`dmesg`.
- **Exception/SVC**: 296-byte trap frame, ESR/FAR/SP_EL0 kaydet/yükle, SVC dispatch. EL0 bilinmeyen SVC task’ı sonlandırır (deneysel hardening).
- **Syscall ABI** (`x0` numara, `x1-x4` arg, `x0` dönüş): `write`, `exit`, `getpid`, `yield`, `sleep`, `meminfo`, `open/close/read`, `mmap/munmap/brk`, `gettime`, `fork/wait/spawn/exec`.
- **MMU**: cihaz MMIO + normal RAM identity map, MAIR/TCR/SCTLR; `0x10000000` bölgesinde küçük L3 user page table, EL0 code RO+X, stack RW+NX.
- **Bellek**: PMM (32 MB arena) ve boundary-tag `kmalloc/kzalloc/kfree` (coalescing).
- **Scheduler**: CNTP 100 Hz PPI30 IRQ ile preemptive tick/schedule (deneysel). Exception-frame context switch EL1 kernel ve EL0 user task’ları paylaşır; `ps/spawn/spawnuser/sleep/yield`. Task’lar ortak spinlock’lu task tablosundan tüm online CPU’larda çalışır; her CPU’nun kendi `current` task’ı ve idle task’ı vardır. Per-CPU runqueue/load balancing yok.
- **EL0/ELF64**: `spawnuser` küçük demo image ile EL0 SVC akışını test eder. `execelf /bin/helloelf` RAMFS’ten statik ET_EXEC AArch64 ELF yükler, user stack map eder, `ic iallu` sonrası EL0’a girer. `/bin/forktest` fork+wait ile child status 42’yi reap eder; `/bin/spawntest` ve `/bin/exectest` spawn/exec yollarını smoke eder.
- **RAMFS/VFS**: `ls/cat/write/append/mkdir/touch/rm/cd/pwd/stat` + `fssave/fsload` (virtio-blk sector 1, ham snapshot; gerçek FS değil).
- **Virtio-MMIO**: v1/v2 transport ve split virtqueue. Modern (v2) cihazlar `FEATURES_OK` öncesi `VIRTIO_F_VERSION_1` (bit 32) sunmalı ve kabul edilmeli; diğer opsiyonel özellikler kapalı kalır. blk/rng/gpu/net/input best-effort; rng/blk IRQ ack + timer timeout/recover var, tam IRQ-driven çok kuyruk yolu yok.
- **GUI/VancDisplay**: `gui` basit framebuffer event loop; VancDisplay Wayland uyumlu değil, deneysel native scaffold (`vdinfo/vddemo/vdmove/vdclose/vdfocus`).
- **SMP**: PSCI `CPU_ON` CPU1-3’ü uyandırır; her secondary `mmu_cpu_init` + GIC/timer init sonrası scheduler’a girer. `smpstart`/`smpinfo`/`sched_print_cpus`; SGI TLB shootdown secondary’lere yayınlanır. `tests/kernel/run-smp.sh` (`-smp 4`) ile doğrulanır.
- **Tanılama**: `mem/hexdump/memtest`, `cpuinfo/uptime`, PL031 `rtc/date`, PSCI `reboot/poweroff`.

## VancDisplay (DENEYSEL)

- `vancdisplay.c/h`: Wayland/libwayland uyumlu **değil**.
- Mevcut: surface registry, damage/commit, basit z-order/focus/visible/event queue, compose/flush, virtio-input poll hook, `vdinfo/vddemo/vdmove/vdclose/vdfocus`.
- Eksik: gerçek IPC, shared memory buffer, client isolation/permission, tam WM policy, GPU acceleration, stabil API.

## Stage 01/02 sertleştirme (bu geçiş)

- **PMM**: alloc/free istatistikleri, invalid/double-free tespiti, `pmm_free_pages` öncesi aralık ön-doğrulaması.
- **MMU**: `mmu_map_user_page` hata döndürür; W^X reddedilir; `mmu_unmap_user_page`, `mmu_user_page_present`, `mmu_user_addr_valid(write-aware)`, `mmu_get_info`.
- **Adres alanları**: ilk per-process user `L0/L1/L2/L3`, schedule’da TTBR0+ASID switch, izole AS’te ELF load, task exit’te `mmu_as_destroy` temizliği. Smoke-tested; tam izolasyon kanıtı değil.
- **Exception**: EL0 sync fault’lar dump edilir ve ilgili task sonlandırılır; kernel yalnızca fatal/izole edilemeyen yollarda durur.
- **Syscall**: negatif `-errno` dönüşleri, MMU üzerinden user pointer/path doğrulaması, `SYS_GETTIME`, heap penceresinde anonymous `SYS_MMAP`/`SYS_MUNMAP`/`SYS_BRK`, gerçek `fork/wait/spawn/exec`.
- **ELF64**: ELF64/class/machine/type/phentsize/phnum/overflow/OOB/entry/alignment/overlap/PT_LOAD doğrulaması; yalnız static ET_EXEC.
- **Test/doküman**: `tests/kernel/run-smoke.sh` (tek CPU, map edilmemiş EL0 read -> task terminated dahil), `tests/kernel/run-smp.sh` (`-smp 4`, PSCI online + CPU’lar arası scheduling/fork/exec), `docs/kernel/stage01-audit.md`.

## SMP çalışma zamanı scheduler’ı (bu geçiş)

- `smpstart` PSCI `CPU_ON` ile CPU1-3’ü uyandırır. Her secondary `mmu_cpu_init`, `gic_secondary_init`, `timer_cpu_start` ve `sched_cpu_online` çağrısından sonra CPU0 ile aynı scheduler’a girer. `smpinfo` online mask’i gösterir; `sched_print_cpus()` her CPU’nun güncel task’ını dökümler.
- Tüm CPU’lar IRQ-save spinlock ile korunan tek task tablosunu (`TASK_MAX=16`) paylaşır; her CPU’nun kendi `current_id`, `need_switch`, adres alanı ve idle task’ı vardır. `running_on`, `is_idle`, `affinity` task yerleşimini izler.
- `sched_resume` SP’yi sonraki task’ın kalıcı kernel stack’ine çeker ve `sched_switch_complete` çağrısını orada yapar. Eski task’ın `running_on` alanı ancak bundan sonra temizlenir; CPU’lar arası stack yeniden kullanım yarışı önlenir. `TASK_EXITING`, task’ı kendi CPU’su geçişi bitene kadar hayatta tutar.
- Her CPU kendi CNTP PPI30’unu programlar. `timer_ticks()` ortak CNTPCT sayacını kullanır, dolayısıyla uyku işlemleri tek duvar saatinı kullanır; CPU başına IRQ sayacı yalnızca istatistiktir.
- PMM, kheap ve ASID ayırma IRQ-save spinlock kullanır. AS teardown async SGI TLB shootdown yapar ve scheduler/MMU kilidi tutulurken çağrılmaz.
- `kprintf` mesajı 512 baytlık yerel buffer’a formatlayıp global console lock altında tek `uart_write` ile gönderir; UART TX ring’in ayrı kilidi var. Bu, CPU’lar arası satır iç içe geçmesini ve eski ring içeriğinin tekrar basılmasını (ikinci boot görüntüsünü) düzeltti. `mmutest`/`mmaptest` elle TTBR0 değişimi etrafında IRQ maskeliyor.
- `build.sh` içinde `-mstrict-align` gerekli; olmadan `sched_init` içindeki hizasız 64-bit store QEMU’da data abort veriyordu. `-mgeneral-regs-only` de gerekli: trap frame yalnızca `x0..x30` kaydeder, SIMD/FP register’ları IRQ/context switch sırasında korunmaz; `build.sh` bağlanan kernel’de SIMD/FP komutu varsa hata verir.

Bu cihazda doğrulama (`qemu-system-aarch64 11.1.3`, `virt/cortex-a57`, 256 MB):

| Komut | Sonuç |
|---|---|
| `./build.sh` | PASS, uyarı yok |
| `./test.sh` (1 CPU) | PASS |
| `../../tests/kernel/run-smoke.sh` (1 CPU) | PASS |
| `../../tests/kernel/run-smp.sh` (`-smp 4`) | PASS, 5 ardışık çalışmanın 5’i |
| `../../tests/kernel/run-vfs.sh` (1 CPU) | PASS |
| `../../tests/kernel/run-vancfs.sh` | PASS (2 boot kalıcılık) |
| `../../tests/kernel/run-vancfs-smp.sh` (`-smp 4`) | PASS (9 boot: stress, journal replay, fsck onarımı, yedek superblock) |
| `../../tests/kernel/run-vancfs-modern.sh` (`-smp 4`, `force-legacy=false`) | PASS (v2 transport + VIRTIO_F_VERSION_1) |

`run-smp.sh`; CPU1-3 online, 3 ack’lı `tlbshoot`, `asidtest`, birden fazla CPU’da demo task (`[k* cpu*]`), status 42 ile `forkwait`, `spawntest`, `exectest` ve beklenmeyen exception/halt olmamasını doğrular.

Kanıtlanmadı: gerçek ARM donanımı, uzun koşu/stress, per-CPU runqueue/work stealing/IPI preemption/load balancing, secondary CPU hata kurtarma.

## VancFS v3 (deneysel)

- **Yerleşim**: blok 0 superblock, blok 1 yedek superblock, inode bitmap, data bitmap, inode tablosu, journal (header + 32 slot), ardından veri. 1 KB blok, 128-byte inode, 64-byte dirent, direct + single-indirect adresleme.
- **Journal (metadata redo log)**: `journal_begin` journal’ı dirty işaretler ve sequence artırır; `journal_stage` önce slot verisini, sonra header’ı (magic/seq/slot magic/hedef/checksum) yazar; `journal_commit` her slot checksum’ını doğrulayıp hedefine replay eder. Journal yalnızca tüm hedef yazmaları başarılı olduktan sonra temizlenir: yarım kalan replay dirty kalır ve sonraki mount tekrar dener; replay başarısızsa mount eksik metadata ile devam etmek yerine reddeder. Mount, fsck’ten önce dirty journal’ı replay eder. Journal dolunca mevcut batch commit edilip yeni batch başlar. `vancfs.debug_failcommit` test için bir hedef yazma hatası enjekte eder.
- **fsck**: inode tablosu ve bitmap’leri belleğe alır; inode tipi ve blok pointer’larını (sınır + çift blok tespiti), dirent’leri (dangling/çift/boş isim) doğrular; `.`/`..` eksiklerini onarır; root’tan erişilebilirliği hesaplar; erişilemeyen inode’ları (önce dizinler, sonra dosyalar) `/lost+found`’a bağlar; bitmap, link sayıları ve free sayaçlarını yeniden kurar; metadata’yı journal üzerinden geri yazar. Birincil superblock checksum’ı bozuksa mount yedek superblock’a düşer.
- **Komutlar**: `mkfs.vancfs`, `vancfs.mount`, `fsck.vancfs`/`fsck`, `vancfs.stress N` (eşzamanlı kernel VFS worker’ları), `vancfs.debug_dirty`, `vancfs.debug_corrupt`, `vancfs.debug_badsb`.
- **Doğrulama**: `tests/kernel/run-vancfs.sh` (4 boot: kalıcılık, append/remove, enjekte commit hatası + journal replay) ve `tests/kernel/run-vancfs-smp.sh` (9 boot, `-smp 4`) PASS: 4 CPU VFS/VancFS stress, dirty-journal replay, bozulma enjeksiyonu (dangling dirent + orphan inode), fsck onarımı + `/lost+found`, ikinci fsck’in temiz kalması, birincil superblock kaybı + yedekten kurtarma.
- **Sınırlar**: tüm VancFS işlemleri tek IRQ-save spinlock’ta serileşir; write barrier/FUA, `fsync`, rename, hardlink, symlink, izinler ve dizin indeksleme yok; journal küçük (32 slot) ve fsck deneysel, üretim checker’ı değil.

## Bilinen boşluklar

- Per-process TTBR0/ASID izolasyonu **deneysel**; generation/slot ve SMP TLB shootdown smoke-tested, tam kanıt değil. Eksik: COW/demand paging, süreçler arası bellek erişimi kanıt testleri, guard page, shared-memory primitive’leri.
- PPI30 IRQ preemption QEMU smoke’ta çalışıyor; stress/uzun koşu, GIC/timer kenar durumları ve gerçek ARM donanım doğrulaması eksik.
- ELF loader yükleme sırasında TTBR0 değiştirmez (explicit AS map); böylece timer preemption yükleme sırasında AS karışmasına yol açmaz.
- ELF64 loader minimal: static ET_EXEC, argv/env/relokasyon/dinamik linker yok; `fork/wait/spawn/exec` var (fork tam kopya, COW yok). RWX segmentler reddedilir; yürütülemez giriş veya hiçbir dosya-destekli yürütülebilir `PT_LOAD` içinde olmayan giriş EL0’a girmeden reddedilir. Başarısız PT_LOAD smoke testte sayfa ve ASID’i geri alıyor, ancak tam transaction/resource ownership yok.
- Secondary CPU’lar online ve task çalıştırıyor; ancak per-CPU runqueue, work stealing, IPI tabanlı preemption veya load balancing yok. Çöken/asan secondary CPU kurtarılmıyor.
- MMU kaba (1 GB kernel block, 2 MB user L3); demand paging/COW yok.
- Virtio sürücüleri used-ring poll ediyor; device IRQ, GPU 3D/cursor, PCI virtio, block partition yok.
- VancFS deneysel: write barrier/FUA olmayan metadata redo journal, tek global writer kilidi, küçük journal ve ev yapımı fsck. İzin/uid-gid, symlink, rename, hardlink ve dizin indeksleme yok. `fssave/fsload` legacy ham snapshot olarak kalıyor.
- `fssave/fsload` ham sabit snapshot; magic/version/checksum yok.
- TCP/IP, USB, audio yok. GUI/VancDisplay event routing ve policy minimal.

## Build / Test

```sh
./kernel/arm64/build.sh
./kernel/arm64/test.sh   # qemu-system-aarch64 yoksa SKIP
```

Opsiyonel cihaz smoke:

```sh
VANCOS_QEMU_EXTRA="-device virtio-gpu-device -device virtio-rng-device -device virtio-blk-device,drive=hd -drive file=disk.img,if=none,id=hd -device virtio-net-device -device virtio-mouse-device -device virtio-keyboard-device" \
  ./kernel/arm64/test.sh
```

Tam QEMU harness’i (taşınabilir geçici dizinler, QEMU dönüş kodu kontrolü, hata logları ve betik kapsamları) [`tests/kernel/README.tr.md`](../../tests/kernel/README.tr.md) dosyasında.
