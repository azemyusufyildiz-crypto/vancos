#include "virtio_rng.h"
#include "virtio.h"
#include "lib.h"
#include "uart.h"

/* Virtio RNG using a real split virtqueue (no longer probe-only). */

static virtio_dev_t rng_dev;
static virtqueue_t rng_vq;
static int rng_ready;

int virtio_rng_init(void)
{
    rng_ready = 0;
    if(virtio_find(VIRTIO_ID_RNG, &rng_dev) != 0) {
        kprintf("virtio-rng: no device\n");
        return -1;
    }
    virtio_dump(&rng_dev);
    if(virtio_dev_init(&rng_dev, 1) != 0) return -2;
    if(virtio_queue_setup(&rng_dev, 0, &rng_vq) != 0) return -3;
    virtio_dev_drv_ok(&rng_dev);
    rng_ready = 1;
    kprintf("virtio-rng: ready (mmio v%u)\n", rng_dev.version);
    return 0;
}

int virtio_rng_read(void *buf, unsigned int len)
{
    if(!rng_ready || !buf || len == 0) return -1;
    unsigned long addr = (unsigned long)buf;
    unsigned int l = len;
    unsigned short flags = VQ_DESC_F_WRITE;
    unsigned int used_len = 0;

    for(int attempt=0; attempt<2; attempt++) {
        if(vq_add(&rng_vq, &addr, &l, &flags, 1, (unsigned int*)0) < 0) return -2;
        vq_notify(&rng_vq, 0);
        int w = vq_wait(&rng_vq, &used_len);
        if(w == 0) return (int)(used_len < len ? used_len : len);
        if(w != -2) return -3;
        if(virtio_queue_recover(&rng_vq) != 0) return -4;
    }
    return -3;
}

int virtio_rng_recover(void)
{
    if(!rng_ready) return -1;
    return virtio_queue_recover(&rng_vq);
}

void cmd_rng(void)
{
    if(!rng_ready) { kprintf("rng: no virtio-rng driver\n"); return; }
    unsigned char buf[32] __attribute__((aligned(16)));
    int n = virtio_rng_read(buf, sizeof(buf));
    if(n < 0) { kprintf("rng: read failed %d\n", n); return; }
    static const char hx[] = "0123456789abcdef";
    kprintf("virtio-rng %u bytes:", (unsigned int)n);
    for(int i=0;i<n;i++) {
        if(i%16==0) kprintf("\n  ");
        uart_putc(hx[(buf[i]>>4)&0xF]); uart_putc(hx[buf[i]&0xF]); uart_putc(' ');
    }
    kprintf("\n");
}
