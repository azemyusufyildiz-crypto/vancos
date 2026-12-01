#ifndef VANCOS_ARM64_KHEAP_H
#define VANCOS_ARM64_KHEAP_H
#include "lib.h"

void kheap_init(void);
void *kmalloc(size_t size);
void *kzalloc(size_t size);
void kfree(void *p); /* bump allocator: no-op for now */
void cmd_heap(void);

#endif
