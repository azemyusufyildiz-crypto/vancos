/* VancOs x64 ag yigini: PCI tarama, NE2000 ISA, ARP, IPv4, UDP ve
   tek oturumluk TCP istemcisi. QEMU socket netdev uzerinde 10.0.2.2
   "host", 10.0.2.15 "guest" adresidir. ICMP/DHCP/DNS yok. */

#include "net.h"

#define NIC_IO      0x300U
#define IRQ_FLAG    (*((volatile unsigned int *)&net_irq_flag))
#define PING_PORT   9999U
#define TCP_PORT    9999U
#define TCP_LOCAL_PORT 40000U

#define TCP_CLOSED  0
#define TCP_SYN_SENT 1
#define TCP_ESTAB   2

#define TCP_FIN 0x01U
#define TCP_SYN 0x02U
#define TCP_RST 0x04U
#define TCP_PSH 0x08U
#define TCP_ACK 0x10U

static unsigned char my_mac[6] = {0x52, 0x54, 0x00, 0x12, 0x34, 0x56};
static unsigned char gw_mac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static unsigned char my_ip[4] = {10, 0, 2, 15};
static unsigned char host_ip[4] = {10, 0, 2, 2};

static unsigned int net_irq_flag;
static unsigned char bnr_page = 0x44U;
static int nic_ready;
static int pci_count;
static unsigned char udp_payload[256];
static unsigned int udp_len;

/* Tek TCP oturumu: socket ABI'si bu oturumu bir fd olarak sunar.
   Yeniden iletim, kayma penceresi ve coklu oturum yok. */
static struct
{
    int state;
    unsigned char ip[4];
    unsigned short sport, dport;
    unsigned int snd_nxt, rcv_nxt;
    unsigned char rx[256];
    unsigned int rx_len;
} tcp;

static void net_poll(void);
static void handle_tcp(const unsigned char *p, unsigned int len);
static void send_arp_request(const unsigned char *tip);

static inline void outb(unsigned short p, unsigned char v)
{
    __asm__ volatile("outb %0, %1" : : "a"(v), "d"(p));
}

static inline unsigned char inb(unsigned short p)
{
    unsigned char v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "d"(p));
    return v;
}

static inline void outw(unsigned short p, unsigned short v)
{
    __asm__ volatile("outw %0, %1" : : "a"(v), "d"(p));
}

static inline unsigned short inw(unsigned short p)
{
    unsigned short v;
    __asm__ volatile("inw %1, %0" : "=a"(v) : "d"(p));
    return v;
}

static inline void outl(unsigned short p, unsigned int v)
{
    __asm__ volatile("outl %0, %1" : : "a"(v), "d"(p));
}

static inline unsigned int inl(unsigned short p)
{
    unsigned int v;
    __asm__ volatile("inl %1, %0" : "=a"(v) : "d"(p));
    return v;
}

static unsigned int pci_read(unsigned char bus, unsigned char dev,
                             unsigned char fn, unsigned char reg)
{
    unsigned int addr = 0x80000000U | ((unsigned int)bus << 16) |
                        ((unsigned int)dev << 11) | ((unsigned int)fn << 8) |
                        (reg & 0xFCU);

    outl(0xCF8, addr);
    return inl(0xCFC);
}

static void pci_scan(void)
{
    unsigned int bus, dev, fn;

    pci_count = 0;
    for (bus = 0; bus < 2; bus++)
    {
        for (dev = 0; dev < 32; dev++)
        {
            for (fn = 0; fn < 8; fn++)
            {
                unsigned int vend = pci_read((unsigned char)bus,
                                             (unsigned char)dev,
                                             (unsigned char)fn, 0);

                if (vend != 0xFFFFFFFFU && (vend & 0xFFFFU) != 0xFFFFU)
                {
                    pci_count++;
                }
            }
        }
    }
}

int pci_device_count(void)
{
    return pci_count;
}

void net_irq(void)
{
    net_irq_flag = 1;
}

