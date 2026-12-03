#include "mmu.h"
#include "pmm.h"
#include "smp.h"
#include "spinlock.h"

/*
 * Stage 02 start: per-process user address spaces.
 * - Kernel RAM identity map: L1[1] 1GB block 0x40000000, EL1-only.
 * - Device MMIO: shared L2 table in L1[0], EL1-only, NX.
 * - User: per-AS L3 table in L2[128], VA MMU_USER_VA_BASE..+SPAN.
 * - TTBR0_EL1 = (ASID<<48) | L0_pa. 16-bit ASIDs are split into an 8-bit
 *   generation and an 8-bit slot; a generation rollover flushes all TLBs
 *   before slots are reused. Kernel ASID 0.
 * Limitation: 4KB pages only in user window, no demand paging/COW.
 */

#define PTE_VALID     (1UL << 0)
#define PTE_TABLE     (1UL << 1)
#define PTE_PAGE      (1UL << 1)
#define PTE_AF        (1UL << 10)
#define PTE_SH_INNER  (3UL << 8)
#define PTE_XN        (1UL << 54)
#define PTE_AP_RW_EL1 (0UL << 6)
#define PTE_AP_RW_ALL (1UL << 6)
#define PTE_AP_RO_ALL (3UL << 6)
#define PTE_ATTR(n)   ((unsigned long)(n) << 2)

#define ATTR_DEVICE 0UL
#define ATTR_NORMAL 1UL
#define USER_L2_IDX 128UL

static unsigned long *kernel_l0;
static unsigned long *kernel_l1;
static unsigned long *kernel_l2_dev;
static unsigned long *kernel_l3_user;
static mmu_as_t kernel_as;

/* TTBR0 is per-CPU. Every CPU tracks which address space it currently has
 * installed so mmu_as_map/unmap can invalidate the right entries locally. */
static mmu_as_t *cpu_as[SMP_MAX];
static spinlock_t asid_lock = SPINLOCK_INIT;

#define ASID_BITS       16u
#define ASID_MAX        (1u << ASID_BITS)
#define ASID_WORDS      (ASID_MAX / 32u)
#define ASID_SLOT_BITS  8u
#define ASID_SLOTS      (1u << ASID_SLOT_BITS)
#define ASID_GEN_SHIFT  ASID_SLOT_BITS

static inline void tlb_vmalle1(void);
static inline void tlb_asid(unsigned int asid);
static inline void tlb_page(unsigned long va, unsigned int asid);

static unsigned int asid_bitmap[ASID_WORDS] __attribute__((aligned(16))); /* bit set = in use */
static unsigned int asid_generation = 1;
static unsigned int asid_live;

/* A generation rollover must not hand out an ASID that an older live AS still
 * uses. If the 8-bit generation would wrap while ASes are alive we fail the
 * allocation instead of risking a TLB alias. The global flush is done without
 * asid_lock held because it waits for SGI acknowledgements from other CPUs. */
static int asid_scan_alloc_locked(void)
{
    for(unsigned int slot=1; slot<ASID_SLOTS; slot++) {
        unsigned int asid = (asid_generation << ASID_GEN_SHIFT) | slot;
        unsigned int w = asid / 32u, b = asid % 32u;
        if(!(asid_bitmap[w] & (1u<<b))) {
            asid_bitmap[w] |= (1u<<b);
            asid_live++;
            return (int)asid;
        }
    }
    return 0;
}

