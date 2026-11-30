#include "gic.h"
#include "timer.h"
#include "lib.h"
#include "uart.h"

void irq_handler(void)
{
    unsigned int iar = gic_ack();
    unsigned int id = iar & 0x3FF;
    if(id == 30) {
        timer_handle_irq();
        if((timer_ticks() % 100) == 0) uart_puts(".");
    } else if(id == 1023) {
        return;
    } else {
        kprintf("\n[irq] unexpected INTID %u\n", id);
    }
    gic_eoi(iar);
}
