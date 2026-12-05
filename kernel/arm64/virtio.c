#include "virtio.h"
#include "kheap.h"
#include "gic.h"
#include "timer.h"
#include "pmm.h"

/* Shared virtio-mmio transport for legacy v1 and modern v2 devices.
 * Only zero-feature negotiation and simple split virtqueues are used. */

enum {
    REG_MAGIC       = 0x000,
    REG_VERSION     = 0x004,
    REG_DEVICE      = 0x008,
    REG_VENDOR      = 0x00c,
    REG_FEATURES    = 0x010,
    REG_FEAT_SEL    = 0x014,
    REG_DRIVER_FEAT = 0x020,
    REG_DRV_FEAT_SEL= 0x024,
    REG_GUEST_PAGE  = 0x028,
    REG_QUEUE_ALIGN = 0x03c,
    REG_QUEUE_PFN   = 0x040,
    REG_QUEUE_READY = 0x044,
    REG_QUEUE_NOTIFY= 0x050,
    REG_DESC_LOW    = 0x080,
    REG_DESC_HIGH   = 0x084,
    REG_DRIVER_LOW  = 0x090,
    REG_DRIVER_HIGH = 0x094,
    REG_DEVICE_LOW  = 0x0a0,
    REG_DEVICE_HIGH = 0x0a4,
    REG_CONFIG      = 0x100,
    REG_INT_STATUS  = 0x060,
    REG_INT_ACK     = 0x064
};

#define VIRTIO_IRQ_BASE 16u /* DT SPI number for MMIO slot 0 */
#define VIRTIO_GIC_BASE 32u /* GIC INTID = 32 + SPI */
static virtio_dev_t *irq_devs[VIRTIO_SLOTS];
static volatile unsigned long irq_total;

/* Register offsets are shared between legacy (v1) and modern (v2) MMIO;
 * only queue setup differs. */
static inline unsigned int status_reg(const virtio_dev_t *d)
    { (void)d; return 0x070; }
static inline unsigned int qsel_reg(const virtio_dev_t *d)
    { (void)d; return 0x030; }
static inline unsigned int qnummax_reg(const virtio_dev_t *d)
    { (void)d; return 0x034; }
static inline unsigned int qnum_reg(const virtio_dev_t *d)
    { (void)d; return 0x038; }

static inline void dmb(void) { __asm__ volatile("dmb sy" ::: "memory"); }

unsigned int virtio_read(const virtio_dev_t *dev, unsigned int off)
{
    return *(volatile unsigned int*)(dev->base + off);
}

void virtio_write(const virtio_dev_t *dev, unsigned int off, unsigned int val)
{
    *(volatile unsigned int*)(dev->base + off) = val;
    dmb();
}

unsigned int virtio_config_u32(const virtio_dev_t *dev, unsigned int off)
{
    return virtio_read(dev, REG_CONFIG + off);
}

int virtio_find(unsigned int device_id, virtio_dev_t *out)
{
    for(int i=0;i<VIRTIO_SLOTS;i++) {
        unsigned long b = VIRTIO_MMIO_BASE + (unsigned long)i * VIRTIO_MMIO_STRIDE;
        volatile unsigned int *r = (volatile unsigned int*)b;
        if(r[REG_MAGIC/4] != 0x74726976u) continue;
        unsigned int ver = r[REG_VERSION/4];
        if(ver != 1 && ver != 2) continue;
        if(r[REG_DEVICE/4] != device_id) continue;
        out->base = b;
        out->version = ver;
        out->device = device_id;
        out->slot = (unsigned int)i;
        out->irq = VIRTIO_GIC_BASE + VIRTIO_IRQ_BASE + (unsigned int)i;
        irq_devs[i] = out;
        return 0;
    }
    return -1;
}

void virtio_dump(const virtio_dev_t *dev)
{
    virtio_write(dev, REG_FEAT_SEL, 0);
    unsigned int flo = virtio_read(dev, REG_FEATURES);
    virtio_write(dev, REG_FEAT_SEL, 1);
    unsigned int fhi = virtio_read(dev, REG_FEATURES);
    kprintf("virtio @ %lx: ver=%u dev=%u vendor=%x features=%x:%x\n",
            dev->base, dev->version, dev->device,
            virtio_read(dev, REG_VENDOR), fhi, flo);
}