static void nic_reset(void)
{
    unsigned int i;

    outb(NIC_IO + 0x1F, 0);
    for (i = 0; i < 4096; i++)
    {
        (void)inb(NIC_IO + 0x1F);
    }
    outb(NIC_IO + 0x1F, 1);
    for (i = 0; i < 100000; i++)
    {
        if (inb(NIC_IO + 0x07) & 0x80U)
        {
            break;
        }
    }
}

static void nic_remote_read(unsigned int addr, unsigned char *buf,
                            unsigned int len)
{
    unsigned int i;

    outb(NIC_IO + 0x00, 0x22);
    outb(NIC_IO + 0x08, (unsigned char)(addr & 0xFFU));
    outb(NIC_IO + 0x09, (unsigned char)((addr >> 8) & 0xFFU));
    outb(NIC_IO + 0x0A, (unsigned char)(len & 0xFFU));
    outb(NIC_IO + 0x0B, (unsigned char)((len >> 8) & 0xFFU));
    outb(NIC_IO + 0x00, 0x2A);      /* STA + remote read */
    for (i = 0; i < len; i += 2)
    {
        unsigned short w = inw(NIC_IO + 0x10);

        buf[i] = (unsigned char)(w & 0xFFU);
        if (i + 1 < len)
        {
            buf[i + 1] = (unsigned char)(w >> 8);
        }
    }
}

static void nic_send(const unsigned char *pkt, unsigned int len)
{
    unsigned int i, status;

    if (!nic_ready || len == 0 || len > 1536U)
    {
        return;
    }
    /* Paket once remote-DMA write ile NIC SRAM'indaki TX sayfasina
       yazilmali; yoksa 0x26 komutu bos/eski buffer'i gonderir. */
    outb(NIC_IO + 0x00, 0x21);      /* page 0, stop */
    outb(NIC_IO + 0x08, 0x00);      /* RSAR0 = 0x4000 */
    outb(NIC_IO + 0x09, 0x40);      /* RSAR1 = page 0x40 */
    outb(NIC_IO + 0x0A, (unsigned char)(len & 0xFFU));
    outb(NIC_IO + 0x0B, (unsigned char)((len >> 8) & 0xFFU));
    outb(NIC_IO + 0x00, 0x12);      /* RWRITE + START (0x14 trans demektir) */
    for (i = 0; i < len; i += 2)
    {
        unsigned short w = (unsigned short)pkt[i] |
                           (unsigned short)((i + 1 < len
                                             ? pkt[i + 1] : 0U) << 8);

        outw(NIC_IO + 0x10, w);
    }
    outb(NIC_IO + 0x00, 0x21);      /* DMA durdur */
    outb(NIC_IO + 0x04, 0x40);      /* TPSR = page 0x40 */
    outb(NIC_IO + 0x05, (unsigned char)(len & 0xFFU));
    outb(NIC_IO + 0x06, (unsigned char)((len >> 8) & 0xFFU));
    outb(NIC_IO + 0x00, 0x26);      /* TX packet */

    status = 0;
    for (i = 0; i < 200000; i++)
    {
        status = inb(NIC_IO + 0x07);
        if (status & 0x0AU)        /* TX done veya TX error */
        {
            break;
        }
    }
    outb(NIC_IO + 0x07, (unsigned char)(status & 0x0AU));
}

static unsigned int nic_recv(unsigned char *buf, unsigned int cap)
{
    unsigned char hdr[4];
    unsigned int curr, addr, len;

    if (!nic_ready)
    {
        return 0;
    }
    outb(NIC_IO + 0x00, 0x62);      /* page 1, start */
    curr = inb(NIC_IO + 0x07);      /* CURR (page1 offset 0x07) */
    outb(NIC_IO + 0x00, 0x22);      /* page 0, start */
    if (bnr_page == (curr & 0x7FU))
    {
        return 0;
    }
    addr = bnr_page * 256U;
    nic_remote_read(addr, hdr, 4);
    len = (unsigned int)hdr[2] | ((unsigned int)hdr[3] << 8);
    if (len == 0 || len > cap)
    {
        len = cap;
    }
    nic_remote_read(addr + 4U, buf, len);
    bnr_page = hdr[1] & 0x7FU;
    outb(NIC_IO + 0x03, (unsigned char)bnr_page);   /* BNRY */
    net_irq_flag = 0;
    return len;
}

