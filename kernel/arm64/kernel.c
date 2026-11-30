#include "uart.h"
#include "lib.h"
#include "gic.h"
#include "timer.h"

void shell_run(void);

static inline void enable_irqs(void) { __asm__ volatile("msr daifclr, #2" ::: "memory"); }

void kernel_main(void)
{
    uart_init();
    kprintf("\nVancOs ARM64 kernel 0.2-arm64-dev\n");
    kprintf("PL011 UART @ 0x09000000\n");
    kprintf("Init: GICv2...\n");
    gic_init();
    kprintf("Init: timer (100Hz)...\n");
    timer_init(100);
    kprintf("Init: enable IRQs...\n");
    enable_irqs();
    kprintf("Ready. Type 'help'.\n\n");
    shell_run();
}