int virtio_dev_init(virtio_dev_t *dev, unsigned int queue_count)
{
    (void)queue_count;
    virtio_write(dev, status_reg(dev), 0);
    virtio_write(dev, REG_INT_ACK, 0xFFFFFFFFu);
    virtio_write(dev, status_reg(dev), VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER);

    /* Read the device feature words. Modern (v2) devices require
     * VIRTIO_F_VERSION_1 (bit 32, i.e. bit 0 of feature word 1); the driver
     * must accept it or the transport is not compliant. We accept only that
     * bit and leave optional device features off. */
    virtio_write(dev, REG_FEAT_SEL, 0);
    unsigned int feat_lo = virtio_read(dev, REG_FEATURES);
    virtio_write(dev, REG_FEAT_SEL, 1);
    unsigned int feat_hi = virtio_read(dev, REG_FEATURES);
    (void)feat_lo;

    if(dev->version == 2) {
        if(!(feat_hi & (1u << (VIRTIO_F_VERSION_1 - 32u)))) return -2;
        virtio_write(dev, REG_DRV_FEAT_SEL, 0);
        virtio_write(dev, REG_DRIVER_FEAT, 0);
        virtio_write(dev, REG_DRV_FEAT_SEL, 1);
        virtio_write(dev, REG_DRIVER_FEAT, 1u << (VIRTIO_F_VERSION_1 - 32u));
    } else {
        /* Legacy v1: no feature bits are required for our simple devices. */
        virtio_write(dev, REG_DRIVER_FEAT, 0);
    }

    virtio_write(dev, status_reg(dev),
                 VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER | VIRTIO_STATUS_FEAT_OK);
    if(!(virtio_read(dev, status_reg(dev)) & VIRTIO_STATUS_FEAT_OK)) return -1;
    return 0;
}

void virtio_irq(unsigned int id)
{
    if(id < VIRTIO_GIC_BASE + VIRTIO_IRQ_BASE) return;
    unsigned int slot = id - (VIRTIO_GIC_BASE + VIRTIO_IRQ_BASE);
    if(slot >= VIRTIO_SLOTS || !irq_devs[slot]) return;
    virtio_dev_t *dev = irq_devs[slot];
    unsigned int st = virtio_read(dev, REG_INT_STATUS);
    if(st) virtio_write(dev, REG_INT_ACK, st);
    irq_total++;
}

unsigned long virtio_irq_count(void) { return irq_total; }

void virtio_dev_drv_ok(virtio_dev_t *dev)
{
    virtio_write(dev, status_reg(dev),
                 VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER |
                 VIRTIO_STATUS_FEAT_OK | VIRTIO_STATUS_DRIVER_OK);
    gic_enable_int(dev->irq);
}

static int virtio_queue_program(virtio_dev_t *dev, unsigned int queue,
                                virtqueue_t *vq, unsigned long p)
{
    virtio_write(dev, qsel_reg(dev), queue);
    unsigned int qmax = virtio_read(dev, qnummax_reg(dev));
    if(qmax < VQ_SIZE) return -2;

    vq->dev = *dev;
    vq->queue = queue;
    vq->desc = (volatile vq_desc_t*)p;
    vq->avail = (volatile vq_avail_t*)(p + 16UL * VQ_SIZE);
    vq->used = (volatile vq_used_t*)(p + 4096UL);
    vq->next_free = 0;
    vq->last_used = 0;
    vq->ring = p;

    if(dev->version == 1) {
        /* Legacy virtio-mmio: guest page size, then QueuePFN. */
        virtio_write(dev, REG_GUEST_PAGE, 4096);
        virtio_write(dev, qnum_reg(dev), VQ_SIZE);
        virtio_write(dev, REG_QUEUE_ALIGN, 4096);
        virtio_write(dev, REG_QUEUE_PFN, (unsigned int)(p >> 12));
        return 0;
    }

    virtio_write(dev, REG_DESC_LOW, (unsigned int)(p & 0xFFFFFFFFu));
    virtio_write(dev, REG_DESC_HIGH, (unsigned int)(p >> 32));
    virtio_write(dev, REG_DRIVER_LOW,
                 (unsigned int)((p + 16UL * VQ_SIZE) & 0xFFFFFFFFu));
    virtio_write(dev, REG_DRIVER_HIGH,
                 (unsigned int)((p + 16UL * VQ_SIZE) >> 32));
    virtio_write(dev, REG_DEVICE_LOW,
                 (unsigned int)((p + 4096UL) & 0xFFFFFFFFu));
    virtio_write(dev, REG_DEVICE_HIGH,
                 (unsigned int)((p + 4096UL) >> 32));
    virtio_write(dev, qnum_reg(dev), VQ_SIZE);
    virtio_write(dev, REG_QUEUE_READY, 1);
    if(!virtio_read(dev, REG_QUEUE_READY)) return -4;
    return 0;
}

