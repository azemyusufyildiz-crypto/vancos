#ifndef VANCOS_X64_RAMFS_H
#define VANCOS_X64_RAMFS_H

#define RAMFS_NAME_MAX 16
#define RAMFS_MAX_FILES 7

struct ramfs_file
{
    char name[RAMFS_NAME_MAX];
    unsigned long size;
    const unsigned char *data;
};

void ramfs_init(void);
unsigned int ramfs_count(void);
int ramfs_lookup(const char *name, unsigned long len, unsigned int *idx);
unsigned long ramfs_size(unsigned int idx);
const unsigned char *ramfs_data(unsigned int idx);

#endif
