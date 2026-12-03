#ifndef VANCOS_ARM64_VIRTIO_RNG_H
#define VANCOS_ARM64_VIRTIO_RNG_H
int virtio_rng_init(void);
int virtio_rng_read(void *buf, unsigned int len);
int virtio_rng_recover(void);
void cmd_rng(void);
#endif
