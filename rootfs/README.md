# VancOs kök dizini (rootfs)

Bios buradan başlatılır; çalıştırılabilirler `dos/` altındadır.
`PosExec()` önce verilen yolu, sonra `./dos/`, `../dos/`, `../` yollarını dener.

```
rootfs/
├── bios        # çekirdek/kabuk ana programı
├── bootaa64.efi  # UEFI A: AArch64 PE32+ ELF yükleyici
├── efi/
│   ├── bootaa64.efi  # ikiz A UEFI kopyası
│   ├── bootx64.efi   # ikiz B UEFI (x86_64 PE32+ ELF yükleyici)
│   └── kernel        # B'nin uzantısız ELF payload'u (uefi64.elf kopyası)
├── dos/
│   ├── pcomm   # komut işlemcisi
│   ├── uemacs  # editör
│   ├── cc64    # derleyici (x64 asm üretir)
│   ├── hello   # SDK örneği
│   ├── pdas    # assembler (varsa)
│   └── pdld    # linker (varsa)
├── compat/       # QEMU köprüsü + x64cc + uefi.sh + x64 örnekleri
└── tmp/
```

pcomm icinden: `x64 compat/hello64` (x64 ELF), `x64boot` (ikinci çekirdek),
`x64cc -o compat/deneme64 compat/hello64c.c` (ARM'de x64 derle), `uefi`.
Ayrintilar: `../kernel/README.md`.

`../vancos-dev/build.sh` son adımda dosyaları buraya kopyalar.
Kaynak dosyalar değiştirilmez; bu dizin sadece çalışma kopyasıdır.