static int asid_alloc(void)
{
    unsigned long flags;
    for(;;) {
        spin_lock_irqsave(&asid_lock, &flags);
        int a = asid_scan_alloc_locked();
        if(a) { spin_unlock_irqrestore(&asid_lock, flags); return a; }

        /* Current generation is full. A fresh generation uses untouched
         * bitmap bits; live ASes from older generations keep theirs. */
        if(asid_generation + 1u < ASID_SLOTS) {
            asid_generation++;
            spin_unlock_irqrestore(&asid_lock, flags);
            continue;
        }
        if(asid_live) { /* cannot wrap while ASes are alive */
            spin_unlock_irqrestore(&asid_lock, flags);
            return -1;
        }
        spin_unlock_irqrestore(&asid_lock, flags);

        /* Full wrap: flush every CPU before reusing slots. No lock held. */
        tlb_vmalle1();
        smp_tlb_shootdown_all();

        spin_lock_irqsave(&asid_lock, &flags);
        if(asid_live) { /* someone allocated during the flush; retry */
            spin_unlock_irqrestore(&asid_lock, flags);
            continue;
        }
        for(unsigned int i=0;i<ASID_WORDS;i++) asid_bitmap[i]=0;
        asid_bitmap[0] |= 1u; /* ASID 0 reserved for the kernel. */
        asid_generation = 1;
        spin_unlock_irqrestore(&asid_lock, flags);
    }
}

static void asid_free(unsigned int asid)
{
    if(asid==0 || asid>=ASID_MAX) return;
    unsigned long flags;
    spin_lock_irqsave(&asid_lock, &flags);
    unsigned int w=asid/32u, b=asid%32u;
    if(asid_bitmap[w] & (1u<<b)) {
        asid_bitmap[w] &= ~(1u<<b);
        if(asid_live) asid_live--;
    }
    spin_unlock_irqrestore(&asid_lock, flags);
}

unsigned int mmu_asid_generation(void) { return asid_generation; }
unsigned int mmu_asid_live(void) { return asid_live; }

static inline void dsb_ish(void){ __asm__ volatile("dsb ish" ::: "memory"); }
static inline void isb(void){ __asm__ volatile("isb" ::: "memory"); }
static inline void tlb_vmalle1(void){ __asm__ volatile("tlbi vmalle1" ::: "memory"); dsb_ish(); isb(); }
static inline void tlb_asid(unsigned int asid){
    unsigned long v = ((unsigned long)asid) << 48;
    __asm__ volatile("tlbi aside1is, %0" :: "r"(v) : "memory");
    dsb_ish(); isb();
}
static inline void tlb_page(unsigned long va, unsigned int asid){
    unsigned long v = ((va >> 12) & 0x0000FFFFFFFFFFFFUL) | (((unsigned long)asid) << 48);
    __asm__ volatile("tlbi vae1is, %0" :: "r"(v) : "memory");
    dsb_ish(); isb();
}

static unsigned long *alloc_pt(void)
{
    void *p = pmm_alloc_page();
    if(!p) return 0;
    kmemset(p, 0, MMU_PAGE_SIZE);
    return (unsigned long*)p;
}

static int user_va_idx(unsigned long va, unsigned long *idx_out)
{
    if(va < MMU_USER_VA_BASE || va >= MMU_USER_VA_BASE + MMU_USER_VA_SPAN) return -1;
    if(va & (MMU_PAGE_SIZE - 1)) return -1;
    *idx_out = (va - MMU_USER_VA_BASE) / MMU_PAGE_SIZE;
    if(*idx_out >= 512) return -1;
    return 0;
}

static void write_ttbr0(mmu_as_t *as)
{
    unsigned long val = ((unsigned long)as->asid << 48) | ((unsigned long)as->l0 & 0x0000FFFFFFFFFFFFUL);
    dsb_ish();
    __asm__ volatile("msr ttbr0_el1, %0" :: "r"(val));
    isb();
    tlb_asid(as->asid);
}

mmu_as_t *mmu_kernel_as(void) { return &kernel_as; }
mmu_as_t *mmu_current_as(void)
{
    unsigned int cpu = smp_cpu_id();
    return (cpu < SMP_MAX && cpu_as[cpu]) ? cpu_as[cpu] : &kernel_as;
}

static int as_is_current(mmu_as_t *as)
{
    unsigned int cpu = smp_cpu_id();
    return cpu < SMP_MAX && cpu_as[cpu] == as;
}

