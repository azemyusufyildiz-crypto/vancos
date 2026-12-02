#include "gic.h"
#include "uart.h"

#define GICD_BASE 0x08000000UL
#define GICC_BASE 0x08010000UL
#define GICD_CTLR       (*(volatile uint32_t*)(GICD_BASE+0x000))
#define GICD_ISENABLER0 (*(volatile uint32_t*)(GICD_BASE+0x100))
#define GICD_IPRIORITY  ((volatile uint32_t*)(GICD_BASE+0x400))
#define GICD_ITARGETSR  ((volatile uint32_t*)(GICD_BASE+0x800))
#define GICC_CTLR       (*(volatile uint32_t*)(GICC_BASE+0x000))
#define GICC_PMR        (*(volatile uint32_t*)(GICC_BASE+0x004))
#define GICC_IAR        (*(volatile uint32_t*)(GICC_BASE+0x00C))
#define GICC_EOIR       (*(volatile uint32_t*)(GICC_BASE+0x010))

void gic_init(void)
{
    GICD_CTLR = 0;
    GICC_CTLR = 0;
    for(int i=0;i<32;i++){ GICD_IPRIORITY[i]=0xA0A0A0A0u; GICD_ITARGETSR[i]=0x01010101u; }
    GICD_CTLR = 1;
    GICC_PMR = 0xFF;
    GICC_CTLR = 1; /* EOImode=0: EOIR drops+deactivates */
}

/* GICC is banked per CPU; secondary CPUs must enable their own interface. */
void gic_secondary_init(void)
{
    GICC_PMR = 0xFF;
    GICC_CTLR = 1;
}

void gic_enable_int(unsigned int id)
{
    GICD_ISENABLER0 = 1u << (id & 31);
}

unsigned int gic_ack(void) { return GICC_IAR; }
void gic_eoi(unsigned int iar) { GICC_EOIR = iar; }

void cmd_irq(void)
{
    kprintf("GICv2:\n");
    kprintf("  GICD_CTLR: %x\n", GICD_CTLR);
    kprintf("  GICC_CTLR: %x\n", GICC_CTLR);
    kprintf("  GICC_PMR:  %x\n", GICC_PMR);
}
