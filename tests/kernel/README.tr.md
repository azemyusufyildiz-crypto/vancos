# VancOs ARM64 kernel test harness’i

Bu betikler `kernel/arm64/kernel.if` imajını `qemu-system-aarch64` altında
boot edip seri logu kontrol eder. Bunlar **QEMU smoke testleridir**; gerçek
donanım veya uzun süreli stress doğrulaması değildir.

## Gereksinimler

- `qemu-system-aarch64`
- `timeout`, `dd`, `grep`, `bash`
- `kernel/arm64/build.sh` için `clang` ve `ld.lld`
- Yazılabilir geçici dizin

QEMU yoksa her betik `SKIP: qemu missing` basıp 0 ile çıkar.

## Ortak davranış (`lib.sh`)

Tüm betikler `tests/kernel/lib.sh` dosyasını source eder.

- `vancos_tmpdir()` sırasıyla `$TMPDIR`, `$PREFIX/tmp`, `/tmp` içinden ilk
  yazılabilir dizini seçer. Termux’e özel sabit bir yol yoktur.
- QEMU `-monitor none -serial stdio` ile çalışır; guest `poweroff` yapınca
  QEMU kapanır ve dönüş kodu kontrol edilebilir.
- Sıfır olmayan QEMU dönüş kodu testi başarısız yapar. `timeout` kaynaklı
  124 kodu yalnızca logda `PSCI: system_off` varsa kabul edilir; yoksa
  olası hang olarak raporlanır.
- Başarısızlıkta QEMU durumu, fault marker’ları ve son 160 log satırı
  basılır; tam log korunur (`log kept: ...`).
- Test geçse bile logu tutmak için `KEEP_LOG=1` kullanılabilir.

Kullanışlı değişkenler:

| Değişken | Anlamı |
|---|---|
| `QEMU` | QEMU binary’si (varsayılan `qemu-system-aarch64`) |
| `TMPDIR` | Tercih edilen geçici dizin kökü |
| `KEEP_LOG=1` | Başarılı koşuda da log ve disk imajını tut |

## Betikler

| Betik | CPU | Kapsam |
|---|---|---|
| `run-smoke.sh` | 1 | Stage 01/02 smoke: MMU, PMM, syscall, ELF, negatif ELF testleri, VFS/procfs temelleri |
| `run-smp.sh` | 4 | CPU online, TLB shootdown, ASID, CPU’lar arası task’lar, `fork/wait/spawn/exec` |
| `run-vfs.sh` | 1 | VFS/ramfs/procfs, dosya işlemleri, `fssave`/`fsload` |
| `run-vancfs.sh` | 1 | VancFS format, mount, yazma, reboot sonrası kalıcılık, enjekte commit hatası + journal replay |
| `run-vancfs-modern.sh` | 4 | Modern virtio-mmio v2, `VIRTIO_F_VERSION_1`, VancFS stress/fsck |
| `run-vancfs-smp.sh` | 4 | Dokuz boot: VancFS stress, journal replay, fsck onarımı, yedek superblock kurtarma |

`kernel/arm64/test.sh` daha küçük kernel smoke testidir ve aynı yardımcıları
kullanır.

## Çalıştırma

Repo kökünden:

```sh
./kernel/arm64/build.sh
./kernel/arm64/test.sh
./tests/kernel/run-smoke.sh
./tests/kernel/run-smp.sh
./tests/kernel/run-vfs.sh
./tests/kernel/run-vancfs.sh
./tests/kernel/run-vancfs-modern.sh
./tests/kernel/run-vancfs-smp.sh
```

`run-vancfs-smp.sh` en uzun testtir (dokuz QEMU boot’u, boot başına en fazla
90 saniye).

## PASS ölçütü ve sınırlar

Bir betik yalnızca kontrol ettiği senaryolar için `PASS` basar. Bu şunları
kanıtlamaz:

- gerçek ARM donanım davranışı,
- yarışlardan arınmışlık veya uzun süreli kararlılık,
- üretim seviyesinde dosya sistemi dayanıklılığı (VancFS’te write
  barrier/FUA yok),
- tam POSIX/Unix semantiği.

Güncel sertleştirme notları ve bilinen eksikler için
[`docs/kernel/stage01-audit.md`](../../docs/kernel/stage01-audit.md)
dosyasına bakın.