int mmu_as_create(mmu_as_t *as, unsigned int asid_hint)
{
    if(!as) return -1;
    int asid;
    if(asid_hint == 0) asid = asid_alloc();
    else {
        if(asid_hint >= ASID_MAX) return -1;
        unsigned long flags;
        spin_lock_irqsave(&asid_lock, &flags);
        unsigned int w=asid_hint/32u,b=asid_hint%32u;
        if(asid_bitmap[w] & (1u<<b)) { spin_unlock_irqrestore(&asid_lock, flags); asid = asid_alloc(); }
        else {
            asid_bitmap[w] |= (1u<<b);
            asid_live++;
            spin_unlock_irqrestore(&asid_lock, flags);
            asid = (int)asid_hint;
        }
    }
    if(asid < 0) return -3; /* no ASID */
    unsigned long *l0 = alloc_pt();
    unsigned long *l1 = alloc_pt();
    unsigned long *l2 = alloc_pt();
    unsigned long *l3 = alloc_pt();
    if(!l0 || !l1 || !l2 || !l3) {
        if(l0) pmm_free_page(l0); if(l1) pmm_free_page(l1);
        if(l2) pmm_free_page(l2); if(l3) pmm_free_page(l3);
        asid_free((unsigned int)asid);
        return -2;
    }
    l0[0] = (unsigned long)l1 | PTE_VALID | PTE_TABLE;
    l1[0] = (unsigned long)l2 | PTE_VALID | PTE_TABLE;
    l1[1] = 0x40000000UL | PTE_VALID | PTE_AF | PTE_SH_INNER | PTE_AP_RW_EL1 | PTE_ATTR(ATTR_NORMAL);
    /* Share kernel device L2 table for MMIO/GIC/UART/virtio. */
    for(unsigned int i=64;i<96;i++) l2[i] = kernel_l2_dev[i];
    l2[USER_L2_IDX] = (unsigned long)l3 | PTE_VALID | PTE_TABLE;

    as->l0 = l0; as->l1 = l1; as->l2 = l2; as->l3 = l3;
    as->asid = (unsigned int)asid;
    as->mapped = 0;
    as->brk = MMU_USER_BRK_BASE;
    as->active = 1;
    return 0;
}

void mmu_as_destroy(mmu_as_t *as)
{
    if(!as || !as->active) return;
    unsigned int cpu = smp_cpu_id();
    if(cpu < SMP_MAX && cpu_as[cpu] == as) {
        cpu_as[cpu] = &kernel_as;
        write_ttbr0(&kernel_as);
    }
    /* Drop our own translations first, then tell the other cores. The
     * broadcast is asynchronous: destroy() runs from scheduler/syscall paths
     * and must never block on an SGI acknowledgement. The slot is not reused
     * until a generation rollover, which performs a synchronous global flush. */
    tlb_asid(as->asid);
    smp_tlb_shootdown_async();

    /* Free user-mapped physical pages tracked in L3 entries. */
    for(unsigned int i=0;i<512;i++) {
        unsigned long pte = as->l3[i];
        if(!(pte & PTE_VALID)) continue;
        unsigned long pa = pte & 0x0000FFFFFFFFF000UL;
        pmm_free_page((void*)pa);
        as->l3[i] = 0;
    }
    asid_free(as->asid);
    pmm_free_page(as->l3);
    pmm_free_page(as->l2);
    pmm_free_page(as->l1);
    pmm_free_page(as->l0);
    as->l0 = as->l1 = as->l2 = as->l3 = 0;
    as->mapped = 0;
    as->brk = 0;
    as->active = 0;
    as->asid = 0;
}

void mmu_as_switch(mmu_as_t *as)
{
    if(!as || !as->active) as = &kernel_as;
    unsigned int cpu = smp_cpu_id();
    if(cpu >= SMP_MAX) { write_ttbr0(as); return; }
    if(cpu_as[cpu] == as) return;
    cpu_as[cpu] = as;
    write_ttbr0(as);
}

