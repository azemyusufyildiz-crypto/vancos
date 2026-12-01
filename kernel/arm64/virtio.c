#include "virtio.h"
#include "kheap.h"

/* Shared virtio-mmio transport for legacy v1 and modern v2 devices.
 * Only zero-feature negotiation and simple split virtqueues are used. */

enum {
    REG_MAGIC       = 0x000,
    REG_VERSION     = 0x004,
    REG_DEVICE      = 0x008,
    REG_VENDOR      = 0x00c,
    REG_FEATURES    = 0x010,
    REG_DRIVER_FEAT = 0x020,
    REG_FEAT_SEL    = 0x024,
    REG_DRV_FEAT_SEL= 0x028,
    REG_QUEUE_NOTIFY= 0x050,
    REG_QUEUE_READY = 0x044,
    REG_DESC_LOW    = 0x080,
    REG_DESC_HIGH   = 0x084,
    REG_DRIVER_LOW  = 0x090,
    REG_DRIVER_HIGH = 0x094,
    REG_DEVICE_LOW  = 0x0a0,
    REG_DEVICE_HIGH = 0x0a4,
    REG_CONFIG      = 0x100
};

static inline unsigned int status_reg(const virtio_dev_t *d)
    { return d->version == 1 ? 0x070 : 0x030; }
static inline unsigned int qsel_reg(const virtio_dev_t *d)
    { return d->version == 1 ? 0x030 : 0x034; }
static inline unsigned int qnummax_reg(const virtio_dev_t *d)
    { return d->version == 1 ? 0x034 : 0x038; }
static inline unsigned int qnum_reg(const virtio_dev_t *d)
    { return d->version == 1 ? 0x038 : 0x03c; }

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
        return 0;
    }
    return -1;
}

void virtio_dump(const virtio_dev_t *dev)
{
    kprintf("virtio @ %lx: ver=%u dev=%u vendor=%x features=%x\n",
            dev->base, dev->version, dev->device,
            virtio_read(dev, REG_VENDOR), virtio_read(dev, REG_FEATURES));
}

int virtio_dev_init(virtio_dev_t *dev, unsigned int queue_count)
{
    (void)queue_count;
    virtio_write(dev, status_reg(dev), 0);
    virtio_write(dev, status_reg(dev), VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER);

    /* We accept no features; enough for basic 2D block/RNG/GPU/input. */
    for(unsigned int sel=0; sel<4; sel++) {
        virtio_write(dev, REG_FEAT_SEL, sel);
        unsigned int f = virtio_read(dev, REG_FEATURES);
        if(!f) continue;
        if(dev->version == 2) virtio_write(dev, REG_DRV_FEAT_SEL, sel);
        virtio_write(dev, REG_DRIVER_FEAT, 0);
    }
    virtio_write(dev, status_reg(dev),
                 VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER | VIRTIO_STATUS_FEAT_OK);
    if(!(virtio_read(dev, status_reg(dev)) & VIRTIO_STATUS_FEAT_OK)) return -1;
    return 0;
}

void virtio_dev_drv_ok(virtio_dev_t *dev)
{
    virtio_write(dev, status_reg(dev),
                 VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER |
                 VIRTIO_STATUS_FEAT_OK | VIRTIO_STATUS_DRIVER_OK);
}

int virtio_queue_setup(virtio_dev_t *dev, unsigned int queue, virtqueue_t *vq)
{
    virtio_write(dev, qsel_reg(dev), queue);
    unsigned int qmax = virtio_read(dev, qnummax_reg(dev));
    if(qmax < VQ_SIZE) return -2;

    void *page = kzalloc(4096);
    if(!page) return -3;
    unsigned long p = (unsigned long)page;

    kmemset(vq, 0, sizeof(*vq));
    vq->dev = *dev;
    vq->queue = queue;
    vq->desc = (volatile vq_desc_t*)p;
    vq->avail = (volatile vq_avail_t*)(p + 512);
    vq->used = (volatile vq_used_t*)(p + 1024);
    vq->next_free = 0;
    vq->last_used = 0;

    virtio_write(dev, REG_DESC_LOW, (unsigned int)(p & 0xFFFFFFFFu));
    virtio_write(dev, REG_DRIVER_LOW,
                 (unsigned int)((p + 512) & 0xFFFFFFFFu));
    virtio_write(dev, REG_DEVICE_LOW,
                 (unsigned int)((p + 1024) & 0xFFFFFFFFu));
    if(dev->version == 2) {
        virtio_write(dev, REG_DESC_HIGH, (unsigned int)(p >> 32));
        virtio_write(dev, REG_DRIVER_HIGH, (unsigned int)((p + 512) >> 32));
        virtio_write(dev, REG_DEVICE_HIGH, (unsigned int)((p + 1024) >> 32));
    }

    virtio_write(dev, qnum_reg(dev), VQ_SIZE);
    virtio_write(dev, REG_QUEUE_READY, 1);
    if(!virtio_read(dev, REG_QUEUE_READY)) return -4;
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
    for(volatile int spins=0; spins<20000000; spins++) {
        if(vq_collect(vq, len_out) == 0) return 0;
    }
    return -1;
}

int vq_trywait(virtqueue_t *vq, unsigned int *len_out)
{
    for(volatile int spins=0; spins<200000; spins++) {
        if(vq_collect(vq, len_out) == 0) return 0;
    }
    return -1;
}
