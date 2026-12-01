#ifndef VANCOS_ARM64_VIRTIO_NET_H
#define VANCOS_ARM64_VIRTIO_NET_H
int virtio_net_init(void);
int virtio_net_send(const char *data, unsigned int len);
void cmd_netinfo(void);
void cmd_netrx(void);
void cmd_netsend(const char *args);
#endif