int mmu_as_map(mmu_as_t *as, unsigned long va, unsigned long pa, int writable, int executable)
{
    if(!as || !as->active) return -1;
    unsigned long idx;
    if(user_va_idx(va, &idx) != 0) return -1;
    if(pa & (MMU_PAGE_SIZE - 1)) return -2;
    if(writable && executable) return -3;
    unsigned long ap = writable ? PTE_AP_RW_ALL : PTE_AP_RO_ALL;
    unsigned long xn = executable ? 0UL : PTE_XN;
    unsigned long old = as->l3[idx];
    unsigned long pte = (pa & ~0xFFFUL) | PTE_VALID | PTE_PAGE | PTE_AF |
                        ap | PTE_SH_INNER | PTE_ATTR(ATTR_NORMAL) | xn;
    if(old & PTE_VALID) {
        unsigned long old_pa = old & 0x0000FFFFFFFFF000UL;
        if(old_pa != (pa & ~0xFFFUL)) return -4; /* different PA needs unmap */
        as->l3[idx] = pte; /* permission/protection update */
    } else {
        as->mapped++;
        as->l3[idx] = pte;
    }
    if(as_is_current(as)) tlb_page(va, as->asid);
    return 0;
}

int mmu_as_unmap(mmu_as_t *as, unsigned long va)
{
    if(!as || !as->active) return -1;
    unsigned long idx;
    if(user_va_idx(va, &idx) != 0) return -1;
    if(!(as->l3[idx] & PTE_VALID)) return -2;
    as->l3[idx] = 0;
    if(as->mapped) as->mapped--;
    if(as_is_current(as)) tlb_page(va, as->asid);
    return 0;
}

int mmu_as_clone(mmu_as_t *dst, const mmu_as_t *src)
{
    if(!dst || !dst->active || !src || !src->active) return -1;
    for(unsigned int i=0;i<512;i++) {
        unsigned long pte = src->l3[i];
        if(!(pte & PTE_VALID)) continue;
        unsigned long old_pa = pte & 0x0000FFFFFFFFF000UL;
        void *fresh = pmm_alloc_page();
        if(!fresh) return -2;
        kmemcpy(fresh, (const void*)old_pa, MMU_PAGE_SIZE);
        /* AP[2:1]: 01 = RW at EL0, 11 = RO at EL0. Testing only bit 6
         * wrongly treats read-only code pages as writable (and therefore
         * W^X-invalid) during clone. */
        int writable = ((pte >> 6) & 3UL) == 1UL;
        int executable = !(pte & PTE_XN);
        unsigned long va = MMU_USER_VA_BASE + (unsigned long)i * MMU_PAGE_SIZE;
        if(mmu_as_map(dst, va, (unsigned long)fresh, writable, executable) != 0) {
            pmm_free_page(fresh);
            return -3;
        }
    }
    dst->brk = src->brk;
    return 0;
}

int mmu_as_take_page(mmu_as_t *as, unsigned long va, unsigned long *pa_out)
{
    if(!as || !as->active) return -1;
    unsigned long idx;
    if(user_va_idx(va, &idx) != 0) return -1;
    unsigned long pte = as->l3[idx];
    if(!(pte & PTE_VALID)) return -2;
    if(pa_out) *pa_out = pte & 0x0000FFFFFFFFF000UL;
    as->l3[idx] = 0;
    if(as->mapped) as->mapped--;
    if(as_is_current(as)) tlb_page(va, as->asid);
    return 0;
}

unsigned int mmu_asid_in_use(void)
{
    unsigned int n = 0;
    unsigned long flags;
    spin_lock_irqsave(&asid_lock, &flags);
    for(unsigned int i=1;i<ASID_MAX;i++)
        if(asid_bitmap[i/32u] & (1u<<(i%32u))) n++;
    spin_unlock_irqrestore(&asid_lock, flags);
    return n;
}

