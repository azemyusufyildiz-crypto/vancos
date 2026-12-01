#include "smp.h"
#include "lib.h"
#include "gic.h"
#include "psci.h"

/* Limited SMP: PSCI CPU_ON + per-CPU idle stacks. The scheduler still runs
 * only on CPU0; secondary CPUs do not steal tasks yet. */

#define SMP_MAX 4
extern void secondary_entry(void);

static volatile unsigned int smp_online;

void smp_init(void) { smp_online = 1u; } /* CPU0 */

void secondary_main(void)
{
    unsigned long mpidr;
    __asm__ volatile("mrs %0, mpidr_el1" : "=r"(mpidr));
    unsigned int id = (unsigned int)(mpidr & 0xFFu);
    if(id < SMP_MAX) smp_online |= (1u << id);

    gic_secondary_init();

    /* Idle only. No local timer is started, so the global scheduler on CPU0
     * remains the sole owner of task state. */
    for(;;) __asm__ volatile("wfe");
}

int smp_start_secondary(unsigned int cpu)
{
    if(cpu == 0 || cpu >= SMP_MAX) return -1;
    if(smp_online & (1u << cpu)) return 0;

    long rc = psci_cpu_on(cpu, (unsigned long)secondary_entry, 0);
    if(rc != 0) return (int)rc;

    for(volatile int i=0; i<1000000; i++) {
        if(smp_online & (1u << cpu)) return 0;
    }
    return -2;
}

void cmd_smpstart(void)
{
    for(unsigned int c=1; c<SMP_MAX; c++) {
        int rc = smp_start_secondary(c);
        if(rc == 0) kprintf("smp: CPU%d online\n", c);
        else kprintf("smp: CPU%d start failed (%d)\n", c, rc);
    }
}

void cmd_smpinfo(void)
{
    unsigned int n = 0;
    for(unsigned int c=0;c<SMP_MAX;c++) if(smp_online & (1u<<c)) n++;
    kprintf("SMP online mask: %x (%u CPUs, max %d)\n", smp_online, n, SMP_MAX);
    kprintf("Scheduler: CPU0 only (secondary CPUs idle)\n");
}
