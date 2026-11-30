#ifndef VANCOS_X64_DISKFS_H
#define VANCOS_X64_DISKFS_H

#include <stddef.h>

/* QEMU'nun birincil IDE kanalindaki ham imaj uzerinde tek bolumlu FAT16.
   Kok dizindeki kisa (8.3) dosyalar okunur; overwrite, mevcut dosyayı
   buyutme ve yeni dosya olusturma desteklenir. Alt dizin yok. */

struct diskfs_file
{
    unsigned long cluster;       /* ilk FAT kumesi */
    unsigned long size;
    unsigned long dir_index;     /* kok dizin girdi indeksi (boyut yazimi) */
};

int diskfs_init(void);
int diskfs_ready(void);
int diskfs_lookup(const char *name, unsigned long len,
                  struct diskfs_file *out);
/* Kok dizinde yeni 8.3 dosya + ilk kumeyi ayirir. Var olan ad reddedilir. */
int diskfs_create(const char *name, unsigned long len,
                  struct diskfs_file *out);
/* dst, donen CR3 altinda yazilabilir bir adres (kullanici sanali veya
   kimlik eslemeli kernel tampunu) olabilir. Okunan bayt sayisi. */
long diskfs_read(struct diskfs_file *file, unsigned long off,
                 void *dst, unsigned long len);
/* Yerinde yazma; off + len dosya boyutunu asarsa kume ayirir ve kok dizin
   girdisindeki boyutu gunceller. Bosluk (off > size) desteklenmez. */
long diskfs_write(struct diskfs_file *file, unsigned long off,
                  const void *src, unsigned long len);
/* FAT16'da bir ELF'i ic tampona yukler; exec yolu icin. */
int diskfs_load_elf(const char *name, unsigned long len,
                    const unsigned char **data, unsigned long *size);

#endif
