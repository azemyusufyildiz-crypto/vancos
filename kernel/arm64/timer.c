#include "timer.h"
#include "gic.h"
#include "lib.h"

static volatile unsigned long g_ticks;
static unsigned int g_hz;
static unsigned long g_interval;

static inline void write_cntp_tval(unsigned long v){ __asm__ volatile("msr cntp_tval_el0, %0" :: "r"(v)); }
static inline void write_cntp_ctl(unsigned long v){ __asm__ volatile("msr cntp_ctl_el0, %0" :: "r"(v)); }
static inline unsigned long read_cntfrq(void){ unsigned long v; __asm__ volatile("mrs %0, cntfrq_el0":"=r"(v)); return v; }

void timer_init(unsigned int hz)
{
    unsigned long frq = read_cntfrq();
    if(hz==0) hz=100;
    g_hz = hz;
    g_interval = frq / hz;
    if(g_interval==0) g_interval=1;
    g_ticks=0;
    gic_enable_int(30); /* physical timer PPI, INTID 30 on QEMU virt/GICv2 usually 30? We'll also enable 30 */
    gic_enable_int(30);
    write_cntp_tval(g_interval);
    write_cntp_ctl(1); /* ENABLE, unmask */
}

void timer_handle_irq(void)
{
    g_ticks++;
    write_cntp_tval(g_interval);
}

unsigned long timer_ticks(void){ return g_ticks; }

void cmd_timer(void)
{
    unsigned long ctl,tval,frq;
    __asm__ volatile("mrs %0, cntp_ctl_el0":"=r"(ctl));
    __asm__ volatile("mrs %0, cntp_tval_el0":"=r"(tval));
    __asm__ volatile("mrs %0, cntfrq_el0":"=r"(frq));
    kprintf("timer:\n");
    kprintf("  hz:      %u\n", g_hz);
    kprintf("  ticks:   %lu\n", g_ticks);
    kprintf("  frq:     %lu\n", frq);
    kprintf("  ctl:     %lx\n", ctl);
    kprintf("  tval:    %lx\n", tval);
}
