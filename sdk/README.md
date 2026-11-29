# VancOs uygulama SDK'sı (ARM64)

Kendi uygulamanı yazıp bios/pcomm altında çalıştırmak için.

## Yeni uygulama

```
cd ~/vancos-dev/sdk
cp hello.c myapp.c
# myapp.c içini düzenle
make -f makefile.app APP=myapp SRCS=myapp.c
readelf -h myapp | grep Machine   # AArch64 olmalı
```

## Çalıştırma

Üretilen dosyayı `rootfs/dos/` altına kopyala, bios'u `rootfs/` içinden başlat:

```
cp myapp ~/vancos-dev/rootfs/dos/
cd ~/vancos-dev/rootfs
printf 'pcomm\nmyapp Merhaba\nexit\nexit\n' | ./bios
```

Doğrudan da çalışır: `printf 'myapp Merhaba\nexit\n' | ./bios`.

## Notlar

- `pgastart.o` + `pdplinux.a` kullanılır; argümanlar bios'un `cmd`
  değişkeninden `getmainargs()` ile gelir.
- Çıktı uzantısız, ELF64 AArch64. `.exe` yok.
- `stdio`, `string`, `ctype`, `math`, `time` pdpclib üzerinden gelir.
- Gerçek ARM64 kod üreten derleyici hâlâ yok; `cc64` x64 asm üretir.
  Bu SDK host clang ile AArch64 ELF üretir (yani "cross" ama hedef doğru).
