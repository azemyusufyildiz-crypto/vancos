#include "elf64.h"

/* UEFI icin kucuk ELF64 yukleyici: ET_EXEC / UCA_ELF_MACHINE / PT_LOAD.
   Segmentleri tek bir contiguous alana yukler, bss'i sifirlar ve
   girdi noktasini base goreli olarak dondurur. A/B ayni kaynak kodu kullanir.
   fixed != NULL ise alan caller tarafindan verilir ve entry mutlak
   e_entry olur; bu, -fno-pie ET_EXEC cekirdegi icin gereklidir. */

static int hdr_ok(const struct uca_ehdr *h)
{
    if (h->e_ident[0] != 0x7F || h->e_ident[1] != 'E' ||
        h->e_ident[2] != 'L' || h->e_ident[3] != 'F')
    {
        return 0;
    }
    if (h->e_ident[4] != UCA_ELFCLASS64 ||
        h->e_ident[5] != UCA_ELFDATA2LSB ||
        h->e_ident[6] != 1)
    {
        return 0;
    }
    if (h->e_type != UCA_ET_EXEC || h->e_machine != UCA_ELF_MACHINE ||
        h->e_phentsize != UCA_PHDR_SIZE || h->e_phnum == 0 ||
        h->e_phnum > 16)
    {
        return 0;
    }
    return 1;
}

static void zero_bytes(void *p, unsigned long n)
{
    unsigned char *b = (unsigned char *)p;
    unsigned long i;
    for (i = 0; i < n; i++)
    {
        b[i] = 0;
    }
}

static int load_common(const struct uca_elf_io *io, struct uca_elf_image *out,
                       void *fixed)
{
    unsigned char ehdr[UCA_EHDR_SIZE];
    struct uca_phdr ph[16];
    struct uca_ehdr *h = (struct uca_ehdr *)ehdr;
    unsigned long long lo = ~0ULL, hi = 0;
    unsigned long total, i;
    unsigned char *base;

    if (io == 0 || io->read_at == 0 || (fixed == 0 && io->alloc == 0) ||
        out == 0)
    {
        return -1;
    }
    out->base = 0;
    out->size = 0;
    out->entry = 0;

    if (io->read_at(io->ctx, 0, ehdr, UCA_EHDR_SIZE) != 0 || !hdr_ok(h))
    {
        return -2;
    }
    if (io->read_at(io->ctx, h->e_phoff, ph,
                    (unsigned long)h->e_phnum * UCA_PHDR_SIZE) != 0)
    {
        return -3;
    }

    for (i = 0; i < h->e_phnum; i++)
    {
        unsigned long long end;
        if (ph[i].p_type != UCA_PT_LOAD || ph[i].p_memsz == 0 ||
            ph[i].p_filesz > ph[i].p_memsz || ph[i].p_align > 65536)
        {
            continue;
        }
        end = ph[i].p_vaddr + ph[i].p_memsz;
        if (end < ph[i].p_vaddr)
        {
            return -4;                 /* tasma */
        }
        if (ph[i].p_vaddr < lo)
        {
            lo = ph[i].p_vaddr;
        }
        if (end > hi)
        {
            hi = end;
        }
    }
    if (lo == ~0ULL || hi <= lo || hi - lo > 0x4000000UL)
    {
        return -5;                 /* yuklenebilir segment yok / cok buyuk */
    }
    if (h->e_entry < lo || h->e_entry >= hi)
    {
        return -6;
    }
    if (fixed != 0 && (unsigned long long)fixed != lo)
    {
        return -10;                /* fixed adres ELF'in ilk vaddr'i degil */
    }

    total = (unsigned long)(hi - lo);
    base = fixed ? (unsigned char *)fixed : (unsigned char *)io->alloc(total, 8);
    if (base == 0)
    {
        return -7;
    }
    zero_bytes(base, total);

    for (i = 0; i < h->e_phnum; i++)
    {
        unsigned long off;
        if (ph[i].p_type != UCA_PT_LOAD || ph[i].p_memsz == 0 ||
            ph[i].p_filesz > ph[i].p_memsz || ph[i].p_align > 65536)
        {
            continue;
        }
        off = (unsigned long)(ph[i].p_vaddr - lo);
        if (off > total || ph[i].p_memsz > total - off)
        {
            if (fixed == 0) { io->free(base); }
            return -8;
        }
        if (ph[i].p_filesz != 0 &&
            io->read_at(io->ctx, ph[i].p_offset, base + off,
                        (unsigned long)ph[i].p_filesz) != 0)
        {
            if (fixed == 0) { io->free(base); }
            return -9;
        }
        zero_bytes(base + off + (unsigned long)ph[i].p_filesz,
                   (unsigned long)(ph[i].p_memsz - ph[i].p_filesz));
    }

    out->base = base;
    out->size = total;
    out->entry = fixed ? (void *)(unsigned long long)h->e_entry
                       : (void *)(base + (unsigned long)(h->e_entry - lo));
    return 0;
}

int uca_elf64_load(const struct uca_elf_io *io, struct uca_elf_image *out)
{
    return load_common(io, out, 0);
}

int uca_elf64_load_fixed(const struct uca_elf_io *io,
                         struct uca_elf_image *out, void *dest)
{
    return load_common(io, out, dest);
}
