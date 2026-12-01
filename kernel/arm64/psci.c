#include "psci.h"
#include "lib.h"

#define PSCI_SYSTEM_OFF   0x84000008UL
#define PSCI_SYSTEM_RESET 0x84000009UL
#define PSCI_CPU_ON_AARCH64 0xC4000003UL

static unsigned long psci_hvc(unsigned long fid)
{
    register unsigned long x0 __asm__("x0") = fid;
    register unsigned long x1 __asm__("x1") = 0;
    register unsigned long x2 __asm__("x2") = 0;
    register unsigned long x3 __asm__("x3") = 0;
    __asm__ volatile("hvc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3) : "memory");
    return x0;
}

void psci_poweroff(void)
{
    kprintf("PSCI: system_off...\n");
    psci_hvc(PSCI_SYSTEM_OFF);
    kprintf("PSCI off failed, halting.\n");
    for(;;) __asm__ volatile("wfe");
}

void psci_reboot(void)
{
    kprintf("PSCI: system_reset...\n");
    psci_hvc(PSCI_SYSTEM_RESET);
    kprintf("PSCI reset failed, halting.\n");
    for(;;) __asm__ volatile("wfe");
}

long psci_cpu_on(unsigned long mpidr, unsigned long entry, unsigned long context)
{
    register unsigned long x0 __asm__("x0") = PSCI_CPU_ON_AARCH64;
    register unsigned long x1 __asm__("x1") = mpidr;
    register unsigned long x2 __asm__("x2") = entry;
    register unsigned long x3 __asm__("x3") = context;
    __asm__ volatile("hvc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3) : "memory");
    return (long)x0;
}

void cmd_poweroff(void) { psci_poweroff(); }
void cmd_reboot(void) { psci_reboot(); }
