#include "timer.h"
#include "gic.h"
#include "lib.h"
#include "smp.h"

/* Per-CPU physical timer (CNTP). The wall clock used by sleep/timeouts comes
 * from the system counter (CNTPCT). That counter is shared by every CPU, so
 * timer_ticks() stays a single 100 Hz time base regardless of how many cores
 * have their PPI30 enabled. */

static unsigned int g_hz;
static unsigned long g_interval;
static unsigned long g_irq_count[SMP_MAX];

static inline void write_cntp_tval(unsigned long v){ __asm__ volatile("msr cntp_tval_el0, %0" :: "r"(v)); }
static inline void write_cntp_ctl(unsigned long v){ __asm__ volatile("msr cntp_ctl_el0, %0" :: "r"(v)); }
static inline unsigned long read_cntfrq(void){ unsigned long v; __asm__ volatile("mrs %0, cntfrq_el0":"=r"(v)); return v; }
static inline unsigned long read_cntpct(void){ unsigned long v; __asm__ volatile("mrs %0, cntpct_el0":"=r"(v)); return v; }

void timer_init(unsigned int hz)
{
    unsigned long frq = read_cntfrq();
    if(hz==0) hz=100;
    g_hz = hz;
    g_interval = frq / hz;
    if(g_interval==0) g_interval=1;
    for(unsigned int i=0;i<SMP_MAX;i++) g_irq_count[i]=0;

    /* Program timer, clear condition, then enable PPI30 in GIC.
     * Handler must reload tval before EOI to deassert level-sensitive PPI. */
    write_cntp_ctl(0); /* disable while configuring */
    write_cntp_tval(g_interval);
    write_cntp_ctl(1); /* ENABLE, IMASK clear */
    gic_enable_int(30);
}

/* Start the local PPI30 timer on a secondary CPU. The GIC CPU interface has
 * already been initialised for this core. */
void timer_cpu_start(void)
{
    if(g_interval == 0) {
        unsigned long frq = read_cntfrq();
        g_interval = frq / (g_hz ? g_hz : 100);
        if(g_interval == 0) g_interval = 1;
    }
    write_cntp_ctl(0);
    write_cntp_tval(g_interval);
    write_cntp_ctl(1);
    gic_enable_int(30);
}

void timer_handle_irq(void)
{
    unsigned int cpu = smp_cpu_id();
    if(cpu < SMP_MAX) g_irq_count[cpu]++;
    write_cntp_tval(g_interval);
}

unsigned long timer_ticks(void)
{
    unsigned long frq = read_cntfrq();
    unsigned long div = (g_hz ? (frq / g_hz) : (frq / 100UL));
    if(div == 0) div = 1;
    return read_cntpct() / div;
}

void cmd_timer(void)
{
    unsigned long ctl,tval,frq,ct;
    __asm__ volatile("mrs %0, cntp_ctl_el0":"=r"(ctl));
    __asm__ volatile("mrs %0, cntp_tval_el0":"=r"(tval));
    __asm__ volatile("mrs %0, cntfrq_el0":"=r"(frq));
    __asm__ volatile("mrs %0, cntpct_el0":"=r"(ct));
    kprintf("timer:\n");
    kprintf("  hz:      %u\n", g_hz);
    kprintf("  ticks:   %lu\n", timer_ticks());
    kprintf("  frq:     %lu\n", frq);
    kprintf("  cntpct:  %lu\n", ct);
    kprintf("  ctl:     %lx\n", ctl);
    kprintf("  tval:    %lx\n", tval);
    unsigned long total=0;
    for(unsigned int i=0;i<SMP_MAX;i++) total += g_irq_count[i];
    kprintf("  irq cpu0-3: %lu %lu %lu %lu (total %lu)\n",
            g_irq_count[0], g_irq_count[1], g_irq_count[2], g_irq_count[3], total);
}
