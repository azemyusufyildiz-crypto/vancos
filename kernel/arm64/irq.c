#include "gic.h"
#include "timer.h"
#include "lib.h"
#include "uart.h"
#include "trap.h"
#include "sched.h"

void irq_handler(trap_frame_t *tf)
{
    unsigned int iar = gic_ack();
    unsigned int id = iar & 0x3FF;

    if(id == 30) {
        timer_handle_irq();
        sched_tick();
    } else if(id == 1023) {
        return;
    }
    gic_eoi(iar);
    if(id == 30 && tf && sched_need_switch()) sched_schedule(tf);
}
