#ifndef VANCOS_X64_NET_H
#define VANCOS_X64_NET_H

/* PCI config alanı + ISA NE2000 ( RTL8029 ) + ARP/IPv4/UDP.
   QEMU: -netdev user,id=n1,hostfwd=udp::9999-:9999
         -device ne2k_isa,netdev=n1,iobase=0x300,irq=10 */

int net_init(void);              /* 0 = NIC hazır */
int pci_device_count(void);      /* PCI taramasında bulunan aygıt sayısı */
void net_irq(void);              /* IRQ10 bayrağı */
void net_send_udp(const unsigned char ip[4], unsigned short port,
                  const char *payload, unsigned int len);
int net_wait_udp(char *buf, unsigned int cap, unsigned int timeout_ms);
int net_selftest(void);          /* 0 = ping/pong tamam */

#endif
