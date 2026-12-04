#ifndef VANCOS_ARM64_BLOCK_H
#define VANCOS_ARM64_BLOCK_H

#include "lib.h"

typedef struct block_dev {
    const char *name;
    unsigned int sector_size;
    unsigned long sector_count; /* 0 = unknown */
    int (*read_sector)(struct block_dev *dev, unsigned long sector, void *buf);
    int (*write_sector)(struct block_dev *dev, unsigned long sector, const void *buf);
    void *priv;
} block_dev_t;

void block_init(void);
int block_register(block_dev_t *dev);
block_dev_t *block_find(const char *name);
block_dev_t *block_first(void);
int block_read(block_dev_t *dev, unsigned long sector, unsigned int count, void *buf);
int block_write(block_dev_t *dev, unsigned long sector, unsigned int count, const void *buf);

#endif