static unsigned short checksum(const unsigned char *p, unsigned int len)
{
    unsigned long sum = 0;
    unsigned int i;

    for (i = 0; i + 1 < len; i += 2)
    {
        sum += ((unsigned int)p[i] << 8) | p[i + 1];
    }
    if (i < len)
    {
        sum += (unsigned int)p[i] << 8;
    }
    while (sum >> 16)
    {
        sum = (sum & 0xFFFFU) + (sum >> 16);
    }
    return (unsigned short)~sum;
}

static unsigned short tcp_checksum(const unsigned char *seg, unsigned int len,
                                   const unsigned char srcip[4],
                                   const unsigned char dstip[4])
{
    unsigned char pseudo[12 + 1536];
    unsigned int i;

    for (i = 0; i < 4; i++)
    {
        pseudo[i] = srcip[i];
        pseudo[4 + i] = dstip[i];
    }
    pseudo[8] = 0;
    pseudo[9] = 6;                 /* TCP */
    pseudo[10] = (unsigned char)(len >> 8);
    pseudo[11] = (unsigned char)(len & 0xFFU);
    for (i = 0; i < len; i++)
    {
        pseudo[12 + i] = seg[i];
    }
    return checksum(pseudo, 12U + len);
}

/* TCP basligi + veri ve IPv4 basligini kurar; seq/ack buyuk-endian. */
static void build_tcp(unsigned char *pkt, const unsigned char dstmac[6],
                      const unsigned char dstip[4], unsigned short dport,
                      unsigned char flags, unsigned int seq, unsigned int ack,
                      const char *data, unsigned int len)
{
    unsigned int tlen = 20U + len, iplen = 20U + tlen, i;

    for (i = 0; i < 6; i++)
    {
        pkt[i] = dstmac[i];
        pkt[6 + i] = my_mac[i];
    }
    pkt[12] = 0x08; pkt[13] = 0x00;
    pkt[14] = 0x45; pkt[15] = 0x00;
    pkt[16] = (unsigned char)(iplen >> 8);
    pkt[17] = (unsigned char)(iplen & 0xFFU);
    pkt[18] = 0; pkt[19] = 0;
    pkt[20] = 0x40; pkt[21] = 0x00;  /* DF */
    pkt[22] = 64; pkt[23] = 6;        /* TTL, TCP */
    pkt[24] = 0; pkt[25] = 0;
    for (i = 0; i < 4; i++)
    {
        pkt[26 + i] = my_ip[i];
        pkt[30 + i] = dstip[i];
    }
    {
        unsigned short cs = checksum(pkt + 14, 20);
        pkt[24] = (unsigned char)(cs >> 8);
        pkt[25] = (unsigned char)(cs & 0xFFU);
    }
    pkt[34] = (unsigned char)(TCP_LOCAL_PORT >> 8);
    pkt[35] = (unsigned char)(TCP_LOCAL_PORT & 0xFFU);
    pkt[36] = (unsigned char)(dport >> 8);
    pkt[37] = (unsigned char)(dport & 0xFFU);
    pkt[38] = (unsigned char)(seq >> 24);
    pkt[39] = (unsigned char)(seq >> 16);
    pkt[40] = (unsigned char)(seq >> 8);
    pkt[41] = (unsigned char)seq;
    pkt[42] = (unsigned char)(ack >> 24);
    pkt[43] = (unsigned char)(ack >> 16);
    pkt[44] = (unsigned char)(ack >> 8);
    pkt[45] = (unsigned char)ack;
    pkt[46] = 0x50;               /* data offset = 5 qword */
    pkt[47] = flags;
    pkt[48] = 0x20; pkt[49] = 0x00; /* window 8192 */
    pkt[50] = 0; pkt[51] = 0;
    pkt[52] = 0; pkt[53] = 0;
    for (i = 0; i < len; i++)
    {
        pkt[54 + i] = (unsigned char)data[i];
    }
    {
        unsigned short cs = tcp_checksum(pkt + 34, tlen, my_ip, dstip);
        pkt[50] = (unsigned char)(cs >> 8);
        pkt[51] = (unsigned char)(cs & 0xFFU);
    }
}

