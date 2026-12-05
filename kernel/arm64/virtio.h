#ifndef VANCOS_ARM64_VIRTIO_H
#define VANCOS_ARM64_VIRTIO_H

#include "lib.h"

#define VIRTIO_MMIO_BASE   0x0a000000UL
#define VIRTIO_MMIO_STRIDE 0x200UL
#define VIRTIO_SLOTS       32

/* Device IDs */
#define VIRTIO_ID_NET  1
#define VIRTIO_ID_BLK  2
#define VIRTIO_ID_RNG  4
#define VIRTIO_ID_GPU  16
#define VIRTIO_ID_INPUT 18

/* Status bits */
#define VIRTIO_STATUS_ACK      1
#define VIRTIO_STATUS_DRIVER   2
#define VIRTIO_STATUS_FEAT_OK  4
#define VIRTIO_STATUS_DRIVER_OK 8

/* Feature bits */
#define VIRTIO_F_VERSION_1 32u   /* mandatory for modern (v2) transport */

/* Descriptor flags */
#define VQ_DESC_F_NEXT 1
#define VQ_DESC_F_WRITE 2

typedef struct {
    unsigned long base;
    unsigned int version; /* 1 = legacy, 2 = modern */
    unsigned int device;
    unsigned int slot;
    unsigned int irq;
} virtio_dev_t;

typedef struct {
    unsigned long addr;
    unsigned int len;
    unsigned short flags;
    unsigned short next;
} __attribute__((packed)) vq_desc_t;

typedef struct {
    unsigned short flags;
    unsigned short idx;
    unsigned short ring[8];
} __attribute__((packed)) vq_avail_t;

typedef struct {
    unsigned int id;
    unsigned int len;
} __attribute__((packed)) vq_used_elem_t;

typedef struct {
    unsigned short flags;
    unsigned short idx;
    vq_used_elem_t ring[8];
} __attribute__((packed)) vq_used_t;

#define VQ_SIZE 8

typedef struct {
    virtio_dev_t dev;
    unsigned int queue;
    volatile vq_desc_t *desc;
    volatile vq_avail_t *avail;
    volatile vq_used_t *used;
    unsigned short next_free;
    unsigned short last_used;
    unsigned long ring;
} virtqueue_t;

int virtio_find(unsigned int device_id, virtio_dev_t *out);
void virtio_dump(const virtio_dev_t *dev);

unsigned int virtio_read(const virtio_dev_t *dev, unsigned int off);
void virtio_write(const virtio_dev_t *dev, unsigned int off, unsigned int val);

/* Negotiates VIRTIO_F_VERSION_1 on modern (v2) devices; legacy accepts 0. */
int virtio_dev_init(virtio_dev_t *dev, unsigned int queue_count);
void virtio_dev_drv_ok(virtio_dev_t *dev);
int virtio_queue_setup(virtio_dev_t *dev, unsigned int queue,
                       virtqueue_t *vq);
int vq_add(virtqueue_t *vq, unsigned long *addrs, unsigned int *lens,
           unsigned short *flags, int n, unsigned int *len_out);
int virtio_queue_recover(virtqueue_t *vq);
int vq_wait(virtqueue_t *vq, unsigned int *len_out);
int vq_trywait(virtqueue_t *vq, unsigned int *len_out);
void vq_notify(virtqueue_t *vq, unsigned int queue);
unsigned int virtio_config_u32(const virtio_dev_t *dev, unsigned int off);
void virtio_irq(unsigned int id);
unsigned long virtio_irq_count(void);

#endif
