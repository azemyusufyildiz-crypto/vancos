#ifndef VANCOS_ARM64_KHEAP_H
#define VANCOS_ARM64_KHEAP_H
#include "lib.h"

void kheap_init(void);
void *kmalloc(size_t size);
void *kzalloc(size_t size);
void kfree(void *p); /* boundary-tag allocator: really recycles blocks */
void cmd_heap(void);

#endif
