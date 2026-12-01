#include "virtio_blk.h"
#include "lib.h"
#include "kheap.h"
#include "uart.h"

/* Minimal virtio-mmio legacy (version 1) block read.
 * QEMU virt usually provides version 2; this is best-effort and reports clearly if unsupported. */

#define VIRTIO_MMIO_BASE   0x0a000000UL
#define VIRTIO_MMIO_STRIDE 0x200
#define VIRTIO_SLOTS 32

#define R_MAGIC    0x000
#define R_VERSION  0x004
#define R_DEVICE   0x008
#define R_STATUS   0x070
#define R_QSEL     0x030
#define R_QNUMMAX  0x034
#define R_QNUM     0x038
#define R_QREADY   0x044
#define R_QNOTIFY  0x050
#define R_QDESC_L  0x080
#define R_QDESC_H  0x084
#define R_QDRV_L   0x090
#define R_QDRV_H   0x094
#define R_QDEV_L   0x0a0
#define R_QDEV_H   0x0a4

#define S_ACK 1
#define S_DRV 2
#define S_DRV_OK 4
#define S_FEAT_OK 8

struct vq_desc { unsigned long addr; unsigned int len; unsigned short flags; unsigned short next; } __attribute__((packed));
struct vq_avail { unsigned short flags; unsigned short idx; unsigned short ring[8]; } __attribute__((packed));
struct vq_used_elem { unsigned int id; unsigned int len; } __attribute__((packed));
struct vq_used { unsigned short flags; unsigned short idx; struct vq_used_elem ring[8]; } __attribute__((packed));

struct virtio_blk_req {
    unsigned int type;
    unsigned int reserved;
    unsigned long sector;
} __attribute__((packed));

static unsigned long blk_base;
static volatile struct vq_desc *desc;
static volatile struct vq_avail *avail;
static volatile struct vq_used *used;
static unsigned short last_used_idx;
static int blk_ready;

static inline unsigned int rr(unsigned long base, unsigned int off){ return *(volatile unsigned int*)(base+off); }
static inline void rw(unsigned long base, unsigned int off, unsigned int v){ *(volatile unsigned int*)(base+off)=v; }

int virtio_blk_init(void)
{
    blk_ready=0;
    blk_base=0;
    for(int i=0;i<VIRTIO_SLOTS;i++){
        unsigned long b = VIRTIO_MMIO_BASE + (unsigned long)i*VIRTIO_MMIO_STRIDE;
        if(rr(b,R_MAGIC)!=0x74726976) continue;
        if(rr(b,R_DEVICE)==2){ blk_base=b; break; }
    }
    if(!blk_base){ kprintf("virtio-blk: no block device\n"); return -1; }
    unsigned int ver = rr(blk_base,R_VERSION);
    kprintf("virtio-blk: found @ %lx ver=%u\n", blk_base, ver);
    if(ver != 1){
        kprintf("virtio-blk: only legacy mmio v1 supported in this minimal driver (found v%u)\n", ver);
        return -2;
    }

    rw(blk_base,R_STATUS,0);
    rw(blk_base,R_STATUS,S_ACK|S_DRV);
    /* accept no features */
    rw(blk_base,0x024,0); /* DRIVER_FEATURES */
    rw(blk_base,R_STATUS,S_ACK|S_DRV|S_FEAT_OK);
    if(!(rr(blk_base,R_STATUS)&S_FEAT_OK)){ kprintf("virtio-blk: FEAT_OK rejected\n"); return -3; }

    rw(blk_base,R_QSEL,0);
    unsigned int qmax = rr(blk_base,R_QNUMMAX);
    if(qmax < 8){ kprintf("virtio-blk: qmax too small\n"); return -4; }
    rw(blk_base,R_QNUM,8);

    desc = (volatile struct vq_desc*)kzalloc(4096);
    avail = (volatile struct vq_avail*)kzalloc(4096);
    used = (volatile struct vq_used*)kzalloc(4096);
    if(!desc||!avail||!used){ kprintf("virtio-blk: alloc failed\n"); return -5; }

    rw(blk_base,R_QDESC_L,(unsigned int)((unsigned long)desc & 0xFFFFFFFFu));
    rw(blk_base,R_QDESC_H,(unsigned int)((unsigned long)desc >> 32));
    rw(blk_base,R_QDRV_L,(unsigned int)((unsigned long)avail & 0xFFFFFFFFu));
    rw(blk_base,R_QDRV_H,(unsigned int)((unsigned long)avail >> 32));
    rw(blk_base,R_QDEV_L,(unsigned int)((unsigned long)used & 0xFFFFFFFFu));
    rw(blk_base,R_QDEV_H,(unsigned int)((unsigned long)used >> 32));
    rw(blk_base,R_QREADY,1);
    rw(blk_base,R_STATUS,S_ACK|S_DRV|S_FEAT_OK|S_DRV_OK);

    last_used_idx=0; blk_ready=1;
    kprintf("virtio-blk: ready\n");
    return 0;
}

int virtio_blk_read(unsigned long sector, void *buf, unsigned int count)
{
    if(!blk_ready) return -1;
    if(count != 1) return -2; /* minimal */
    static struct virtio_blk_req req __attribute__((aligned(16)));
    static unsigned char status __attribute__((aligned(16)));
    req.type=0; req.reserved=0; req.sector=sector;
    status=0xFF;

    desc[0].addr=(unsigned long)&req; desc[0].len=sizeof(req); desc[0].flags=1; desc[0].next=1;
    desc[1].addr=(unsigned long)buf;  desc[1].len=512;         desc[1].flags=3; desc[1].next=2; /* WRITE */
    desc[2].addr=(unsigned long)&status; desc[2].len=1;        desc[2].flags=2; desc[2].next=0; /* WRITE */

    avail->ring[avail->idx % 8] = 0;
    __asm__ volatile("dmb sy" ::: "memory");
    avail->idx++;
    __asm__ volatile("dmb sy" ::: "memory");
    rw(blk_base,R_QNOTIFY,0);

    for(int spins=0; spins<10000000; spins++){
        __asm__ volatile("dmb sy" ::: "memory");
        if(used->idx != last_used_idx) break;
    }
    if(used->idx == last_used_idx){ kprintf("virtio-blk: timeout\n"); return -3; }
    last_used_idx = used->idx;
    if(status != 0){ kprintf("virtio-blk: status=%u\n", status); return -4; }
    return 0;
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