static void build_udp(unsigned char *pkt, const unsigned char dstmac[6],
                      const unsigned char dstip[4], unsigned short dport,
                      const char *data, unsigned int len)
{
    unsigned int ulen = 8U + len, iplen = 20U + ulen, i;

    for (i = 0; i < 6; i++)
    {
        pkt[0 + i] = dstmac[i];
        pkt[6 + i] = my_mac[i];
    }
    pkt[12] = 0x08; pkt[13] = 0x00;  /* IPv4 */
    pkt[14] = 0x45; pkt[15] = 0x00;
    pkt[16] = (unsigned char)(iplen >> 8);
    pkt[17] = (unsigned char)(iplen & 0xFFU);
    pkt[18] = 0; pkt[19] = 0;         /* ID */
    pkt[20] = 0; pkt[21] = 0;         /* flags/frag */
    pkt[22] = 64; pkt[23] = 17;       /* TTL, UDP */
    pkt[24] = 0; pkt[25] = 0;         /* checksum placeholder */
    for (i = 0; i < 4; i++)
    {
        pkt[26 + i] = my_ip[i];
        pkt[30 + i] = dstip[i];
    }
    {
        unsigned short cs = checksum(pkt + 14, 20);
        pkt[24] = (unsigned char)(cs >> 8);
        pkt[25] = (unsigned char)(cs & 0xFFU);
    }
    pkt[34] = (unsigned char)(PING_PORT >> 8);
    pkt[35] = (unsigned char)(PING_PORT & 0xFFU);
    pkt[36] = (unsigned char)(dport >> 8);
    pkt[37] = (unsigned char)(dport & 0xFFU);
    pkt[38] = (unsigned char)(ulen >> 8);
    pkt[39] = (unsigned char)(ulen & 0xFFU);
    pkt[40] = 0; pkt[41] = 0;         /* UDP checksum = 0 (yok) */
    for (i = 0; i < len; i++)
    {
        pkt[42 + i] = (unsigned char)data[i];
    }
}

void net_send_udp(const unsigned char ip[4], unsigned short port,
                  const char *payload, unsigned int len)
{
    unsigned char pkt[1536];

    build_udp(pkt, gw_mac, ip, port, payload, len);
    nic_send(pkt, 42U + len);
}

static void send_arp_request(const unsigned char *tip)
{
    unsigned char pkt[42];
    unsigned int i;

    for (i = 0; i < 6; i++)
    {
        pkt[0 + i] = 0xFF;            /* Ethernet broadcast */
        pkt[6 + i] = my_mac[i];
        pkt[22 + i] = my_mac[i];      /* ARP sender hardware */
        pkt[32 + i] = 0;              /* ARP target hardware */
    }
    pkt[12] = 0x08; pkt[13] = 0x06;
    pkt[14] = 0; pkt[15] = 1;
    pkt[16] = 0x08; pkt[17] = 0x00;
    pkt[18] = 6; pkt[19] = 4;
    pkt[20] = 0; pkt[21] = 1;         /* request */
    for (i = 0; i < 4; i++)
    {
        pkt[28 + i] = my_ip[i];
        pkt[38 + i] = tip[i];
    }
    nic_send(pkt, 42U);
}

static void send_arp_reply(const unsigned char *req)
{
    unsigned char pkt[60];
    unsigned int i;

    for (i = 0; i < 6; i++)
    {
        pkt[0 + i] = req[6 + i];      /* istek gonderen -> cevap alici */
        pkt[6 + i] = my_mac[i];
        pkt[22 + i] = my_mac[i];      /* ARP sender hardware */
        pkt[32 + i] = req[6 + i];     /* ARP target hardware */
    }
    pkt[12] = 0x08; pkt[13] = 0x06;
    pkt[14] = 0; pkt[15] = 1;         /* Ethernet */
    pkt[16] = 0x08; pkt[17] = 0x00;   /* IPv4 */
    pkt[18] = 6; pkt[19] = 4;
    pkt[20] = 0; pkt[21] = 2;         /* reply */
    for (i = 0; i < 4; i++)
    {
        pkt[28 + i] = my_ip[i];       /* sender protocol */
        pkt[38 + i] = req[26 + i];    /* target protocol */
    }
    for (i = 0; i < 6; i++)
    {
        pkt[0 + i] = req[6 + i];
    }
    nic_send(pkt, 42U);
}

