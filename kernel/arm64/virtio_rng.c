#include "virtio_rng.h"
#include "lib.h"

/* Minimal RNG: only probe + MMIO regs; full virtqueue not implemented yet. */
#define VIRTIO_MMIO_BASE   0x0a000000UL
#define VIRTIO_MMIO_STRIDE 0x200
#define VIRTIO_SLOTS 32

static unsigned long rng_base;

int virtio_rng_init(void)
{
    rng_base=0;
    for(int i=0;i<VIRTIO_SLOTS;i++){
        unsigned long b = VIRTIO_MMIO_BASE + (unsigned long)i*VIRTIO_MMIO_STRIDE;
        volatile unsigned int *r=(volatile unsigned int*)b;
        if(r[0]!=0x74726976) continue;
        if(r[2]==4){ rng_base=b; kprintf("virtio-rng: found @ %lx ver=%u\n", b, r[1]); return 0; }
    }
    kprintf("virtio-rng: no device\n");
    return -1;
}

void cmd_rng(void)
{
    if(!rng_base){ kprintf("rng: no virtio-rng device (run virtio to scan)\n"); return; }
    volatile unsigned int *r=(volatile unsigned int*)rng_base;
    kprintf("virtio-rng @ %lx magic=%x ver=%u dev=%u vendor=%x\n", rng_base, r[0], r[1], r[2], r[3]);
    kprintf("rng: virtqueue driver not implemented yet (probe only)\n");
}
