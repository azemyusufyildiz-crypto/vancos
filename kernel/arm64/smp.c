#include "smp.h"
#include "lib.h"
#include "gic.h"
#include "psci.h"
#include "mmu.h"
#include "timer.h"
#include "sched.h"
#include "spinlock.h"

/* SMP bring-up: PSCI CPU_ON for CPU1..3, then each secondary enables its own
 * MMU/caches, GIC CPU interface and PPI30 timer and enters the scheduler's
 * per-CPU idle task. SGI 0 is the TLB maintenance IPI. */

extern void secondary_entry(void);
extern char __bss_start[];
extern char __bss_end[];

static volatile unsigned int smp_online;
static volatile unsigned int tlb_acks;
static volatile unsigned int shootdown_busy;

void smp_init(void) { smp_online = 1u; } /* CPU0 */
unsigned int smp_online_mask(void) { return smp_online; }

static unsigned int online_others(void)
{
    unsigned int n = 0;
    for(unsigned int c=1;c<SMP_MAX;c++) if(smp_online & (1u<<c)) n++;
    return n;
}

void smp_tlb_ipi_handle(void)
{
    __asm__ volatile("tlbi vmalle1\n\tdsb ish\n\tisb" ::: "memory");
    __sync_fetch_and_add(&tlb_acks, 1u);
}

/* Best-effort broadcast used by AS teardown in scheduler paths. */
void smp_tlb_shootdown_async(void)
{
    if(online_others() == 0) return;
    __asm__ volatile("dsb sy" ::: "memory");
    gic_send_sgi_broadcast(0);
}

/* Synchronous broadcast for diagnostics (e.g. the `tlbshoot` command). Must not
 * be called while holding a spinlock, because the other CPUs answer the SGI
 * from their IRQ handler and may briefly be spinning on a lock. */
int smp_tlb_shootdown_all(void)
{
    unsigned int others = online_others();
    if(others == 0) return 0;

    if(__sync_lock_test_and_set(&shootdown_busy, 1u)) {
        /* Another synchronous shootdown owns the ack counter; fall back to a
         * plain broadcast instead of corrupting its count. */
        gic_send_sgi_broadcast(0);
        return 0;
    }

    tlb_acks = 0;
    __asm__ volatile("dsb sy" ::: "memory");
    gic_send_sgi_broadcast(0);
    for(volatile unsigned int spins=0; spins<20000000u; spins++) {
        __asm__ volatile("dmb sy" ::: "memory");
        if(tlb_acks >= others) {
            int a = (int)tlb_acks;
            __sync_lock_release(&shootdown_busy);
            return a;
        }
    }
    __sync_lock_release(&shootdown_busy);
    return -1;
}

/* Clean CPU0's cached copies of kernel data/page tables before a secondary
 * starts with caches disabled. Strictly required on real hardware; harmless
 * under QEMU. */
static void clean_kernel_for_smp(void)
{
    for(unsigned long p=(unsigned long)__bss_start; p<(unsigned long)__bss_end; p+=64)
        __asm__ volatile("dc civac, %0" :: "r"(p) : "memory");
    mmu_sync_for_smp();
    __asm__ volatile("dsb sy\n\tisb" ::: "memory");
}

void secondary_main(void)
{
    unsigned int id = smp_cpu_id();
    if(id >= SMP_MAX) { for(;;) __asm__ volatile("wfe"); }

    local_irq_disable();
    mmu_cpu_init();          /* enables MMU + caches on this core */
    gic_secondary_init();    /* banked CPU interface + SGI0 */
    timer_cpu_start();       /* banked CNTP + PPI30 */

    __sync_synchronize();
    smp_online |= (1u << id);
    __sync_synchronize();

    sched_cpu_online(id);    /* enters this CPU's idle task, never returns */
    for(;;) __asm__ volatile("wfe");
}

int smp_start_secondary(unsigned int cpu)
{
    if(cpu == 0 || cpu >= SMP_MAX) return -1;
    if(smp_online & (1u << cpu)) return 0;

    clean_kernel_for_smp();
    long rc = psci_cpu_on(cpu, (unsigned long)secondary_entry, 0);
    if(rc != 0) return (int)rc;

    for(volatile int i=0; i<2000000; i++) {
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
    kprintf("Scheduler: %u CPU(s), per-CPU current task + idle task\n", n);
    kprintf("Tasks may run on any CPU; the shell is pinned to CPU0\n");
    kprintf("TLB shootdown: SGI 0 broadcast to online secondaries\n");
    sched_print_cpus();
}
