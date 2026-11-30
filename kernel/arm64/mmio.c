#include "lib.h"

void cmd_mmio(void)
{
    kprintf("MMIO map (QEMU virt, key devices):\n");
    kprintf("  GICD:   0x08000000\n");
    kprintf("  GICC:   0x08010000\n");
    kprintf("  UART0:  0x09000000 (PL011)\n");
    kprintf("  RTC:    0x09010000 (PL031, not wired yet)\n");
    kprintf("  VIRTIO: 0x0a000000+ (not wired yet)\n");
}
