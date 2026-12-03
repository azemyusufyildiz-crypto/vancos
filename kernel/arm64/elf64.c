#include "elf64.h"
#include "fs.h"
#include "lib.h"
#include "mmu.h"
#include "sched.h"
#include "pmm.h"
#include "trap.h"

#define EI_NIDENT 16
#define ET_EXEC 2
#define EM_AARCH64 183
#define PT_LOAD 1
#define PF_X 1
#define PF_W 2
#define PF_R 4

typedef struct {
    unsigned char e_ident[EI_NIDENT];
    unsigned short e_type, e_machine;
    unsigned int e_version;
    unsigned long e_entry, e_phoff, e_shoff;
    unsigned int e_flags;
    unsigned short e_ehsize, e_phentsize, e_phnum;
    unsigned short e_shentsize, e_shnum, e_shstrndx;
} __attribute__((packed)) Elf64_Ehdr;

typedef struct {
    unsigned int p_type, p_flags;
    unsigned long p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
} __attribute__((packed)) Elf64_Phdr;

#define USER_L3_VA_BASE MMU_USER_VA_BASE
#define USER_L3_VA_SPAN MMU_USER_VA_SPAN
#define ELF_MAX_PHNUM 16

static inline void flush_code_page(void *p)
{
    __asm__ volatile("dc civac, %0\n\t" "ic ivau, %0\n\t" "dsb sy\n\t" "isb" :: "r"(p) : "memory");
}

static int load_segment(unsigned long va, const char *data, unsigned long filesz, unsigned long memsz,
                        unsigned int flags)
{
    if(memsz < filesz) return -1;
    if(va < USER_L3_VA_BASE) return -1;
    unsigned long endva;
    if(__builtin_add_overflow(va, memsz, &endva)) return -1;
    if(endva > USER_L3_VA_BASE + USER_L3_VA_SPAN) return -1;
    int writable = (flags & PF_W) != 0;
    int executable = (flags & PF_X) != 0;
    if(writable) executable = 0; /* W^X */

    unsigned long start = va & ~0xFFFUL;
    unsigned long end = (endva + 0xFFFUL) & ~0xFFFUL;
    for(unsigned long page=start; page<end; page+=4096UL) {
        if(mmu_user_page_present(page)) return -5; /* overlap/re-map not allowed in stage01 */
        void *pg = pmm_alloc_page();
        if(!pg) return -2;
        kmemset(pg, 0, 4096);
        if(mmu_map_user_page(page, (unsigned long)pg, 1, 0) != 0) { pmm_free_page(pg); return -3; }

        unsigned long seg_lo = va, seg_hi = va + filesz;
        unsigned long page_lo = page, page_hi = page + 4096UL;
        unsigned long lo = seg_lo > page_lo ? seg_lo : page_lo;
        unsigned long hi = seg_hi < page_hi ? seg_hi : page_hi;
        if(hi > lo) kmemcpy((char*)pg + (lo - page), data + (lo - va), hi - lo);

        for(unsigned long off=0; off<4096; off+=64) {
            __asm__ volatile("dc cvau, %0" :: "r"((unsigned long)page + off) : "memory");
            __asm__ volatile("dc cvau, %0" :: "r"((unsigned long)((char*)pg + off)) : "memory");
        }
        __asm__ volatile("dsb ish" ::: "memory");
        if(executable) for(unsigned long off=0; off<4096; off+=64) __asm__ volatile("ic ivau, %0" :: "r"((unsigned long)page + off) : "memory");
        __asm__ volatile("dsb ish\n\tisb" ::: "memory");
        if(mmu_map_user_page(page, (unsigned long)pg, writable, executable) != 0) { pmm_free_page(pg); return -4; }
    }
    return 0;
}

static void as_cleanup_and_restore(mmu_as_t *as, mmu_as_t *old)
{
    mmu_as_destroy(as);
    mmu_as_switch(old);
}