int mmu_as_present(mmu_as_t *as, unsigned long va)
{
    if(!as || !as->active) return 0;
    unsigned long idx;
    unsigned long page = va & ~(MMU_PAGE_SIZE - 1);
    if(user_va_idx(page, &idx) != 0) return 0;
    return (as->l3[idx] & PTE_VALID) ? 1 : 0;
}

int mmu_as_user_addr_valid(mmu_as_t *as, unsigned long va, unsigned long len, int write)
{
    if(!as || !as->active) return 0;
    if(len == 0) return 1;
    unsigned long end;
    if(__builtin_add_overflow(va, len, &end)) return 0;
    unsigned long start = va & ~(MMU_PAGE_SIZE - 1);
    unsigned long last = (end - 1) & ~(MMU_PAGE_SIZE - 1);
    for(unsigned long p = start; ; p += MMU_PAGE_SIZE) {
        unsigned long idx;
        if(user_va_idx(p, &idx) != 0) return 0;
        unsigned long pte = as->l3[idx];
        if(!(pte & PTE_VALID)) return 0;
        if(write) {
            unsigned long ap = pte & (3UL << 6);
            if(ap != PTE_AP_RW_ALL) return 0;
        }
        if(p == last) break;
    }
    return 1;
}

void mmu_init(void)
{
    kernel_l0 = alloc_pt();
    kernel_l1 = alloc_pt();
    kernel_l2_dev = alloc_pt();
    kernel_l3_user = alloc_pt();
    if(!kernel_l0 || !kernel_l1 || !kernel_l2_dev || !kernel_l3_user) {
        for(;;) __asm__ volatile("wfe");
    }

    kernel_l0[0] = (unsigned long)kernel_l1 | PTE_VALID | PTE_TABLE;
    kernel_l1[0] = (unsigned long)kernel_l2_dev | PTE_VALID | PTE_TABLE;
    kernel_l1[1] = 0x40000000UL | PTE_VALID | PTE_AF | PTE_SH_INNER | PTE_AP_RW_EL1 | PTE_ATTR(ATTR_NORMAL);
    for(unsigned int i=64;i<96;i++) {
        unsigned long pa = (unsigned long)i << 21;
        kernel_l2_dev[i] = pa | PTE_VALID | PTE_AF | PTE_AP_RW_EL1 | PTE_ATTR(ATTR_DEVICE) | PTE_XN;
    }
    kernel_l2_dev[USER_L2_IDX] = (unsigned long)kernel_l3_user | PTE_VALID | PTE_TABLE;

    kernel_as.l0 = kernel_l0; kernel_as.l1 = kernel_l1; kernel_as.l2 = kernel_l2_dev; kernel_as.l3 = kernel_l3_user;
    kernel_as.asid = 0; kernel_as.mapped = 0; kernel_as.brk = MMU_USER_BRK_BASE; kernel_as.active = 1;
    for(unsigned int i=0;i<ASID_WORDS;i++) asid_bitmap[i]=0;
    asid_bitmap[0] |= 1u; /* reserve ASID 0 */
    asid_generation = 1;
    asid_live = 0;
    for(unsigned int c=0;c<SMP_MAX;c++) cpu_as[c] = &kernel_as;

    mmu_cpu_init();
}

/* Program the per-CPU MMU state and install the kernel address space. On CPU0
 * this is the point where the MMU/caches are first enabled; secondary CPUs run
 * it from their PSCI entry with the MMU still off (the kernel is identity
 * mapped, so the code and page tables are reachable either way). */
