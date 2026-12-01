#include "mmu.h"
#include "lib.h"

/*
 * Minimal AArch64 MMU identity map for QEMU virt.
 * VA == PA, 4KB granule, 48-bit VA (T0SZ=16).
 * L0[0] -> L1 table
 * L1 entries: 1GB blocks for 0x00000000 (device) and 0x40000000 (normal RAM)
 * Device MMIO: 0x00000000-0x3FFFFFFF as Device-nGnRnE
 * RAM:         0x40000000-0x7FFFFFFF as Normal WBWA
 */

#define PTE_VALID   (1UL<<0)
#define PTE_TABLE   (1UL<<1)  /* for L0-L2 table descriptor */
#define PTE_BLOCK   (0UL<<1)  /* for L1/L2 block */
#define PTE_PAGE    (1UL<<1)  /* for L3 */
#define PTE_AF      (1UL<<10)
#define PTE_SH_INNER (3UL<<8)
#define PTE_AP_RW_EL1 (0UL<<6)
#define PTE_ATTRIDX(n) ((unsigned long)(n)<<2)

#define ATTR_DEVICE 0UL
#define ATTR_NORMAL 1UL

static unsigned long l0[512] __attribute__((aligned(4096)));
static unsigned long l1[512] __attribute__((aligned(4096)));

static inline void dsb_ish(void){ __asm__ volatile("dsb ish" ::: "memory"); }
static inline void isb(void){ __asm__ volatile("isb" ::: "memory"); }

void mmu_init(void)
{
    kmemset(l0, 0, sizeof(l0));
    kmemset(l1, 0, sizeof(l1));

    /* L0[0] points to L1 */
    l0[0] = ((unsigned long)l1) | PTE_VALID | PTE_TABLE;

    /* L1[0]: 0x00000000, 1GB device block (covers MMIO including GIC/UART/virtio) */
    l1[0] = (0x00000000UL) | PTE_VALID | PTE_AF | PTE_SH_INNER | PTE_AP_RW_EL1 | PTE_ATTRIDX(ATTR_DEVICE);

    /* L1[1]: 0x40000000, 1GB normal memory block (QEMU virt RAM) */
    l1[1] = (0x40000000UL) | PTE_VALID | PTE_AF | PTE_SH_INNER | PTE_AP_RW_EL1 | PTE_ATTRIDX(ATTR_NORMAL);

    /* MAIR: idx0 = Device-nGnRnE (0x00), idx1 = Normal WBWA (0xFF) */
    unsigned long mair = (0x00UL << (8*ATTR_DEVICE)) | (0xFFUL << (8*ATTR_NORMAL));
    __asm__ volatile("msr mair_el1, %0" :: "r"(mair));

    /* TCR: T0SZ=16 (48-bit VA), 4KB granule, inner shareable, WBWA cacheable */
    unsigned long tcr = 16UL;          /* T0SZ */
    tcr |= (0UL << 14);                /* TG0 = 4KB */
    tcr |= (1UL << 8);                 /* IRGN0 = WBWA */
    tcr |= (1UL << 10);                /* ORGN0 = WBWA */
    tcr |= (3UL << 12);                /* SH0 = inner shareable */
    tcr |= (2UL << 30);                /* IPS = 40-bit PA (sufficient for QEMU) */
    __asm__ volatile("msr tcr_el1, %0" :: "r"(tcr));

    __asm__ volatile("msr ttbr0_el1, %0" :: "r"((unsigned long)l0));
    isb();

    /* Invalidate TLB */
    __asm__ volatile("tlbi vmalle1");
    dsb_ish();
    isb();

    unsigned long sctlr;
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
    sctlr |= (1UL<<0);  /* M */
    sctlr |= (1UL<<2);  /* C */
    sctlr |= (1UL<<12); /* I */
    __asm__ volatile("msr sctlr_el1, %0" :: "r"(sctlr));
    isb();
}

void cmd_mmu(void)
{
    unsigned long sctlr, mair, tcr, ttbr0, ttbr1;
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
    __asm__ volatile("mrs %0, mair_el1"  : "=r"(mair));
    __asm__ volatile("mrs %0, tcr_el1"   : "=r"(tcr));
    __asm__ volatile("mrs %0, ttbr0_el1" : "=r"(ttbr0));
    __asm__ volatile("mrs %0, ttbr1_el1" : "=r"(ttbr1));
    kprintf("MMU (EL1):\n");
    kprintf("  SCTLR:  %lx\n", sctlr);
    kprintf("  M bit:  %lu\n", sctlr & 1UL);
    kprintf("  C bit:  %lu\n", (sctlr >> 2) & 1UL);
    kprintf("  I bit:  %lu\n", (sctlr >> 12) & 1UL);
    kprintf("  MAIR:   %lx\n", mair);
    kprintf("  TCR:    %lx\n", tcr);
    kprintf("  TTBR0:  %lx\n", ttbr0);
    kprintf("  TTBR1:  %lx\n", ttbr1);
    kprintf("  map: 0x00000000 1G device, 0x40000000 1G normal (identity)\n");
}
