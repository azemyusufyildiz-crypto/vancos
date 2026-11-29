#ifndef VANCOS_X64_DISKFS_H
#define VANCOS_X64_DISKFS_H

#include <stddef.h>

/* QEMU'nun birincil IDE kanalindaki ham imaj uzerinde tek bolumlu FAT16.
   Kök dizindeki kisa (8.3) dosyalar okunur; mevcut kumeler icinde
   overwrite yazma yapilir. Alt dizin, buyume ve yeni dosya yok. */

struct diskfs_file
{
    unsigned long cluster;       /* ilk FAT kümeleri */
    unsigned long size;
};

int diskfs_init(void);
int diskfs_ready(void);
int diskfs_lookup(const char *name, unsigned long len,
                  struct diskfs_file *out);
/* dst, donen CR3 altinda yazilabilir bir adres (kullanici sanali veya
   kimlik eslemeli kernel tampunu) olabilir. Okunan bayt sayisi. */
long diskfs_read(struct diskfs_file *file, unsigned long off,
                 void *dst, unsigned long len);
/* Mevcut dosya boyutunu asmayan yerinde yazma (sector read-modify-write).
   Yazilan bayt sayisi veya hata. */
long diskfs_write(struct diskfs_file *file, unsigned long off,
                  const void *src, unsigned long len);
/* FAT16'da bir ELF'i ic tampona yukler; exec yolu icin. */
int diskfs_load_elf(const char *name, unsigned long len,
                    const unsigned char **data, unsigned long *size);

#endif