static void send_tcp_seg(unsigned char flags, unsigned int seq,
                         unsigned int ack, const char *data, unsigned int len)
{
    unsigned char pkt[1536];

    build_tcp(pkt, gw_mac, tcp.ip, tcp.dport, flags, seq, ack, data, len);
    nic_send(pkt, 54U + len);
}

static void handle_tcp(const unsigned char *p, unsigned int len)
{
    unsigned int iplen, doff, plen, seq, ack, i;
    unsigned short sport, dport, cs;
    unsigned char flags;

    if (len < 54U || p[14] != 0x45U || p[23] != 6U)
    {
        return;
    }
    iplen = ((unsigned int)p[16] << 8) | p[17];
    if (iplen < 20U || 14U + iplen > len || tcp.state == TCP_CLOSED)
    {
        return;
    }
    sport = (unsigned short)(((unsigned int)p[34] << 8) | p[35]);
    dport = (unsigned short)(((unsigned int)p[36] << 8) | p[37]);
    if (dport != TCP_LOCAL_PORT || sport != tcp.dport)
    {
        return;
    }
    for (i = 0; i < 4; i++)
    {
        if (p[26 + i] != tcp.ip[i] || p[30 + i] != my_ip[i])
        {
            return;
        }
    }
    cs = tcp_checksum(p + 34, iplen - 20U, p + 26, my_ip);
    if (cs != 0U)
    {
        return;
    }
    for (i = 0; i < 6; i++)
    {
        gw_mac[i] = p[6 + i];      /* ARP yaniti gelmese de ogren */
    }
    seq = ((unsigned int)p[38] << 24) | ((unsigned int)p[39] << 16) |
          ((unsigned int)p[40] << 8) | p[41];
    ack = ((unsigned int)p[42] << 24) | ((unsigned int)p[43] << 16) |
          ((unsigned int)p[44] << 8) | p[45];
    flags = p[47];
    doff = ((unsigned int)p[46] >> 4) * 4U;
    if (doff < 20U || doff > iplen - 20U)
    {
        return;
    }
    plen = iplen - 20U - doff;

    if (tcp.state == TCP_SYN_SENT && (flags & (TCP_SYN | TCP_ACK)) ==
        (TCP_SYN | TCP_ACK))
    {
        tcp.snd_nxt = ack;
        tcp.rcv_nxt = seq + 1U;
        tcp.state = TCP_ESTAB;
        send_tcp_seg(TCP_ACK, tcp.snd_nxt, tcp.rcv_nxt, 0, 0);
        return;
    }
    if (tcp.state == TCP_ESTAB)
    {
        if (flags & TCP_RST)
        {
            tcp.state = TCP_CLOSED;
            tcp.rx_len = 0;
            return;
        }
        if (plen != 0 && seq == tcp.rcv_nxt &&
            plen <= sizeof(tcp.rx) - tcp.rx_len)
        {
            for (i = 0; i < plen; i++)
            {
                tcp.rx[i] = p[34U + doff + i];
            }
            tcp.rx_len = plen;
            tcp.rcv_nxt += plen;
            send_tcp_seg(TCP_ACK, tcp.snd_nxt, tcp.rcv_nxt, 0, 0);
        }
    }
    (void)ack;
}

static void handle_ipv4(const unsigned char *p, unsigned int len)
{
    unsigned int ulen, off;

    if (len < 42U || p[14] != 0x45U ||
        (p[23] != 17U && p[23] != 6U))
    {
        return;
    }
    if (p[30] != my_ip[0] || p[31] != my_ip[1] ||
        p[32] != my_ip[2] || p[33] != my_ip[3])
    {
        return;
    }
    if (p[23] == 6U)
    {
        handle_tcp(p, len);
        return;
    }
    ulen = ((unsigned int)p[38] << 8) | p[39];
    if (ulen < 8U || 34U + ulen > len)
    {
        return;
    }
    off = 42U;
    udp_len = ulen - 8U;
    if (udp_len > sizeof(udp_payload))
    {
        udp_len = sizeof(udp_payload);
    }
    for (off = 0; off < udp_len; off++)
    {
        udp_payload[off] = p[42U + off];
    }
}