int virtio_queue_setup(virtio_dev_t *dev, unsigned int queue, virtqueue_t *vq)
{
    /* Ring memory is identity mapped and must stay resident for the device's
     * lifetime. Two contiguous pages cover desc+avail (page 0) and used (page
     * 1); legacy requires the used ring at a 4096-byte aligned offset. */
    unsigned long p = (unsigned long)pmm_alloc_pages(2);
    if(!p) return -3;
    kmemset((void*)p, 0, 8192);
    kmemset(vq, 0, sizeof(*vq));
    return virtio_queue_program(dev, queue, vq, p);
}

int virtio_queue_recover(virtqueue_t *vq)
{
    if(!vq || !vq->ring) return -1;
    virtio_dev_t *dev = &vq->dev;

    /* Reset the transport, renegotiate, and reprogram the same ring. The
     * caller must discard any descriptors that were in flight. */
    virtio_write(dev, status_reg(dev), 0);
    for(volatile int i=0;i<100000 && virtio_read(dev, status_reg(dev));i++)
        __asm__ volatile("yield" ::: "memory");
    if(virtio_read(dev, status_reg(dev)) != 0) return -2;

    kmemset((void*)vq->ring, 0, 8192);
    if(virtio_dev_init(dev, 1) != 0) return -3;
    if(virtio_queue_program(dev, vq->queue, vq, vq->ring) != 0) return -4;
    virtio_dev_drv_ok(dev);
    return 0;
}

int vq_add(virtqueue_t *vq, unsigned long *addrs, unsigned int *lens,
           unsigned short *flags, int n, unsigned int *len_out)
{
    if(n < 1 || n > VQ_SIZE) return -1;
    int head = vq->next_free % VQ_SIZE;

    for(int i=0;i<n;i++) {
        int idx = (head + i) % VQ_SIZE;
        vq->desc[idx].addr  = addrs[i];
        vq->desc[idx].len   = lens[i];
        vq->desc[idx].flags = flags[i] | (i < n-1 ? VQ_DESC_F_NEXT : 0);
        vq->desc[idx].next  = (unsigned short)((idx + 1) % VQ_SIZE);
    }
    dmb();

    unsigned short ai = vq->avail->idx;
    vq->avail->ring[ai % VQ_SIZE] = (unsigned short)head;
    dmb();
    vq->avail->idx = ai + 1;
    dmb();

    vq->next_free = (unsigned short)((head + n) % VQ_SIZE);
    if(len_out) *len_out = ai;
    return head;
}

void vq_notify(virtqueue_t *vq, unsigned int queue)
{
    dmb();
    virtio_write(&vq->dev, REG_QUEUE_NOTIFY, queue);
}

static int vq_collect(virtqueue_t *vq, unsigned int *len_out)
{
    dmb();
    if(vq->used->idx == vq->last_used) return -1;
    vq_used_elem_t e = vq->used->ring[vq->last_used % VQ_SIZE];
    vq->last_used++;
    if(len_out) *len_out = e.len;
    return 0;
}

int vq_wait(virtqueue_t *vq, unsigned int *len_out)
{
    unsigned long start = timer_ticks();
    for(;;) {
        if(vq_collect(vq, len_out) == 0) return 0;
        if(timer_ticks() - start >= 20UL) return -2; /* 200 ms timeout */
        /* Poll with yield instead of wfe: some callers hold the block lock
         * with IRQs masked, so a missed completion event could put the CPU
         * into an indefinite WFE sleep. */
        __asm__ volatile("yield" ::: "memory");
    }
}

int vq_trywait(virtqueue_t *vq, unsigned int *len_out)
{
    unsigned long start = timer_ticks();
    for(;;) {
        if(vq_collect(vq, len_out) == 0) return 0;
        if(timer_ticks() - start >= 2UL) return -2;
        __asm__ volatile("yield" ::: "memory");
    }
}
