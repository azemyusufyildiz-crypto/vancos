#include "pmm.h"

/* Tiny bitmap physical page allocator.
 * QEMU virt RAM starts at 0x40000000. Kernel image/heap/stack live near 0x40080000,
 * so we manage a safe arena at 0x41000000 (32 MB, 8192 x 4KB pages).
 */

#define PMM_ARENA_BASE 0x41000000UL
#define PMM_PAGE_SIZE  4096UL
#define PMM_PAGES      8192UL
#define PMM_WORDS      (PMM_PAGES / 32UL)

static unsigned int bitmap[PMM_WORDS];
static unsigned long used_pages;

void pmm_init(void)
{
    for(unsigned long i=0;i<PMM_WORDS;i++) bitmap[i]=0;
    used_pages=0;
}

void *pmm_alloc_page(void)
{
    for(unsigned long w=0;w<PMM_WORDS;w++) {
        if(bitmap[w]==0xFFFFFFFFu) continue;
        for(unsigned int b=0;b<32;b++) {
            if(bitmap[w] & (1u<<b)) continue;
            bitmap[w] |= (1u<<b);
            used_pages++;
            return (void*)(PMM_ARENA_BASE + ((w*32UL+b)*PMM_PAGE_SIZE));
        }
    }
    return (void*)0;
}

void *pmm_alloc_pages(unsigned long count)
{
    if(count == 0) return (void*)0;
    unsigned long run = 0;
    for(unsigned long i=0;i<PMM_PAGES;i++) {
        unsigned long w = i / 32UL;
        unsigned int b = (unsigned int)(i % 32UL);
        if(!(bitmap[w] & (1u<<b))) { run++; if(run == count) {
            unsigned long start = i - count + 1;
            for(unsigned long k=0;k<count;k++) {
                unsigned long kw = (start+k)/32UL;
                unsigned int kb = (unsigned int)((start+k)%32UL);
                bitmap[kw] |= (1u<<kb);
            }
            used_pages += count;
            return (void*)(PMM_ARENA_BASE + start*PMM_PAGE_SIZE);
        } } else run = 0;
    }
    return (void*)0;
}

void pmm_free_pages(void *p, unsigned long count)
{
    for(unsigned long i=0;i<count;i++) pmm_free_page((void*)((unsigned long)p + i*PMM_PAGE_SIZE));
}

void pmm_free_page(void *p)
{
    unsigned long pa = (unsigned long)p;
    if(pa < PMM_ARENA_BASE) return;
    unsigned long idx = (pa - PMM_ARENA_BASE) / PMM_PAGE_SIZE;
    if(idx >= PMM_PAGES) return;
    unsigned long w = idx / 32UL;
    unsigned int b = (unsigned int)(idx % 32UL);
    if(!(bitmap[w] & (1u<<b))) return;
    bitmap[w] &= ~(1u<<b);
    if(used_pages) used_pages--;
}

void cmd_pmm(void)
{
    kprintf("PMM arena:\n");
    kprintf("  base:  %lx\n", PMM_ARENA_BASE);
    kprintf("  pages: %lu (%lu KB)\n", PMM_PAGES, (PMM_PAGES*PMM_PAGE_SIZE)/1024UL);
    kprintf("  used:  %lu free: %lu\n", used_pages, PMM_PAGES-used_pages);
}
