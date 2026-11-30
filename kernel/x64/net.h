#ifndef VANCOS_X64_NET_H
#define VANCOS_X64_NET_H

/* PCI config alanı + ISA NE2000 (RTL8029) + ARP/IPv4/UDP ve tek oturumluk
   TCP istemcisi. QEMU socket netdev üzerinde Ethernet çerçeveleri taşınır:
   -netdev socket,id=n1,listen=127.0.0.1:9997
   -device ne2k_isa,netdev=n1,iobase=0x300,irq=10,mac=52:54:00:12:34:56 */

int net_init(void);              /* 0 = NIC hazır */
int pci_device_count(void);      /* PCI taramasında bulunan aygıt sayısı */
void net_irq(void);              /* IRQ10 bayrağı */
void net_send_udp(const unsigned char ip[4], unsigned short port,
                  const char *payload, unsigned int len);
int net_wait_udp(char *buf, unsigned int cap, unsigned int timeout_ms);
int net_tcp_connect(const unsigned char ip[4], unsigned short port);
int net_tcp_send(const char *buf, unsigned int len);
int net_tcp_recv(char *buf, unsigned int cap);
void net_tcp_close(void);
int net_selftest(void);          /* 0 = UDP + TCP tamam */

#endif
