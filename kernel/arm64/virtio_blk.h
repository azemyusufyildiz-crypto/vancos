#ifndef VANCOS_ARM64_VIRTIO_BLK_H
#define VANCOS_ARM64_VIRTIO_BLK_H
int virtio_blk_init(void);
int virtio_blk_read(unsigned long sector, void *buf, unsigned int count);
void cmd_blkread(const char *args);
#endif
