#include "pmm.h"
#include "fdt.h"
#include "probe.h"
#include "spinlock.h"

/* PMM: bitmap allocator over the RAM range reported by the boot DTB.
 * The kernel image/BSS/stack and the DTB itself are reserved. If no DTB is
 * available we fall back to the old fixed QEMU arena. Still missing:
 * per-page owner tagging, /reserved-memory parsing, NUMA. */

#define PMM_FALLBACK_BASE  0x41000000UL
#define PMM_FALLBACK_PAGES 8192UL
#define PMM_MAX_PAGES      262144UL /* 1 GiB */
#define PMM_MAX_WORDS      (PMM_MAX_PAGES / 32UL)

extern char __end[];
extern char __stack_top[];

static unsigned long arena_base;
static unsigned long arena_pages;
static int arena_source; /* 0=fallback, 1=DTB, 2=fw_cfg, 3=fault probe */
static unsigned int bitmap[PMM_MAX_WORDS];
static unsigned long used_pages;
static unsigned long stat_alloc_ok;
static unsigned long stat_alloc_fail;
static unsigned long stat_free_ok;
static unsigned long stat_free_fail;
static unsigned long stat_double_free;
static unsigned long stat_invalid_free;
static spinlock_t pmm_lock = SPINLOCK_INIT;

static int pmm_index(void *p, unsigned long *idx_out)
{
    unsigned long pa = (unsigned long)p;
    if(pa < arena_base) return -1;
    if((pa - arena_base) % PMM_PAGE_SIZE) return -1;
    unsigned long idx = (pa - arena_base) / PMM_PAGE_SIZE;
    if(idx >= arena_pages) return -1;
    *idx_out = idx;
    return 0;
}

int pmm_page_valid(void *p)
{
    unsigned long idx;
    return pmm_index(p, &idx) == 0;
}

static void reserve_range(unsigned long start, unsigned long size)
{
    if(size == 0) return;
    unsigned long end;
    if(__builtin_add_overflow(start, size, &end)) return;
    unsigned long lo = start < arena_base ? arena_base : start;
    unsigned long hi = end > arena_base + arena_pages * PMM_PAGE_SIZE
                     ? arena_base + arena_pages * PMM_PAGE_SIZE : end;
    if(lo >= hi) return;
    lo &= ~(PMM_PAGE_SIZE - 1UL);
    hi = (hi + PMM_PAGE_SIZE - 1UL) & ~(PMM_PAGE_SIZE - 1UL);
    for(unsigned long pa=lo; pa<hi; pa+=PMM_PAGE_SIZE) {
        unsigned long idx;
        if(pmm_index((void*)pa, &idx) != 0) continue;
        unsigned long w = idx / 32UL;
        unsigned int b = (unsigned int)(idx % 32UL);
        if(!(bitmap[w] & (1u<<b))) { bitmap[w] |= (1u<<b); used_pages++; }
    }
}

void pmm_init(void)
{
    for(unsigned long i=0;i<PMM_MAX_WORDS;i++) bitmap[i]=0;

    unsigned long ram_base = 0, ram_size = 0;
    unsigned long base = 0, pages = 0;
    arena_source = 0;

    if(fdt_memory_range(&ram_base, &ram_size) == 0 && ram_size >= PMM_PAGE_SIZE) {
        arena_source = 1;
    } else {
        ram_base = 0;
        ram_size = fdt_fwcfg_ram_size();
        if(ram_size >= 1024UL * 1024UL) {
            ram_base = 0x40000000UL;
            arena_source = 2;
        } else {
            unsigned long probed = probe_ram_end(0x40000000UL, 0x80000000UL);
            if(probed > 0x40100000UL) {
                ram_base = 0x40000000UL;
                ram_size = probed - ram_base;
                arena_source = 3;
            }
        }
    }
    if(ram_size >= PMM_PAGE_SIZE) {
        unsigned long ram_end;
        if(!__builtin_add_overflow(ram_base, ram_size, &ram_end)) {
            unsigned long reserved_end = (unsigned long)__stack_top;
            if(reserved_end < ram_base) reserved_end = ram_base;
            base = (reserved_end + PMM_PAGE_SIZE - 1UL) & ~(PMM_PAGE_SIZE - 1UL);
            if(base < ram_base) base = ram_base;
            unsigned long limit = ram_end;
            /* Kernel identity map currently covers 0x40000000..0x7fffffff. */
            if(limit > 0x80000000UL) limit = 0x80000000UL;
            if(limit > base) pages = (limit - base) / PMM_PAGE_SIZE;
            if(pages > PMM_MAX_PAGES) pages = PMM_MAX_PAGES;
            if(pages == 0) arena_source = 0;
        }
    }
    if(pages == 0) {
        base = PMM_FALLBACK_BASE;
        pages = PMM_FALLBACK_PAGES;
    }
    arena_base = base;
    arena_pages = pages;
    used_pages = 0;
    stat_alloc_ok = stat_alloc_fail = stat_free_ok = stat_free_fail = 0;
    stat_double_free = stat_invalid_free = 0;

    if(arena_source) {
        reserve_range((unsigned long)__end, (unsigned long)__stack_top - (unsigned long)__end);
    }
    if(fdt_available()) reserve_range(fdt_base(), fdt_total_size());
}

