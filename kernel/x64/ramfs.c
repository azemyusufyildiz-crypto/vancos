/* VancOs x64 RAM dosya sistemi: kernel.elf icine paketlenen uzantisiz
   dosyalar, C tarafinda isimli bir dizin gibi sunulur. Disk/yigIN yok;
   ama exec ve dosya syscall'leri artik gomulu sembolleri degil RAM fs'i
   kullanir. */

#include "ramfs.h"

extern unsigned char _binary_aphello_start[], _binary_aphello_end[];
extern unsigned char _binary_usertcp_start[], _binary_usertcp_end[];
extern unsigned char _binary_userprog_start[], _binary_userprog_end[];
extern unsigned char _binary_userprog2_start[], _binary_userprog2_end[];
extern unsigned char _binary_userbad_start[], _binary_userbad_end[];
extern unsigned char _binary_userdisk_start[], _binary_userdisk_end[];
extern unsigned char _binary_banner_txt_start[], _binary_banner_txt_end[];

static struct ramfs_file files[RAMFS_MAX_FILES];
static unsigned int file_count;

static void add(const char *name, const unsigned char *start,
                const unsigned char *end)
{
    unsigned int n = 0;

    if (file_count >= RAMFS_MAX_FILES)
    {
        return;
    }
    while (name[n] != '\0' && n < RAMFS_NAME_MAX - 1)
    {
        files[file_count].name[n] = name[n];
        n++;
    }
    files[file_count].name[n] = '\0';
    files[file_count].data = start;
    files[file_count].size = (unsigned long)(end - start);
    file_count++;
}

void ramfs_init(void)
{
    add("aphello", _binary_aphello_start, _binary_aphello_end);
    add("usertcp", _binary_usertcp_start, _binary_usertcp_end);
    add("userprog", _binary_userprog_start, _binary_userprog_end);
    add("userprog2", _binary_userprog2_start, _binary_userprog2_end);
    add("userbad", _binary_userbad_start, _binary_userbad_end);
    add("userdisk", _binary_userdisk_start, _binary_userdisk_end);
    add("banner", _binary_banner_txt_start, _binary_banner_txt_end);
}

unsigned int ramfs_count(void)
{
    return file_count;
}

int ramfs_lookup(const char *name, unsigned long len, unsigned int *idx)
{
    unsigned int i;

    for (i = 0; i < file_count; i++)
    {
        unsigned long j = 0;
        while (j < len && files[i].name[j] != '\0' &&
               name[j] == files[i].name[j])
        {
            j++;
        }
        if (j == len && files[i].name[j] == '\0')
        {
            *idx = i;
            return 0;
        }
    }
    return -1;
}

unsigned long ramfs_size(unsigned int idx)
{
    return idx < file_count ? files[idx].size : 0;
}

const unsigned char *ramfs_data(unsigned int idx)
{
    return idx < file_count ? files[idx].data : 0;
}
