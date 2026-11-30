#ifndef VANCOS_X64_KMALLOC_H
#define VANCOS_X64_KMALLOC_H

/* Freestanding çekirdek yığını: 16 bayt hizalı bloklar, first-fit,
   kfree sonrası komşu boş bloklarla birleştirme. Sabit 64 KiB .bss alanı. */

void *kmalloc(unsigned long size);
void kfree(void *ptr);
int kmalloc_test(void);      /* 0 = boş liste yeniden kullanımı OK */

#endif
