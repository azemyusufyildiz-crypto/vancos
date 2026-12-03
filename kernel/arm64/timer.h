#ifndef VANCOS_ARM64_TIMER_H
#define VANCOS_ARM64_TIMER_H
void timer_init(unsigned int hz);
void timer_cpu_start(void);
void timer_handle_irq(void);
unsigned long timer_ticks(void);
void cmd_timer(void);
#endif
