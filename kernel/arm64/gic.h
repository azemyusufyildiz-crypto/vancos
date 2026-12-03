#ifndef VANCOS_ARM64_GIC_H
#define VANCOS_ARM64_GIC_H
#include "lib.h"
void gic_init(void);
void gic_enable_int(unsigned int id);
void gic_send_sgi_broadcast(unsigned int id);
void gic_secondary_init(void);
unsigned int gic_ack(void);
void gic_eoi(unsigned int iar);
void cmd_irq(void);
#endif
