#include "gic.h"
#include "timer.h"
#include "lib.h"
#include "uart.h"
#include "trap.h"
#include "sched.h"
#include "smp.h"
#include "virtio.h"

void irq_handler(trap_frame_t *tf)
{
    unsigned int iar = gic_ack();
    unsigned int id = iar & 0x3FF;

    if(id == 0) {
        smp_tlb_ipi_handle();
        gic_eoi(iar);
        return;
    } else if(id == 30) {
        timer_handle_irq();
        gic_eoi(iar);
        sched_tick();
        if(tf && sched_need_switch()) sched_schedule(tf);
        return;
    } else if(id >= 48 && id < 80) {
        virtio_irq(id);
    } else if(id == 1023) {
        return;
    }
    gic_eoi(iar);
}
