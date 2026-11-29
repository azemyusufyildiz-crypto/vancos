#ifndef VANCOS_BOOT_ELF64_H
#define VANCOS_BOOT_ELF64_H

/* UEFI tarafinda kullanilan最小 ELF64 yukleyici. Harici header yok;
   UEFI ve host testi ayni kodu kullanir. */

#define UCA_ELFCLASS64   2
#define UCA_ELFDATA2LSB  1
#define UCA_ET_EXEC      2
#define UCA_EM_AARCH64   183
#define UCA_EM_X86_64     62
/* Varsayilan AArch64; x64 UEFI derlemesi -DUCA_ELF_MACHINE=62 kullanir. */
#ifndef UCA_ELF_MACHINE
#define UCA_ELF_MACHINE  UCA_EM_AARCH64
#endif
#define UCA_PT_LOAD      1
#define UCA_EHDR_SIZE    64
#define UCA_PHDR_SIZE    56

struct uca_ehdr
{
    unsigned char e_ident[16];
    unsigned short e_type;
    unsigned short e_machine;
    unsigned int e_version;
    unsigned long long e_entry;
    unsigned long long e_phoff;
    unsigned long long e_shoff;
    unsigned int e_flags;
    unsigned short e_ehsize;
    unsigned short e_phentsize;
    unsigned short e_phnum;
    unsigned short e_shentsize;
    unsigned short e_shnum;
    unsigned short e_shstrndx;
} __attribute__((packed));

struct uca_phdr
{
    unsigned int p_type;
    unsigned int p_flags;
    unsigned long long p_offset;
    unsigned long long p_vaddr;
    unsigned long long p_paddr;
    unsigned long long p_filesz;
    unsigned long long p_memsz;
    unsigned long long p_align;
} __attribute__((packed));

struct uca_elf_io
{
    int (*read_at)(void *ctx, unsigned long long off, void *buf,
                   unsigned long len);
    void *ctx;
    void *(*alloc)(unsigned long size, unsigned long align);
    void (*free)(void *p);
};

struct uca_elf_image
{
    void *base;
    unsigned long size;
    void *entry;
};

/* 0 = basarili, <0 = hatali ELF / IO / allocator.
   uca_elf64_load() segmentleri bos bir pool'a tasir (PIE payload).
   uca_elf64_load_fixed() segmentleri verilen fiziksel adrese, ELF'in
   kendi p_vaddr duzeninde yukler (ET_EXEC cekirdek; -fno-pie). */
int uca_elf64_load(const struct uca_elf_io *io, struct uca_elf_image *out);
int uca_elf64_load_fixed(const struct uca_elf_io *io,
                         struct uca_elf_image *out, void *dest);

#endif
