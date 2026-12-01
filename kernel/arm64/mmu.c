#include "mmu.h"
#include "lib.h"

/* Minimal MMU status; full page tables are next step. */
void mmu_init(void)
{
    /* Intentionally not enabling MMU yet: needs page tables and memory map. */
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
    kprintf("  note: MMU enable/page tables TODO\n");
}
