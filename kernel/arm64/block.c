#include "block.h"
#include "lib.h"

#define MAX_BLOCK 4
static block_dev_t *devs[MAX_BLOCK];
static int dev_count;

void block_init(void)
{
    for(int i=0;i<MAX_BLOCK;i++) devs[i]=0;
    dev_count=0;
}

int block_register(block_dev_t *dev)
{
    if(!dev || !dev->name || !dev->read_sector) return -1;
    if(dev_count >= MAX_BLOCK) return -2;
    devs[dev_count++] = dev;
    return 0;
}

block_dev_t *block_find(const char *name)
{
    if(!name) return 0;
    for(int i=0;i<dev_count;i++) if(devs[i] && kstrcmp(devs[i]->name, name)==0) return devs[i];
    return 0;
}

block_dev_t *block_first(void)
{
    return dev_count>0 ? devs[0] : 0;
}

int block_read(block_dev_t *dev, unsigned long sector, unsigned int count, void *buf)
{
    if(!dev || !buf) return -1;
    unsigned char *p = (unsigned char*)buf;
    for(unsigned int i=0;i<count;i++) {
        int r = dev->read_sector(dev, sector + i, p + i * dev->sector_size);
        if(r != 0) return r;
    }
    return 0;
}

int block_write(block_dev_t *dev, unsigned long sector, unsigned int count, const void *buf)
{
    if(!dev || !buf || !dev->write_sector) return -1;
    const unsigned char *p = (const unsigned char*)buf;
    for(unsigned int i=0;i<count;i++) {
        int r = dev->write_sector(dev, sector + i, p + i * dev->sector_size);
        if(r != 0) return r;
    }
    return 0;
}