void *pmm_alloc_page(void)
{
    unsigned long flags;
    spin_lock_irqsave(&pmm_lock, &flags);
    for(unsigned long i=0;i<arena_pages;i++) {
        unsigned long w = i / 32UL;
        unsigned int b = (unsigned int)(i % 32UL);
        if(bitmap[w] & (1u<<b)) continue;
        bitmap[w] |= (1u<<b);
        used_pages++;
        stat_alloc_ok++;
        spin_unlock_irqrestore(&pmm_lock, flags);
        return (void*)(arena_base + i*PMM_PAGE_SIZE);
    }
    stat_alloc_fail++;
    spin_unlock_irqrestore(&pmm_lock, flags);
    return (void*)0;
}

void *pmm_alloc_pages(unsigned long count)
{
    if(count == 0) { stat_alloc_fail++; return (void*)0; }
    if(count > arena_pages) { stat_alloc_fail++; return (void*)0; }
    unsigned long flags;
    spin_lock_irqsave(&pmm_lock, &flags);
    unsigned long run = 0;
    for(unsigned long i=0;i<arena_pages;i++) {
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
                spin_unlock_irqrestore(&pmm_lock, flags);
                return (void*)(arena_base + start*PMM_PAGE_SIZE);
            }
        } else run = 0;
    }
    stat_alloc_fail++;
    spin_unlock_irqrestore(&pmm_lock, flags);
    return (void*)0;
}

/* Caller holds pmm_lock. */
static int pmm_free_one(void *p)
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

int pmm_free_page(void *p)
{
    unsigned long flags;
    spin_lock_irqsave(&pmm_lock, &flags);
    int rc = pmm_free_one(p);
    spin_unlock_irqrestore(&pmm_lock, flags);
    return rc;
}

int pmm_free_pages(void *p, unsigned long count)
{
    if(count == 0) return -1;
    unsigned long flags;
    spin_lock_irqsave(&pmm_lock, &flags);
    /* Validate whole range first to avoid partial frees on bad input. */
    for(unsigned long i=0;i<count;i++) {
        void *pg = (void*)((unsigned long)p + i*PMM_PAGE_SIZE);
        unsigned long idx;
        if(pmm_index(pg, &idx) != 0) { stat_invalid_free++; stat_free_fail++; spin_unlock_irqrestore(&pmm_lock, flags); return -1; }
        unsigned long w = idx / 32UL;
        unsigned int b = (unsigned int)(idx % 32UL);
        if(!(bitmap[w] & (1u<<b))) { stat_double_free++; stat_free_fail++; spin_unlock_irqrestore(&pmm_lock, flags); return -2; }
    }
    for(unsigned long i=0;i<count;i++)
        pmm_free_one((void*)((unsigned long)p + i*PMM_PAGE_SIZE));
    spin_unlock_irqrestore(&pmm_lock, flags);
    return 0;
}

void pmm_get_stats(pmm_stats_t *out)
{
    if(!out) return;
    unsigned long flags;
    spin_lock_irqsave(&pmm_lock, &flags);
    out->base = arena_base;
    out->pages = arena_pages;
    out->used = used_pages;
    out->free = arena_pages - used_pages;
    out->alloc_ok = stat_alloc_ok;
    out->alloc_fail = stat_alloc_fail;
    out->free_ok = stat_free_ok;
    out->free_fail = stat_free_fail;
    out->double_free = stat_double_free;
    out->invalid_free = stat_invalid_free;
    spin_unlock_irqrestore(&pmm_lock, flags);
}

void cmd_pmm(void)
{
    pmm_stats_t s;
    pmm_get_stats(&s);
    kprintf("PMM arena:\n");
    const char *src = "fallback arena";
    if(arena_source == 1) src = "DTB memory map";
    else if(arena_source == 2) src = "fw_cfg RAM size";
    else if(arena_source == 3) src = "fault-probed RAM";
    kprintf("  base:  %lx (%s)\n", s.base, src);
    kprintf("  pages: %lu (%lu KB)\n", s.pages, (s.pages*PMM_PAGE_SIZE)/1024UL);
    kprintf("  used:  %lu free: %lu\n", s.used, s.free);
    kprintf("  alloc ok/fail: %lu/%lu\n", s.alloc_ok, s.alloc_fail);
    kprintf("  free  ok/fail: %lu/%lu\n", s.free_ok, s.free_fail);
    kprintf("  double/invalid free: %lu/%lu\n", s.double_free, s.invalid_free);
}
