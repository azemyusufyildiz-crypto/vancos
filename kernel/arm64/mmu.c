#include "mmu.h"
#include "lib.h"

/*
 * AArch64 MMU map for QEMU virt (VA == PA for kernel):
 *   L0[0] -> L1
 *   L1[0] -> L2 (device MMIO + user pages)
 *   L1[1] -> 1GB normal RAM block at 0x40000000 (kernel image/heap/stack)
 *
 *   L2[64..95]  : 2MB device-nGnRnE blocks (GIC/UART/RTC/virtio MMIO)
 *   L2[128]     -> L3 user page table for VA 0x10000000..0x101fffff
 *
 * Stage 01 limitation: single shared L3 user window, no per-process TTBR0/ASID.
 * APIs are hardened (validation, W^X, unmap, stats) to prepare isolation work.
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

#define USER_L1_IDX 0UL
#define USER_L2_IDX 128UL
#define USER_VA_BASE 0x10000000UL
#define USER_VA_SPAN 0x00200000UL
#define USER_PAGES   (USER_VA_SPAN / MMU_PAGE_SIZE)

static unsigned long l0[512] __attribute__((aligned(4096)));
static unsigned long l1[512] __attribute__((aligned(4096)));
static unsigned long l2[512] __attribute__((aligned(4096)));
static unsigned long l3_user[512] __attribute__((aligned(4096)));
static unsigned int user_pages;

static inline void dsb_ish(void){ __asm__ volatile("dsb ish" ::: "memory"); }
static inline void isb(void){ __asm__ volatile("isb" ::: "memory"); }
static inline void flush_tlb(void){ __asm__ volatile("tlbi vmalle1" ::: "memory"); dsb_ish(); isb(); }
static inline void flush_tlb_page(unsigned long va){ __asm__ volatile("tlbi vaae1is, %0" :: "r"(va>>12) : "memory"); dsb_ish(); isb(); }

static int user_va_idx(unsigned long va, unsigned long *idx_out)
{
    if(va < USER_VA_BASE || va >= USER_VA_BASE + USER_VA_SPAN) return -1;
    if(va & (MMU_PAGE_SIZE - 1)) return -1;
    *idx_out = (va - USER_VA_BASE) / MMU_PAGE_SIZE;
    if(*idx_out >= 512) return -1;
    return 0;
}

void mmu_init(void)
{
    kmemset(l0, 0, sizeof(l0));
    kmemset(l1, 0, sizeof(l1));
    kmemset(l2, 0, sizeof(l2));
    kmemset(l3_user, 0, sizeof(l3_user));
    user_pages = 0;

    l0[0] = (unsigned long)l1 | PTE_VALID | PTE_TABLE;
    l1[0] = (unsigned long)l2 | PTE_VALID | PTE_TABLE;
    /* Kernel RAM: 0x40000000-0x7fffffff, EL1 only, executable (stage01 limitation: coarse 1GB block). */
    l1[1] = 0x40000000UL | PTE_VALID | PTE_AF | PTE_SH_INNER |
            PTE_AP_RW_EL1 | PTE_ATTR(ATTR_NORMAL);

    for(unsigned int i = 64; i < 96; i++) {
        unsigned long pa = (unsigned long)i << 21;
        l2[i] = pa | PTE_VALID | PTE_AF | PTE_AP_RW_EL1 |
                PTE_ATTR(ATTR_DEVICE) | PTE_XN;
    }
    l2[USER_L2_IDX] = (unsigned long)l3_user | PTE_VALID | PTE_TABLE;

    unsigned long mair = (0x00UL << (8*ATTR_DEVICE)) | (0xFFUL << (8*ATTR_NORMAL));
    __asm__ volatile("msr mair_el1, %0" :: "r"(mair));
    unsigned long tcr = 16UL;
    tcr |= (0UL << 14); tcr |= (1UL << 8); tcr |= (1UL << 10); tcr |= (3UL << 12); tcr |= (2UL << 30);
    __asm__ volatile("msr tcr_el1, %0" :: "r"(tcr));
    __asm__ volatile("msr ttbr0_el1, %0" :: "r"((unsigned long)l0));
    isb();
    flush_tlb();
    unsigned long sctlr;
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
    sctlr |= (1UL<<0) | (1UL<<2) | (1UL<<12);
    __asm__ volatile("msr sctlr_el1, %0" :: "r"(sctlr));
    isb();
}

int mmu_map_user_page(unsigned long va, unsigned long pa, int writable, int executable)
{
    unsigned long idx;
    if(user_va_idx(va, &idx) != 0) return -1;
    if(pa & (MMU_PAGE_SIZE - 1)) return -2;
    if(writable && executable) return -3; /* W^X */
    unsigned long ap = writable ? PTE_AP_RW_ALL : PTE_AP_RO_ALL;
    unsigned long xn = executable ? 0UL : PTE_XN;
    if(!(l3_user[idx] & PTE_VALID)) user_pages++;
    l3_user[idx] = (pa & ~0xFFFUL) | PTE_VALID | PTE_PAGE | PTE_AF |
                   ap | PTE_SH_INNER | PTE_ATTR(ATTR_NORMAL) | xn;
    flush_tlb_page(va);
    return 0;
}

int mmu_unmap_user_page(unsigned long va)
{
    unsigned long idx;
    if(user_va_idx(va, &idx) != 0) return -1;
    if(!(l3_user[idx] & PTE_VALID)) return -2;
    l3_user[idx] = 0;
    if(user_pages) user_pages--;
    flush_tlb_page(va);
    return 0;
}

int mmu_user_page_present(unsigned long va)
{
    unsigned long idx;
    unsigned long page = va & ~(MMU_PAGE_SIZE - 1);
    if(user_va_idx(page, &idx) != 0) return 0;
    return (l3_user[idx] & PTE_VALID) ? 1 : 0;
}

int mmu_user_addr_valid(unsigned long va, unsigned long len, int write)
{
    if(len == 0) return 1;
    unsigned long end;
    if(__builtin_add_overflow(va, len, &end)) return 0;
    unsigned long start = va & ~(MMU_PAGE_SIZE - 1);
    unsigned long last = (end - 1) & ~(MMU_PAGE_SIZE - 1);
    for(unsigned long p = start; ; p += MMU_PAGE_SIZE) {
        unsigned long idx;
        if(user_va_idx(p, &idx) != 0) return 0;
        unsigned long pte = l3_user[idx];
        if(!(pte & PTE_VALID)) return 0;
        if(write) {
            unsigned long ap = pte & (3UL << 6);
            if(ap != PTE_AP_RW_ALL) return 0;
        }
        if(p == last) break;
    }
    return 1;
}

void mmu_get_info(mmu_info_t *out)
{
    if(!out) return;
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(out->sctlr));
    __asm__ volatile("mrs %0, mair_el1"  : "=r"(out->mair));
    __asm__ volatile("mrs %0, tcr_el1"   : "=r"(out->tcr));
    __asm__ volatile("mrs %0, ttbr0_el1" : "=r"(out->ttbr0));
    out->user_mapped = user_pages;
    out->user_max = 512;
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
    kprintf("  user:   %lx..%lx L3 pages %u/%u mapped (shared window, stage01 limitation)\n",
            USER_VA_BASE, USER_VA_BASE + USER_VA_SPAN - 1, i.user_mapped, i.user_max);
}
