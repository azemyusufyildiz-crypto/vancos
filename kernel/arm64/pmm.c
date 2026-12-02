#include "pmm.h"

/* Stage 01 PMM: bitmap allocator over a fixed QEMU virt arena.
 * Limitations (documented): fixed base/count, not boot-memory-map driven,
 * no per-page owner tagging, no NUMA. Debug checks catch invalid/double free. */

#define PMM_ARENA_BASE 0x41000000UL
#define PMM_PAGES      8192UL
#define PMM_WORDS      (PMM_PAGES / 32UL)

static unsigned int bitmap[PMM_WORDS];
static unsigned long used_pages;
static unsigned long stat_alloc_ok;
static unsigned long stat_alloc_fail;
static unsigned long stat_free_ok;
static unsigned long stat_free_fail;
static unsigned long stat_double_free;
static unsigned long stat_invalid_free;

static int pmm_index(void *p, unsigned long *idx_out)
{
    unsigned long pa = (unsigned long)p;
    if(pa < PMM_ARENA_BASE) return -1;
    if((pa - PMM_ARENA_BASE) % PMM_PAGE_SIZE) return -1;
    unsigned long idx = (pa - PMM_ARENA_BASE) / PMM_PAGE_SIZE;
    if(idx >= PMM_PAGES) return -1;
    *idx_out = idx;
    return 0;
}

int pmm_page_valid(void *p)
{
    unsigned long idx;
    return pmm_index(p, &idx) == 0;
}

void pmm_init(void)
{
    for(unsigned long i=0;i<PMM_WORDS;i++) bitmap[i]=0;
    used_pages=0;
    stat_alloc_ok = stat_alloc_fail = stat_free_ok = stat_free_fail = 0;
    stat_double_free = stat_invalid_free = 0;
}

void *pmm_alloc_page(void)
{
    for(unsigned long w=0;w<PMM_WORDS;w++) {
        if(bitmap[w]==0xFFFFFFFFu) continue;
        for(unsigned int b=0;b<32;b++) {
            if(bitmap[w] & (1u<<b)) continue;
            bitmap[w] |= (1u<<b);
            used_pages++;
            stat_alloc_ok++;
            return (void*)(PMM_ARENA_BASE + ((w*32UL+b)*PMM_PAGE_SIZE));
        }
    }
    stat_alloc_fail++;
    return (void*)0;
}

void *pmm_alloc_pages(unsigned long count)
{
    if(count == 0) { stat_alloc_fail++; return (void*)0; }
    if(count > PMM_PAGES) { stat_alloc_fail++; return (void*)0; }
    unsigned long run = 0;
    for(unsigned long i=0;i<PMM_PAGES;i++) {
        unsigned long w = i / 32UL;
        unsigned int b = (unsigned int)(i % 32UL);
        if(!(bitmap[w] & (1u<<b))) {
            run++;
            if(run == count) {
                unsigned long start = i - count + 1;
                for(unsigned long k=0;k<count;k++) {
                    unsigned long kw = (start+k)/32UL;
                    unsigned int kb = (unsigned int)((start+k)%32UL);
                    bitmap[kw] |= (1u<<kb);
                }
                used_pages += count;
                stat_alloc_ok++;
                return (void*)(PMM_ARENA_BASE + start*PMM_PAGE_SIZE);
            }
        } else run = 0;
    }
    stat_alloc_fail++;
    return (void*)0;
}

int pmm_free_page(void *p)
{
    unsigned long idx;
    if(pmm_index(p, &idx) != 0) { stat_invalid_free++; stat_free_fail++; return -1; }
    unsigned long w = idx / 32UL;
    unsigned int b = (unsigned int)(idx % 32UL);
    if(!(bitmap[w] & (1u<<b))) { stat_double_free++; stat_free_fail++; return -2; }
    bitmap[w] &= ~(1u<<b);
    if(used_pages) used_pages--;
    stat_free_ok++;
    return 0;
}

int pmm_free_pages(void *p, unsigned long count)
{
    if(count == 0) return -1;
    /* Validate whole range first to avoid partial frees on bad input. */
    for(unsigned long i=0;i<count;i++) {
        void *pg = (void*)((unsigned long)p + i*PMM_PAGE_SIZE);
        unsigned long idx;
        if(pmm_index(pg, &idx) != 0) { stat_invalid_free++; stat_free_fail++; return -1; }
        unsigned long w = idx / 32UL;
        unsigned int b = (unsigned int)(idx % 32UL);
        if(!(bitmap[w] & (1u<<b))) { stat_double_free++; stat_free_fail++; return -2; }
    }
    for(unsigned long i=0;i<count;i++)
        pmm_free_page((void*)((unsigned long)p + i*PMM_PAGE_SIZE));
    return 0;
}

void pmm_get_stats(pmm_stats_t *out)
{
    if(!out) return;
    out->base = PMM_ARENA_BASE;
    out->pages = PMM_PAGES;
    out->used = used_pages;
    out->free = PMM_PAGES - used_pages;
    out->alloc_ok = stat_alloc_ok;
    out->alloc_fail = stat_alloc_fail;
    out->free_ok = stat_free_ok;
    out->free_fail = stat_free_fail;
    out->double_free = stat_double_free;
    out->invalid_free = stat_invalid_free;
}

void cmd_pmm(void)
{
    pmm_stats_t s;
    pmm_get_stats(&s);
    kprintf("PMM arena:\n");
    kprintf("  base:  %lx\n", s.base);
    kprintf("  pages: %lu (%lu KB)\n", s.pages, (s.pages*PMM_PAGE_SIZE)/1024UL);
    kprintf("  used:  %lu free: %lu\n", s.used, s.free);
    kprintf("  alloc ok/fail: %lu/%lu\n", s.alloc_ok, s.alloc_fail);
    kprintf("  free  ok/fail: %lu/%lu\n", s.free_ok, s.free_fail);
    kprintf("  double/invalid free: %lu/%lu\n", s.double_free, s.invalid_free);
}