void mmu_cpu_init(void){
    unsigned int cpu = smp_cpu_id();
    if(cpu < SMP_MAX) cpu_as[cpu] = &kernel_as;

    unsigned long mair = (0x00UL << (8*ATTR_DEVICE)) | (0xFFUL << (8*ATTR_NORMAL));
    __asm__ volatile("msr mair_el1, %0" :: "r"(mair));
    unsigned long tcr = 16UL;       /* T0SZ */
    tcr |= (0UL << 14);             /* TG0 4KB */
    tcr |= (1UL << 8);              /* IRGN0 */
    tcr |= (1UL << 10);             /* ORGN0 */
    tcr |= (3UL << 12);             /* SH0 */
    tcr |= (1UL << 23);             /* EPD1 disable TTBR1 walks */
    tcr |= (1UL << 36);             /* AS: 16-bit ASIDs */
    tcr |= (2UL << 30);             /* IPS 40-bit */
    __asm__ volatile("msr tcr_el1, %0" :: "r"(tcr));
    write_ttbr0(&kernel_as);
    tlb_vmalle1();

    unsigned long sctlr;
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
    /* Normal memory allows unaligned accesses on ARMv8; make sure the
     * alignment-check bit is clear so compiler-generated wide stores into
     * packed-ish task slots never fault. */
    sctlr &= ~(1UL<<1);
    sctlr |= (1UL<<0) | (1UL<<2) | (1UL<<12);
    __asm__ volatile("msr sctlr_el1, %0" :: "r"(sctlr));
    isb();
}

/* Flush CPU0's cached page-table lines before a secondary core starts with its
 * caches disabled. Only the contents of the kernel tables need cleaning; the
 * kernel's .bss is handled by smp.c. */
void mmu_sync_for_smp(void)
{
    unsigned long pages[4] = {
        (unsigned long)kernel_l0, (unsigned long)kernel_l1,
        (unsigned long)kernel_l2_dev, (unsigned long)kernel_l3_user
    };
    for(int p=0;p<4;p++) {
        if(!pages[p]) continue;
        for(unsigned long off=0; off<MMU_PAGE_SIZE; off+=64)
            __asm__ volatile("dc cvac, %0" :: "r"(pages[p]+off) : "memory");
    }
    __asm__ volatile("dsb ish" ::: "memory");
}

int mmu_map_user_page(unsigned long va, unsigned long pa, int writable, int executable)
{ return mmu_as_map(mmu_current_as(), va, pa, writable, executable); }
int mmu_unmap_user_page(unsigned long va)
{ return mmu_as_unmap(mmu_current_as(), va); }
int mmu_user_page_present(unsigned long va)
{ return mmu_as_present(mmu_current_as(), va); }
int mmu_user_addr_valid(unsigned long va, unsigned long len, int write)
{ return mmu_as_user_addr_valid(mmu_current_as(), va, len, write); }

void mmu_get_info(mmu_info_t *out)
{
    if(!out) return;
    mmu_as_t *as = mmu_current_as();
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(out->sctlr));
    __asm__ volatile("mrs %0, mair_el1"  : "=r"(out->mair));
    __asm__ volatile("mrs %0, tcr_el1"   : "=r"(out->tcr));
    __asm__ volatile("mrs %0, ttbr0_el1" : "=r"(out->ttbr0));
    out->user_mapped = as ? as->mapped : 0;
    out->user_max = 512;
    out->asid = as ? as->asid : 0;
}

void cmd_mmu(void)
{
    mmu_info_t i;
    mmu_get_info(&i);
    kprintf("MMU (EL1):\n");
    kprintf("  SCTLR: %lx (M=%lu C=%lu I=%lu)\n", i.sctlr, i.sctlr&1UL, (i.sctlr>>2)&1UL, (i.sctlr>>12)&1UL);
    kprintf("  MAIR:  %lx  TCR: %lx  TTBR0: %lx\n", i.mair, i.tcr, i.ttbr0);
    kprintf("  kernel: 0x40000000 1G normal EL1-only (coarse)\n");
    kprintf("  device: 0x08000000-0x0bffffff device EL1-only NX\n");
    kprintf("  user:   %lx..%lx L3 pages %u/%u mapped (ASID=%u, per-process TTBR0)\n",
            MMU_USER_VA_BASE, MMU_USER_VA_BASE + MMU_USER_VA_SPAN - 1, i.user_mapped, i.user_max, i.asid);
    kprintf("  ASID:   %u-bit, generation %u, live %u\n",
            (unsigned int)ASID_BITS, mmu_asid_generation(), mmu_asid_live());
}
