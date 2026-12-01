#include "kheap.h"

extern char __end[];

#define HEAP_SIZE (1024 * 1024) /* 1MB static heap */

static unsigned char heap_mem[HEAP_SIZE] __attribute__((aligned(16)));
static size_t heap_used;
static size_t heap_allocs;
static size_t heap_frees_ignored;

void kheap_init(void)
{
    heap_used = 0;
    heap_allocs = 0;
    heap_frees_ignored = 0;
}

void *kmalloc(size_t size)
{
    size = (size + 15UL) & ~15UL;
    if (size == 0) size = 16;
    if (heap_used + size > HEAP_SIZE) return (void*)0;
    void *p = &heap_mem[heap_used];
    heap_used += size;
    heap_allocs++;
    return p;
}

void *kzalloc(size_t size)
{
    void *p = kmalloc(size);
    if (!p) return p;
    kmemset(p, 0, size);
    return p;
}

void kfree(void *p)
{
    (void)p;
    heap_frees_ignored++;
}

void cmd_heap(void)
{
    kprintf("heap:\n");
    kprintf("  base:    %p\n", heap_mem);
    kprintf("  size:    %lu\n", (unsigned long)HEAP_SIZE);
    kprintf("  used:    %lu\n", (unsigned long)heap_used);
    kprintf("  free:    %lu\n", (unsigned long)(HEAP_SIZE - heap_used));
    kprintf("  allocs:  %lu\n", (unsigned long)heap_allocs);
    kprintf("  frees(noop): %lu\n", (unsigned long)heap_frees_ignored);
    kprintf("  kernel_end: %p\n", __end);
}
