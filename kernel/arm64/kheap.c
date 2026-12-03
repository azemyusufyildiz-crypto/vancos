#include "kheap.h"
#include "spinlock.h"

/*
 * Boundary-tag first-fit allocator over a static 1MB arena.
 * Header is 32 bytes and 16-byte aligned, so payload alignment is preserved.
 * kfree() now really recycles blocks and coalesces adjacent free blocks.
 */

#define HEAP_SIZE (1024UL * 1024UL)
#define KMAGIC 0x4b48454150424c4bUL /* "KHEAPBLK" */
#define HDRSIZE 32UL

struct kblock {
    unsigned long magic;
    size_t size;      /* payload size */
    unsigned int used;
    unsigned int pad;
    struct kblock *next;
};

static unsigned char heap_mem[HEAP_SIZE] __attribute__((aligned(16)));
static struct kblock *all_head;
static size_t heap_allocs;
static size_t heap_frees;
static size_t heap_bytes_used;
static spinlock_t heap_lock = SPINLOCK_INIT;

static void align_heap(void)
{
    unsigned long start = ((unsigned long)heap_mem + 15UL) & ~15UL;
    struct kblock *b = (struct kblock*)start;
    b->magic = KMAGIC;
    b->size = HEAP_SIZE - (start - (unsigned long)heap_mem) - HDRSIZE;
    b->used = 0;
    b->pad = 0;
    b->next = (struct kblock*)0;
    all_head = b;
}

void kheap_init(void)
{
    align_heap();
    heap_allocs = 0;
    heap_frees = 0;
    heap_bytes_used = 0;
}

static void coalesce(void)
{
    struct kblock *b = all_head;
    while(b && b->next) {
        struct kblock *nx = b->next;
        unsigned char *phys_next = (unsigned char*)b + HDRSIZE + b->size;
        if(!b->used && !nx->used && phys_next == (unsigned char*)nx) {
            b->size += HDRSIZE + nx->size;
            b->next = nx->next;
            nx->magic = 0;
            continue; /* try merging again with the new next */
        }
        b = nx;
    }
}

void *kmalloc(size_t size)
{
    if(size == 0) size = 16;
    size = (size + 15UL) & ~15UL;

    unsigned long flags;
    spin_lock_irqsave(&heap_lock, &flags);
    for(struct kblock *b = all_head; b; b = b->next) {
        if(b->used || b->size < size) continue;

        if(b->size >= size + HDRSIZE + 16UL) {
            struct kblock *nx = (struct kblock*)((unsigned char*)b + HDRSIZE + size);
            nx->magic = KMAGIC;
            nx->size = b->size - size - HDRSIZE;
            nx->used = 0;
            nx->pad = 0;
            nx->next = b->next;
            b->next = nx;
            b->size = size;
        }
        b->used = 1;
        heap_allocs++;
        heap_bytes_used += b->size;
        spin_unlock_irqrestore(&heap_lock, flags);
        return (void*)((unsigned char*)b + HDRSIZE);
    }
    spin_unlock_irqrestore(&heap_lock, flags);
    return (void*)0;
}

void *kzalloc(size_t size)
{
    void *p = kmalloc(size);
    if(p) kmemset(p, 0, size);
    return p;
}

void kfree(void *p)
{
    if(!p) return;
    unsigned long flags;
    spin_lock_irqsave(&heap_lock, &flags);
    struct kblock *b = (struct kblock*)((unsigned char*)p - HDRSIZE);
    if(b->magic != KMAGIC || !b->used) { spin_unlock_irqrestore(&heap_lock, flags); return; }
    b->used = 0;
    heap_frees++;
    if(heap_bytes_used >= b->size) heap_bytes_used -= b->size;
    coalesce();
    spin_unlock_irqrestore(&heap_lock, flags);
}

void cmd_heap(void)
{
    size_t free_bytes = 0, free_blocks = 0, used_blocks = 0;
    size_t used_bytes, allocs, frees;
    unsigned long flags;
    spin_lock_irqsave(&heap_lock, &flags);
    for(struct kblock *b = all_head; b; b = b->next) {
        if(b->used) used_blocks++;
        else { free_bytes += b->size; free_blocks++; }
    }
    used_bytes = heap_bytes_used;
    allocs = heap_allocs;
    frees = heap_frees;
    spin_unlock_irqrestore(&heap_lock, flags);
    kprintf("heap:\n");
    kprintf("  base:       %p\n", heap_mem);
    kprintf("  size:       %lu\n", (unsigned long)HEAP_SIZE);
    kprintf("  used:       %lu\n", (unsigned long)used_bytes);
    kprintf("  free:       %lu (%lu blocks)\n", (unsigned long)free_bytes, (unsigned long)free_blocks);
    kprintf("  usedblocks: %lu\n", (unsigned long)used_blocks);
    kprintf("  allocs:     %lu frees: %lu\n", (unsigned long)allocs, (unsigned long)frees);
}
