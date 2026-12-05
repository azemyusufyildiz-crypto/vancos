#include "virtio_blk.h"
#include "virtio.h"
#include "lib.h"
#include "kheap.h"
#include "uart.h"
#include "block.h"
#include "spinlock.h"

/* Virtio block driver over the shared v1/v2 MMIO transport. */

typedef struct {
    unsigned int type;      /* 0 = read, 1 = write */
    unsigned int reserved;
    unsigned long sector;
} __attribute__((packed)) blk_req_t;

static virtio_dev_t blk_dev;
static virtqueue_t blk_vq;
static int blk_ready;
static blk_req_t blk_req __attribute__((aligned(16)));
static unsigned char blk_status __attribute__((aligned(16)));
static block_dev_t vblk_bdev;
static spinlock_t blk_lock = SPINLOCK_INIT;

int virtio_blk_ready(void) { return blk_ready; }

static int vblk_read_sector(block_dev_t *dev, unsigned long sector, void *buf)
{
    (void)dev; return virtio_blk_read(sector, buf, 1);
}
static int vblk_write_sector(block_dev_t *dev, unsigned long sector, const void *buf)
{
    (void)dev; return virtio_blk_write(sector, buf, 1);
}

static int blk_io(unsigned int type, unsigned long sector, void *buf)
{
    unsigned long addrs[3];
    unsigned int lens[3];
    unsigned short flags[3];
    unsigned long irqf;
    spin_lock_irqsave(&blk_lock, &irqf);

    blk_req.type = type;
    blk_req.reserved = 0;
    blk_req.sector = sector;
    blk_status = 0xFF;

    addrs[0] = (unsigned long)&blk_req;     lens[0] = sizeof(blk_req); flags[0] = 0;
    addrs[1] = (unsigned long)buf;          lens[1] = 512;            flags[1] = type ? 0 : VQ_DESC_F_WRITE;
    addrs[2] = (unsigned long)&blk_status;  lens[2] = 1;              flags[2] = VQ_DESC_F_WRITE;

    int ret = -3;
    for(int attempt=0; attempt<2; attempt++) {
        if(vq_add(&blk_vq, addrs, lens, flags, 3, (unsigned int*)0) < 0) { ret = -2; goto out; }
        vq_notify(&blk_vq, 0);
        int w = vq_wait(&blk_vq, (unsigned int*)0);
        if(w == 0) { ret = 0; break; }
        if(w != -2) { ret = -3; goto out; }
        if(virtio_queue_recover(&blk_vq) != 0) { ret = -5; goto out; }
        if(attempt == 1) { ret = -3; goto out; }
    }
    if(ret == 0 && blk_status != 0) ret = -4;
out:
    spin_unlock_irqrestore(&blk_lock, irqf);
    return ret;
}

int virtio_blk_init(void)
{
    blk_ready = 0;
    if(virtio_find(VIRTIO_ID_BLK, &blk_dev) != 0) {
        kprintf("virtio-blk: no block device\n");
        return -1;
    }
    virtio_dump(&blk_dev);
    if(virtio_dev_init(&blk_dev, 1) != 0) {
        kprintf("virtio-blk: feature negotiation failed\n");
        return -2;
    }
    if(virtio_queue_setup(&blk_dev, 0, &blk_vq) != 0) {
        kprintf("virtio-blk: queue setup failed\n");
        return -3;
    }
    virtio_dev_drv_ok(&blk_dev);
    blk_ready = 1;
    vblk_bdev.name = "virtio0";
    vblk_bdev.sector_size = 512;
    vblk_bdev.sector_count = 0;
    vblk_bdev.read_sector = vblk_read_sector;
    vblk_bdev.write_sector = vblk_write_sector;
    vblk_bdev.priv = 0;
    block_register(&vblk_bdev);
    kprintf("virtio-blk: ready (mmio v%u, queue %u) as /dev/virtio0\n", blk_dev.version, VQ_SIZE);
    return 0;
}

int virtio_blk_read(unsigned long sector, void *buf, unsigned int count)
{
    if(!blk_ready || count != 1) return -1;
    return blk_io(0, sector, buf);
}

int virtio_blk_write(unsigned long sector, const void *buf, unsigned int count)
{
    if(!blk_ready || count != 1) return -1;
    return blk_io(1, sector, (void*)buf);
}

void cmd_blkread(const char *args)
{
    while(*args==' ') args++;
    unsigned long sector=0; int any=0;
    while(*args>='0'&&*args<='9'){ sector=sector*10+(*args-'0'); args++; any=1; }
    if(!any){ kprintf("blkread: usage: blkread <sector>\n"); return; }
    static unsigned char buf[512] __attribute__((aligned(16)));
    int r = virtio_blk_read(sector, buf, 1);
    if(r!=0){ kprintf("blkread: err %d\n", r); return; }
    for(int off=0; off<128; off+=16){
        kprintf("%lx: ", sector*512 + (unsigned long)off);
        for(int k=0;k<16;k++){ unsigned int b=buf[off+k]; const char *hx="0123456789abcdef"; uart_putc(hx[(b>>4)&0xF]); uart_putc(hx[b&0xF]); uart_putc(' '); }
        kprintf("|");
        for(int k=0;k<16;k++){ char c=buf[off+k]; uart_putc((c>=32&&c<127)?c:'.'); }
        kprintf("|\n");
    }
}
