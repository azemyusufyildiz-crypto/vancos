#ifndef VANCOS_ARM64_VIRTIO_BLK_H
#define VANCOS_ARM64_VIRTIO_BLK_H
int virtio_blk_init(void);
int virtio_blk_read(unsigned long sector, void *buf, unsigned int count);
int virtio_blk_write(unsigned long sector, const void *buf, unsigned int count);
int virtio_blk_ready(void);
void cmd_blkread(const char *args);
#endif
