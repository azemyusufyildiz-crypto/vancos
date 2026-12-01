#include "virtio_net.h"
#include "virtio.h"
#include "lib.h"
#include "uart.h"

/* Best-effort virtio-net: frame RX/TX through split virtqueues.
 * There is no TCP/IP stack here; commands show raw Ethernet frames only. */

#define NET_HDR_LEN 10
#define NET_FRAME_MAX 1514
#define NET_BUF_LEN (NET_HDR_LEN + NET_FRAME_MAX)

static virtio_dev_t net_dev;
static virtqueue_t rx_vq, tx_vq;
static int net_ready;
static unsigned char rx_buf[NET_BUF_LEN] __attribute__((aligned(16)));
static unsigned char tx_buf[NET_BUF_LEN] __attribute__((aligned(16)));

int virtio_net_init(void)
{
    net_ready = 0;
    if(virtio_find(VIRTIO_ID_NET, &net_dev) != 0) return -1;
    virtio_dump(&net_dev);
    if(virtio_dev_init(&net_dev, 2) != 0) return -2;
    if(virtio_queue_setup(&net_dev, 0, &rx_vq) != 0) return -3;
    if(virtio_queue_setup(&net_dev, 1, &tx_vq) != 0) return -4;
    virtio_dev_drv_ok(&net_dev);
    net_ready = 1;
    kprintf("virtio-net: ready (mmio v%u, rx/tx queues)\n", net_dev.version);
    return 0;
}

int virtio_net_send(const char *data, unsigned int len)
{
    if(!net_ready || len > NET_FRAME_MAX) return -1;
    kmemset(tx_buf, 0, sizeof(tx_buf));
    for(unsigned int i=0;i<len;i++) tx_buf[NET_HDR_LEN+i] = (unsigned char)data[i];

    unsigned long addr = (unsigned long)tx_buf;
    unsigned int l = NET_HDR_LEN + len;
    unsigned short flags = 0;
    if(vq_add(&tx_vq, &addr, &l, &flags, 1, (unsigned int*)0) < 0) return -2;
    vq_notify(&tx_vq, 1);
    return vq_wait(&tx_vq, (unsigned int*)0) == 0 ? 0 : -3;
}

static void dump_frame(const unsigned char *p, unsigned int n)
{
    static const char hx[] = "0123456789abcdef";
    for(unsigned int i=0;i<n && i<32;i++) {
        if(i%16==0) kprintf("\n  ");
        uart_putc(hx[(p[i]>>4)&0xF]); uart_putc(hx[p[i]&0xF]); uart_putc(' ');
    }
    kprintf("\n");
}

void cmd_netinfo(void)
{
    if(!net_ready) { kprintf("net: no virtio-net device\n"); return; }
    unsigned int c0 = virtio_config_u32(&net_dev, 0);
    unsigned int c1 = virtio_config_u32(&net_dev, 4);
    kprintf("virtio-net @ %lx\n", net_dev.base);
    kprintf("  mac: %02x:%02x:%02x:%02x:%02x:%02x\n",
            c0&0xFF, (c0>>8)&0xFF, (c0>>16)&0xFF, (c0>>24)&0xFF, c1&0xFF, (c1>>8)&0xFF);
    kprintf("  status: %x  mtu: %u\n", (c0>>16)&0xFFFF,
            (virtio_config_u32(&net_dev, 8) >> 16) & 0xFFFF);
}

void cmd_netrx(void)
{
    if(!net_ready) { kprintf("netrx: no virtio-net device\n"); return; }
    kmemset(rx_buf, 0, sizeof(rx_buf));
    unsigned long addr = (unsigned long)rx_buf;
    unsigned int len = NET_BUF_LEN;
    unsigned short flags = VQ_DESC_F_WRITE;
    if(vq_add(&rx_vq, &addr, &len, &flags, 1, (unsigned int*)0) < 0) {
        kprintf("netrx: queue full\n"); return;
    }
    vq_notify(&rx_vq, 0);
    unsigned int used = 0;
    if(vq_trywait(&rx_vq, &used) != 0) { kprintf("netrx: no packet\n"); return; }
    if(used <= NET_HDR_LEN) { kprintf("netrx: empty frame\n"); return; }
    kprintf("netrx: %u bytes", used - NET_HDR_LEN);
    dump_frame(rx_buf + NET_HDR_LEN, used - NET_HDR_LEN);
}

void cmd_netsend(const char *args)
{
    while(*args==' ') args++;
    if(!*args) { kprintf("netsend: usage: netsend <text>\n"); return; }
    int r = virtio_net_send(args, (unsigned int)kstrlen(args));
    kprintf(r == 0 ? "netsend: ok\n" : "netsend: failed %d\n", r);
}
