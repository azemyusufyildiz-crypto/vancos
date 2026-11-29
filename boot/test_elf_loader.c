/* Host testi: boot/elf64.c'yi gercek AArch64 ELF (generic/bios) uzerinde
   calistirir. UEFI donanimina ihtiyac yok; ayni kaynak kod test edilir. */

#include "elf64.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct mem_ctx
{
    unsigned char *data;
    unsigned long size;
};

static int mem_read(void *ctx, unsigned long long off, void *buf,
                    unsigned long len)
{
    struct mem_ctx *m = (struct mem_ctx *)ctx;
    if (off > m->size || len > m->size - off)
    {
        return -1;
    }
    memcpy(buf, m->data + off, len);
    return 0;
}

static void *host_alloc(unsigned long size, unsigned long align)
{
    void *p;
    (void)align;
    p = malloc(size);
    return p;
}

static void host_free(void *p)
{
    free(p);
}

static unsigned long long rd64(const unsigned char *p)
{
    unsigned long long v = 0;
    unsigned int i;
    for (i = 0; i < 8; i++)
    {
        v |= (unsigned long long)p[i] << (i * 8);
    }
    return v;
}

static unsigned short rd16(const unsigned char *p)
{
    return (unsigned short)(p[0] | ((unsigned short)p[1] << 8));
}

static unsigned int rd32(const unsigned char *p)
{
    return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
           ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "../generic/bios";
    struct mem_ctx mem;
    struct uca_elf_io io;
    struct uca_elf_image img;
    FILE *f;
    unsigned char hdr[64];
    unsigned long long entry, lo = ~0ULL;
    unsigned short phnum;
    unsigned char *base;
    int i, rc;

    f = fopen(path, "rb");
    if (f == NULL)
    {
        fprintf(stderr, "test_elf_loader: %s acilamadi\n", path);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    mem.size = (unsigned long)ftell(f);
    fseek(f, 0, SEEK_SET);
    mem.data = (unsigned char *)malloc(mem.size);
    if (mem.data == NULL || fread(mem.data, 1, mem.size, f) != mem.size)
    {
        fprintf(stderr, "test_elf_loader: dosya okunamadi\n");
        return 1;
    }
    fclose(f);

    memcpy(hdr, mem.data, 64);
    entry = rd64(hdr + 24);
    phnum = rd16(hdr + 56);
    for (i = 0; i < phnum; i++)
    {
        const unsigned char *ph = mem.data + rd64(hdr + 32) + i * 56;
        unsigned long long v = rd64(ph + 16);
        if (rd32(ph) == 1 && rd64(ph + 40) != 0 && v < lo)
        {
            lo = v;
        }
    }

    io.read_at = mem_read;
    io.ctx = &mem;
    io.alloc = host_alloc;
    io.free = host_free;

    rc = uca_elf64_load(&io, &img);
    if (rc != 0)
    {
        fprintf(stderr, "test_elf_loader: yukleme hatasi %d\n", rc);
        return 1;
    }
    base = (unsigned char *)img.base;
    if ((unsigned long long)img.entry != (unsigned long long)base + entry - lo)
    {
        fprintf(stderr, "test_elf_loader: entry yanlis base=%p got=%p want=%llx entry=%llx lo=%llx\n",
                (void *)base, img.entry,
                (unsigned long long)base + entry - lo, entry, lo);
        return 1;
    }
    if (memcmp(base, mem.data, 4) != 0)
    {
        fprintf(stderr, "test_elf_loader: segment kopyasi yanlis\n");
        return 1;
    }
    /* Son PT_LOAD'in bss kismi sifirlanmis olmali. */
    {
        const unsigned char *ph = mem.data + rd64(hdr + 32) +
                                  (phnum - 1) * 56;
        unsigned long long off = rd64(ph + 16) - lo + rd64(ph + 40) - 1;
        if (rd32(ph) == 1 && off < img.size && base[off] != 0)
        {
            fprintf(stderr, "test_elf_loader: bss sifirlanmamis\n");
            return 1;
        }
    }

    /* Negatif testler: bozuk ELF mutlaka reddedilmeli. */
    mem.data[1] = 'X';
    if (uca_elf64_load(&io, &img) == 0)
    {
        fprintf(stderr, "test_elf_loader: bozuk magic kabul edildi\n");
        return 1;
    }
    mem.data[1] = 'E';
    mem.data[18] = 62;            /* e_machine = x86_64 */
    mem.data[19] = 0;
    if (uca_elf64_load(&io, &img) == 0)
    {
        fprintf(stderr, "test_elf_loader: x86_64 ELF kabul edildi\n");
        return 1;
    }
    mem.data[18] = hdr[18];       /* geri: 183 (EM_AARCH64) */
    mem.data[19] = hdr[19];
    mem.data[16] = 3;             /* e_type = ET_DYN */
    mem.data[17] = 0;
    if (uca_elf64_load(&io, &img) == 0)
    {
        fprintf(stderr, "test_elf_loader: ET_DYN kabul edildi\n");
        return 1;
    }

    free(base);
    free(mem.data);
    printf("elf64: ET_EXEC/AArch64 yukleme + bss + red testleri OK\n");
    return 0;
}
