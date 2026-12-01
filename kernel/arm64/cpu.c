#include "cpu.h"
#include "lib.h"
#include "timer.h"

void cmd_cpuinfo(void)
{
    unsigned long midr, mpidr, id_aa64pfr0, id_aa64mmfr0, currentel;
    __asm__ volatile("mrs %0, midr_el1" : "=r"(midr));
    __asm__ volatile("mrs %0, mpidr_el1" : "=r"(mpidr));
    __asm__ volatile("mrs %0, id_aa64pfr0_el1" : "=r"(id_aa64pfr0));
    __asm__ volatile("mrs %0, id_aa64mmfr0_el1" : "=r"(id_aa64mmfr0));
    __asm__ volatile("mrs %0, CurrentEL" : "=r"(currentel));

    kprintf("CPU:\n");
    kprintf("  arch:      aarch64\n");
    kprintf("  CurrentEL: %lx (EL%lu)\n", currentel, (currentel >> 2) & 3);
    kprintf("  MIDR:      %lx\n", midr);
    kprintf("  MPIDR:     %lx\n", mpidr);
    kprintf("  AA64PFR0:  %lx\n", id_aa64pfr0);
    kprintf("  AA64MMFR0: %lx\n", id_aa64mmfr0);
}

void cmd_uptime(void)
{
    unsigned long ticks = timer_ticks();
    unsigned long frq;
    __asm__ volatile("mrs %0, cntfrq_el0":"=r"(frq));
    /* timer_ticks are 100Hz by our init */
    unsigned long sec = ticks / 100;
    unsigned long cs = ticks % 100;
    kprintf("uptime: %lu.%02lu s (%lu ticks @100Hz, cntfrq=%lu)\n", sec, cs, ticks, frq);
}