int elf64_exec_ramfs(const char *path)
{
    fs_node_t *n = fs_resolve(path);
    if(!n || n->type != FS_FILE) { kprintf("execelf: not found\n"); return -1; }
    if(n->size < (int)sizeof(Elf64_Ehdr)) { kprintf("execelf: too small\n"); return -2; }
    const Elf64_Ehdr *eh = (const Elf64_Ehdr*)n->data;
    if(eh->e_ident[0]!=0x7f || eh->e_ident[1]!='E' || eh->e_ident[2]!='L' || eh->e_ident[3]!='F') { kprintf("execelf: bad magic\n"); return -3; }
    if(eh->e_ident[4]!=2) { kprintf("execelf: not ELF64\n"); return -4; }
    if(eh->e_machine != EM_AARCH64) { kprintf("execelf: not aarch64\n"); return -5; }
    if(eh->e_type != ET_EXEC) { kprintf("execelf: only static ET_EXEC supported\n"); return -6; }
    if(eh->e_phentsize != sizeof(Elf64_Phdr) || eh->e_phnum == 0 || eh->e_phnum > ELF_MAX_PHNUM) { kprintf("execelf: bad phdr table\n"); return -7; }
    unsigned long phend;
    if(__builtin_add_overflow(eh->e_phoff, (unsigned long)eh->e_phnum * eh->e_phentsize, &phend) || phend > (unsigned long)n->size) { kprintf("execelf: phdr OOB\n"); return -8; }
    if(eh->e_entry < USER_L3_VA_BASE || eh->e_entry >= USER_L3_VA_BASE + USER_L3_VA_SPAN) { kprintf("execelf: bad entry\n"); return -9; }

    /* Create isolated process AS and load into it. */
    mmu_as_t as;
    kmemset(&as, 0, sizeof(as));
    /* Temporary ASID 254 for load; sched_spawn_user_elf will own it as task AS. */
    if(mmu_as_create(&as, 254) != 0) { kprintf("execelf: AS alloc failed\n"); return -19; }
    mmu_as_t *old_as = mmu_current_as();
    mmu_as_switch(&as);

    int have_load = 0;
    for(unsigned short i=0;i<eh->e_phnum;i++) {
        const Elf64_Phdr *ph = (const Elf64_Phdr*)(n->data + eh->e_phoff + i*eh->e_phentsize);
        if(ph->p_type != PT_LOAD) continue;
        have_load = 1;
        if(ph->p_filesz > ph->p_memsz) { as_cleanup_and_restore(&as, old_as); kprintf("execelf: bad filesz\n"); return -10; }
        unsigned long segend;
        if(__builtin_add_overflow(ph->p_offset, ph->p_filesz, &segend) || segend > (unsigned long)n->size) { as_cleanup_and_restore(&as, old_as); kprintf("execelf: seg OOB\n"); return -11; }
        if(ph->p_align > 1 && (ph->p_vaddr % ph->p_align) != (ph->p_offset % ph->p_align)) { as_cleanup_and_restore(&as, old_as); kprintf("execelf: bad align\n"); return -12; }
        if(load_segment(ph->p_vaddr, n->data + ph->p_offset, ph->p_filesz, ph->p_memsz, ph->p_flags) != 0) {
            as_cleanup_and_restore(&as, old_as); kprintf("execelf: load failed seg %u\n", i); return -13;
        }
    }
    if(!have_load) { as_cleanup_and_restore(&as, old_as); kprintf("execelf: no PT_LOAD\n"); return -14; }

    __asm__ volatile("ic iallu\n\t dsb sy\n\t isb" ::: "memory");
    unsigned long stack_page = USER_L3_VA_BASE + USER_L3_VA_SPAN - 0x1000UL;
    if(mmu_user_page_present(stack_page)) { as_cleanup_and_restore(&as, old_as); kprintf("execelf: stack overlaps\n"); return -15; }
    void *stack_pa = pmm_alloc_page();
    if(!stack_pa) { as_cleanup_and_restore(&as, old_as); kprintf("execelf: stack alloc failed\n"); return -16; }
    kmemset(stack_pa, 0, 4096);
    if(mmu_map_user_page(stack_page, (unsigned long)stack_pa, 1, 0) != 0) { pmm_free_page(stack_pa); as_cleanup_and_restore(&as, old_as); return -17; }

    kprintf("execelf: entry=%lx (stage02: static ET_EXEC, W^X, per-process TTBR0/ASID, no argv/env)\n", eh->e_entry);
    extern int sched_spawn_user_elf(const char *name, unsigned long entry, void *user_stack_pa, unsigned long user_sp);
    int id = sched_spawn_user_elf(path, eh->e_entry, stack_pa, stack_page + 0xFF0UL);
    if(id < 0) {
        as_cleanup_and_restore(&as, old_as);
        kprintf("execelf: spawn failed\n");
        return -18;
    }
    kprintf("execelf: spawned pid=%d\n", id);
    return id;
}



void cmd_execelf(const char *path)
{
    if(!path || !*path) { kprintf("usage: execelf /path\n"); return; }
    elf64_exec_ramfs(path);
}