static void net_poll(void)
{
    unsigned char buf[1536];
    unsigned int len = nic_recv(buf, sizeof(buf));

    if (len < 14U)
    {
        return;
    }
    if (buf[12] == 0x08U && buf[13] == 0x06U && len >= 42U)
    {
        /* ARP istegi: opcode=1, hedef IP bizim IP'miz. */
        if (buf[20] == 0 && buf[21] == 1 &&
            buf[30] == my_ip[0] && buf[31] == my_ip[1] &&
            buf[32] == my_ip[2] && buf[33] == my_ip[3])
        {
            unsigned int i;

            for (i = 0; i < 6; i++)
            {
                gw_mac[i] = buf[6 + i];
            }
            send_arp_reply(buf);
        }
        else if (buf[20] == 0 && buf[21] == 2 &&
                 buf[38] == my_ip[0] && buf[39] == my_ip[1] &&
                 buf[40] == my_ip[2] && buf[41] == my_ip[3])
        {
            unsigned int i;

            for (i = 0; i < 6; i++)
            {
                gw_mac[i] = buf[6 + i];
            }
        }
        return;
    }
    if (buf[12] == 0x08U && buf[13] == 0x00U)
    {
        handle_ipv4(buf, len);
    }
}

int net_init(void)
{
    unsigned int i;

    pci_scan();
    nic_reset();

    /* Kartin varligini dogrulamak icin page1 CURR'u okuyoruz. */
    outb(NIC_IO + 0x00, 0x62);
    if (inb(NIC_IO + 0x08) == 0xFFU)
    {
        outb(NIC_IO + 0x00, 0x21);
        return -1;
    }
    outb(NIC_IO + 0x00, 0x21);       /* stop, page 0 */
    outb(NIC_IO + 0x0E, 0xE9);       /* DCR: WTS=1 (16-bit DMA), FIFO */
    outb(NIC_IO + 0x08, 0); outb(NIC_IO + 0x09, 0);
    outb(NIC_IO + 0x0A, 0); outb(NIC_IO + 0x0B, 0);
    outb(NIC_IO + 0x0C, 0x14);       /* RCR: promiscuous + broadcast */
    outb(NIC_IO + 0x0D, 0x00);       /* TCR */
    outb(NIC_IO + 0x0F, 0x00);       /* IMR: kesme kapali (polling) */

    outb(NIC_IO + 0x00, 0x61);       /* page 1, stop */
    for (i = 0; i < 6; i++)
    {
        outb(NIC_IO + 0x01 + i, my_mac[i]);
    }
    outb(NIC_IO + 0x07, 0x4C);       /* page1 CURR: RX halkasi 0x4C..0x80 */
    outb(NIC_IO + 0x00, 0x21);       /* page 0, stop */
    outb(NIC_IO + 0x01, 0x4C);       /* PSTART (TX 0x40 ile cakismaz) */
    outb(NIC_IO + 0x02, 0x80);       /* PSTOP */
    outb(NIC_IO + 0x03, 0x4C);       /* BNRY = CURR: halka bos */
    outb(NIC_IO + 0x04, 0x40);       /* TPSR */
    outb(NIC_IO + 0x0F, 0x1F);       /* IMR: tum kesmeler */
    outb(NIC_IO + 0x07, 0xFF);       /* ISR temizlik */
    outb(NIC_IO + 0x00, 0x22);       /* start */

    bnr_page = 0x4CU;
    udp_len = 0;
    nic_ready = 1;
    return 0;
}

