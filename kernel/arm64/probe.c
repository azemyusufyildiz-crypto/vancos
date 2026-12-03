#include "probe.h"

volatile int probe_active;
volatile int probe_faulted;
volatile unsigned long probe_resume;

static int probe_readable(unsigned long addr)
{
    volatile unsigned int v;
    probe_faulted = 0;
    probe_active = 1;
    probe_resume = (unsigned long)&&resume;
    __asm__ volatile("ldr %w0, [%1]" : "=r"(v) : "r"(addr) : "memory");
resume:
    __asm__ volatile("" ::: "memory");
    probe_active = 0;
    return !probe_faulted;
}

int probe_data_abort(trap_frame_t *tf)
{
    if(!probe_active) return 0;
    probe_faulted = 1;
    tf->elr = probe_resume;
    return 1;
}

/* Discover the end of a contiguous RAM region. Probe 1 MiB steps, then
 * refine to 4 KiB. A faulting access is resumed by probe_data_abort(). */
unsigned long probe_ram_end(unsigned long base, unsigned long max_end)
{
    const unsigned long MIB = 1024UL * 1024UL;
    if(base >= max_end) return 0;
    if(!probe_readable(base)) return 0;

    unsigned long good = base;
    for(unsigned long a = base + MIB; a < max_end; a += MIB) {
        if(!probe_readable(a)) break;
        good = a;
    }
    unsigned long limit = good + MIB;
    if(limit > max_end) limit = max_end;
    for(unsigned long a = good + 0x1000UL; a < limit; a += 0x1000UL) {
        if(!probe_readable(a)) return a;
        good = a;
    }
    return limit;
}
