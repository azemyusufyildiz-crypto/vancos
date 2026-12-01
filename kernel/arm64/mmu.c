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
 *   L3 pages    : code RO+X, stack RW+NX, both AP=EL0/EL1 RW/RO accordingly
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

static unsigned long l0[512] __attribute__((aligned(4096)));
static unsigned long l1[512] __attribute__((aligned(4096)));
static unsigned long l2[512] __attribute__((aligned(4096)));
static unsigned long l3_user[512] __attribute__((aligned(4096)));
static unsigned int user_pages;

static inline void dsb_ish(void){ __asm__ volatile("dsb ish" ::: "memory"); }
static inline void isb(void){ __asm__ volatile("isb" ::: "memory"); }
static inline void flush_tlb(void){ __asm__ volatile("tlbi vmalle1" ::: "memory"); dsb_ish(); isb(); }

void mmu_init(void)
{
    kmemset(l0, 0, sizeof(l0));
    kmemset(l1, 0, sizeof(l1));
    kmemset(l2, 0, sizeof(l2));
    kmemset(l3_user, 0, sizeof(l3_user));
    user_pages = 0;

    l0[0] = (unsigned long)l1 | PTE_VALID | PTE_TABLE;

    /* L1[0] is a table: device MMIO + user region */
    l1[0] = (unsigned long)l2 | PTE_VALID | PTE_TABLE;

    /* Kernel RAM: 0x40000000-0x7fffffff, EL1 only, executable */
    l1[1] = 0x40000000UL | PTE_VALID | PTE_AF | PTE_SH_INNER |
            PTE_AP_RW_EL1 | PTE_ATTR(ATTR_NORMAL);

    /* Device MMIO: 0x08000000-0x0bffffff (64 x 2MB blocks), EL1 only, NX */
    for(unsigned int i = 64; i < 96; i++) {
        unsigned long pa = (unsigned long)i << 21;
        l2[i] = pa | PTE_VALID | PTE_AF | PTE_AP_RW_EL1 |
                PTE_ATTR(ATTR_DEVICE) | PTE_XN;
    }

    /* User L3 table at L2[128] (VA 0x10000000) */
    l2[USER_L2_IDX] = (unsigned long)l3_user | PTE_VALID | PTE_TABLE;

    unsigned long mair = (0x00UL << (8*ATTR_DEVICE)) | (0xFFUL << (8*ATTR_NORMAL));
    __asm__ volatile("msr mair_el1, %0" :: "r"(mair));

    unsigned long tcr = 16UL;          /* T0SZ=16 => 48-bit VA */
    tcr |= (0UL << 14);                /* TG0 4KB */
    tcr |= (1UL << 8);                 /* IRGN0 WBWA */
    tcr |= (1UL << 10);                /* ORGN0 WBWA */
    tcr |= (3UL << 12);                /* SH0 inner */
    tcr |= (2UL << 30);                /* IPS 40-bit PA */
    __asm__ volatile("msr tcr_el1, %0" :: "r"(tcr));

    __asm__ volatile("msr ttbr0_el1, %0" :: "r"((unsigned long)l0));
    isb();
    flush_tlb();

    unsigned long sctlr;
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
    sctlr |= (1UL<<0) | (1UL<<2) | (1UL<<12); /* M, C, I */
    __asm__ volatile("msr sctlr_el1, %0" :: "r"(sctlr));
    isb();
}

void mmu_map_user_page(unsigned long va, unsigned long pa, int writable, int executable)
{
    unsigned long idx = (va >> 12) & 511UL;
    unsigned long ap = writable ? PTE_AP_RW_ALL : PTE_AP_RO_ALL;
    unsigned long xn = executable ? 0UL : PTE_XN;
    l3_user[idx] = (pa & ~0xFFFUL) | PTE_VALID | PTE_PAGE | PTE_AF |
                   ap | PTE_SH_INNER | PTE_ATTR(ATTR_NORMAL) | xn;
    user_pages++;
    flush_tlb();
}

void cmd_mmu(void)
{
    unsigned long sctlr, mair, tcr, ttbr0;
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
    __asm__ volatile("mrs %0, mair_el1"  : "=r"(mair));
    __asm__ volatile("mrs %0, tcr_el1"   : "=r"(tcr));
    __asm__ volatile("mrs %0, ttbr0_el1" : "=r"(ttbr0));
    kprintf("MMU (EL1):\n");
    kprintf("  SCTLR: %lx (M=%lu C=%lu I=%lu)\n", sctlr, sctlr&1UL, (sctlr>>2)&1UL, (sctlr>>12)&1UL);
    kprintf("  MAIR:  %lx  TCR: %lx  TTBR0: %lx\n", mair, tcr, ttbr0);
    kprintf("  kernel: 0x40000000 1G normal EL1-only\n");
    kprintf("  device: 0x08000000-0x0bffffff device EL1-only\n");
    kprintf("  user:   0x10000000 L3 pages (%u mapped)\n", user_pages);
}
