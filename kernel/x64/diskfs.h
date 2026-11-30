#ifndef VANCOS_X64_DISKFS_H
#define VANCOS_X64_DISKFS_H

#include <stddef.h>

/* QEMU'nun birincil IDE kanalindaki ham imaj uzerinde tek bolumlu FAT16.
   Kok dizin ve alt dizinler, 8.3 + VFAT LFN adlari, dosya/dizin silme,
   kume ayirarak buyutme ve yeni dosya olusturma desteklenir. */

struct diskfs_file
{
    unsigned long cluster;       /* ilk FAT kumesi */
    unsigned long size;
    unsigned long dir_index;     /* 8.3 girdi indeksi */
    unsigned long dir_cluster;   /* 0 = kok dizin, aksi halde ust dizin kumesi */
};

int diskfs_init(void);
int diskfs_ready(void);
int diskfs_lookup(const char *name, unsigned long len,
                  struct diskfs_file *out);
/* Yeni FAT16 dosyasi; 'dir/file.txt' gibi yollar desteklenir. */
int diskfs_create(const char *name, unsigned long len,
                  struct diskfs_file *out);
/* Yeni alt dizin; ust dizin mevcut olmali. */
int diskfs_mkdir(const char *name, unsigned long len);
/* Dosya veya bos dizin siler; FAT zinciri bosaltilir. */
int diskfs_unlink(const char *name, unsigned long len);
int diskfs_rmdir(const char *name, unsigned long len);
/* Kök/alt dizinlerdeki dosya zincirlerini en düşük boş kümelere taşır.
   Dizin kümeleri ve boş alanlar olduğu gibi kalır. */
int diskfs_defrag(void);
/* dst, donen CR3 altinda yazilabilir bir adres olabilir. */
long diskfs_read(struct diskfs_file *file, unsigned long off,
                 void *dst, unsigned long len);
/* Yerinde yazma; off + len dosya boyutunu asarsa kume ayirir ve dizin
   girdisindeki boyutu gunceller. Bosluk (off > size) desteklenmez. */
long diskfs_write(struct diskfs_file *file, unsigned long off,
                  const void *src, unsigned long len);
/* FAT16'da bir ELF'i ic tampona yukler; exec yolu icin. */
int diskfs_load_elf(const char *name, unsigned long len,
                    const unsigned char **data, unsigned long *size);

#endif