int net_wait_udp(char *buf, unsigned int cap, unsigned int timeout_ms)
{
    unsigned int spins = timeout_ms * 1000U;
    unsigned int i, n = (cap < sizeof(udp_payload)) ? cap : sizeof(udp_payload);

    for (i = 0; i < spins; i++)
    {
        net_poll();
        if (udp_len != 0)
        {
            for (i = 0; i < n; i++)
            {
                buf[i] = (char)udp_payload[i];
            }
            udp_len = 0;
            return (int)n;
        }
    }
    return -1;
}

int net_tcp_connect(const unsigned char ip[4], unsigned short port)
{
    unsigned int i, spins;

    if (!nic_ready || ip == 0 || port == 0)
    {
        return -1;
    }
    tcp.state = TCP_CLOSED;
    tcp.sport = TCP_LOCAL_PORT;
    tcp.dport = port;
    tcp.snd_nxt = 0x1000U;
    tcp.rcv_nxt = 0;
    tcp.rx_len = 0;
    for (i = 0; i < 4; i++)
    {
        tcp.ip[i] = ip[i];
    }
    send_arp_request(ip);
    for (i = 0; i < 200000U; i++)
    {
        net_poll();              /* ARP yaniti gelirse gw_mac guncellenir */
    }
    send_tcp_seg(TCP_SYN, tcp.snd_nxt, 0, 0, 0);
    tcp.snd_nxt++;
    tcp.state = TCP_SYN_SENT;
    for (spins = 0; spins < 2000000U && tcp.state != TCP_ESTAB; spins++)
    {
        net_poll();
    }
    return tcp.state == TCP_ESTAB ? 0 : -1;
}

int net_tcp_send(const char *buf, unsigned int len)
{
    if (tcp.state != TCP_ESTAB || buf == 0 || len == 0 || len > 1400U)
    {
        return -1;
    }
    send_tcp_seg(TCP_PSH | TCP_ACK, tcp.snd_nxt, tcp.rcv_nxt, buf, len);
    tcp.snd_nxt += len;
    return (int)len;
}

int net_tcp_recv(char *buf, unsigned int cap)
{
    unsigned int spins, n;

    if (tcp.state != TCP_ESTAB || buf == 0 || cap == 0)
    {
        return -1;
    }
    for (spins = 0; spins < 4000000U && tcp.rx_len == 0; spins++)
    {
        net_poll();
    }
    n = tcp.rx_len < cap ? tcp.rx_len : cap;
    for (spins = 0; spins < n; spins++)
    {
        buf[spins] = (char)tcp.rx[spins];
    }
    tcp.rx_len = 0;
    return n == 0 ? -1 : (int)n;
}

void net_tcp_close(void)
{
    if (tcp.state == TCP_ESTAB)
    {
        send_tcp_seg(TCP_FIN | TCP_ACK, tcp.snd_nxt, tcp.rcv_nxt, 0, 0);
    }
    tcp.state = TCP_CLOSED;
    tcp.rx_len = 0;
}

int net_selftest(void)
{
    char reply[256];
    int n;

    if (!nic_ready)
    {
        return -1;
    }
    send_arp_request(host_ip);
    /* ARP yanitini islemek icin kisa polling. */
    {
        unsigned int j;

        for (j = 0; j < 200000U; j++)
        {
            net_poll();
        }
    }
    net_send_udp(host_ip, PING_PORT, "VANCOS-UDP-PING\n", 16U);
    n = net_wait_udp(reply, sizeof(reply), 400U);
    if (n <= 0 || n < 4 || reply[0] != 'V' || reply[1] != 'A' ||
        reply[2] != 'N' || reply[3] != 'C')
    {
        return -1;
    }
    if (net_tcp_connect(host_ip, TCP_PORT) != 0)
    {
        return -1;
    }
    if (net_tcp_send("VANCOS-TCP\n", 11U) != 11)
    {
        net_tcp_close();
        return -1;
    }
    n = net_tcp_recv(reply, sizeof(reply));
    net_tcp_close();
    return (n >= 8 && reply[0] == 'T' && reply[1] == 'C' &&
            reply[2] == 'P' && reply[3] == '-' && reply[4] == 'A' &&
            reply[5] == 'C' && reply[6] == 'K' && reply[7] == ':') ? 0 : -1;
}
