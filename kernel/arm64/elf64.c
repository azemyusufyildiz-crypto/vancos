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

/* The loader maps into an explicit address space and never touches TTBR0
 * itself. That keeps it safe against timer preemption: current_as may change
 * while we load, but the AS we are building does not. */
static inline unsigned long irq_save(void)
{
    unsigned long daif;
    __asm__ volatile("mrs %0, daif" : "=r"(daif));
    __asm__ volatile("msr daifset, #2" ::: "memory");
    return daif;
}
static inline void irq_restore(unsigned long daif)
{
    __asm__ volatile("msr daif, %0" :: "r"(daif) : "memory");
}

static void clean_dcache_page(void *pg)
{
    for(unsigned long off=0; off<4096; off+=64)
        __asm__ volatile("dc cvau, %0" :: "r"((unsigned long)((char*)pg + off)) : "memory");
    __asm__ volatile("dsb ish" ::: "memory");
}

/* Strict W^X policy: a segment that requests both write and execute is
 * rejected as a malformed/untrusted image instead of silently dropping the
 * execute permission. This keeps the loader behaviour predictable: a PT_LOAD
 * with PF_W|PF_X never reaches the mapping stage. */
static int load_segment(mmu_as_t *as, unsigned long va, const char *data,
                        unsigned long filesz, unsigned long memsz, unsigned int flags)
{
    if(!as || !as->active) return -1;
    if(memsz < filesz) return -1;
    if(va < USER_L3_VA_BASE) return -1;
    unsigned long endva;
    if(__builtin_add_overflow(va, memsz, &endva)) return -1;
    if(endva > USER_L3_VA_BASE + USER_L3_VA_SPAN) return -1;
    if((flags & PF_W) && (flags & PF_X)) return -6; /* strict W^X: reject RWX */
    int writable = (flags & PF_W) != 0;
    int executable = (flags & PF_X) != 0;

    unsigned long start = va & ~0xFFFUL;
    unsigned long end = (endva + 0xFFFUL) & ~0xFFFUL;
    for(unsigned long page=start; page<end; page+=4096UL) {
        if(mmu_as_present(as, page)) return -5; /* overlap/re-map not allowed in stage01 */
        void *pg = pmm_alloc_page();
        if(!pg) return -2;
        kmemset(pg, 0, 4096);
        if(mmu_as_map(as, page, (unsigned long)pg, 1, 0) != 0) { pmm_free_page(pg); return -3; }

        unsigned long seg_lo = va, seg_hi = va + filesz;
        unsigned long page_lo = page, page_hi = page + 4096UL;
        unsigned long lo = seg_lo > page_lo ? seg_lo : page_lo;
        unsigned long hi = seg_hi < page_hi ? seg_hi : page_hi;
        if(hi > lo) kmemcpy((char*)pg + (lo - page), data + (lo - va), hi - lo);

        /* Cache maintenance uses the kernel identity alias of the fresh page,
         * which is mapped in every address space. */
        clean_dcache_page(pg);
        if(mmu_as_map(as, page, (unsigned long)pg, writable, executable) != 0) {
            pmm_free_page(pg);
            return -4;
        }
    }
    return 0;
}

/* Validate and load an ELF image into an explicit address space. The caller
 * owns `as`: on failure it must destroy it. On success the stack page is
 * mapped in the AS and the entry/stack VA are set. */
static int elf_load_into(mmu_as_t *as, const char *path, unsigned long *entry_out,
                         void **stack_pa_out, unsigned long *sp_out,
                         const char *tag)
{
    if(!as || !as->active) { kprintf("%s: bad AS\n", tag); return -1; }
    fs_node_t *n = fs_resolve(path);
    if(!n || n->type != FS_FILE) { kprintf("%s: not found\n", tag); return -1; }
    if(n->size < (int)sizeof(Elf64_Ehdr)) { kprintf("%s: too small\n", tag); return -2; }
    const Elf64_Ehdr *eh = (const Elf64_Ehdr*)n->data;
    if(eh->e_ident[0]!=0x7f || eh->e_ident[1]!='E' || eh->e_ident[2]!='L' || eh->e_ident[3]!='F') { kprintf("%s: bad magic\n", tag); return -3; }
    if(eh->e_ident[4]!=2) { kprintf("%s: not ELF64\n", tag); return -4; }
    if(eh->e_ident[5]!=1) { kprintf("%s: not little-endian\n", tag); return -4; }
    if(eh->e_ident[6]!=1) { kprintf("%s: bad ELF version\n", tag); return -4; }
    if(eh->e_version != 1) { kprintf("%s: bad e_version\n", tag); return -4; }
    if(eh->e_machine != EM_AARCH64) { kprintf("%s: not aarch64\n", tag); return -5; }
    if(eh->e_type != ET_EXEC) { kprintf("%s: only static ET_EXEC supported\n", tag); return -6; }
    if(eh->e_phentsize != sizeof(Elf64_Phdr) || eh->e_phnum == 0 || eh->e_phnum > ELF_MAX_PHNUM) { kprintf("%s: bad phdr table\n", tag); return -7; }
    unsigned long phend;
    if(__builtin_add_overflow(eh->e_phoff, (unsigned long)eh->e_phnum * eh->e_phentsize, &phend) || phend > (unsigned long)n->size) { kprintf("%s: phdr OOB\n", tag); return -8; }
    if(eh->e_entry < USER_L3_VA_BASE || eh->e_entry >= USER_L3_VA_BASE + USER_L3_VA_SPAN) { kprintf("%s: bad entry\n", tag); return -9; }
    if(eh->e_entry & 3UL) { kprintf("%s: unaligned entry\n", tag); return -9; }

    int have_load = 0;
    int entry_in_exec = 0;
    for(unsigned short i=0;i<eh->e_phnum;i++) {
        const Elf64_Phdr *ph = (const Elf64_Phdr*)(n->data + eh->e_phoff + i*eh->e_phentsize);
        if(ph->p_type != PT_LOAD) continue;
        have_load = 1;
        if(ph->p_filesz > ph->p_memsz) { kprintf("%s: bad filesz\n", tag); return -10; }
        unsigned long segend;
        if(__builtin_add_overflow(ph->p_offset, ph->p_filesz, &segend) || segend > (unsigned long)n->size) { kprintf("%s: seg OOB\n", tag); return -11; }
        if(ph->p_align > 1 && (ph->p_vaddr % ph->p_align) != (ph->p_offset % ph->p_align)) { kprintf("%s: bad align\n", tag); return -12; }
        /* The entry point must be file-backed code inside an executable
         * PT_LOAD segment. Checking only the user VA window is not enough:
         * an entry in BSS, data, or a non-executable segment must be refused
         * before any page is mapped. */
        if((ph->p_flags & PF_X) &&
           eh->e_entry >= ph->p_vaddr &&
           eh->e_entry < ph->p_vaddr + ph->p_filesz)
            entry_in_exec = 1;
        int sr = load_segment(as, ph->p_vaddr, n->data + ph->p_offset, ph->p_filesz, ph->p_memsz, ph->p_flags);
        if(sr != 0) {
            kprintf("%s: load failed seg %u (%d)\n", tag, i, sr);
            return (sr == -6) ? -20 : -13; /* -20: RWX segment rejected */
        }
    }
    if(!have_load) { kprintf("%s: no PT_LOAD\n", tag); return -14; }
    if(!entry_in_exec) { kprintf("%s: entry not in executable PT_LOAD\n", tag); return -21; }

    unsigned long stack_page = USER_L3_VA_BASE + USER_L3_VA_SPAN - 0x1000UL;
    if(mmu_as_present(as, stack_page)) { kprintf("%s: stack overlaps\n", tag); return -15; }
    void *stack_pa = pmm_alloc_page();
    if(!stack_pa) { kprintf("%s: stack alloc failed\n", tag); return -16; }
    kmemset(stack_pa, 0, 4096);
    if(mmu_as_map(as, stack_page, (unsigned long)stack_pa, 1, 0) != 0) { pmm_free_page(stack_pa); return -17; }
    clean_dcache_page(stack_pa);

    /* All new code/data is visible; flush stale instruction lines once. */
    __asm__ volatile("dsb ish\n\tic iallu\n\tdsb ish\n\tisb" ::: "memory");

    if(entry_out) *entry_out = eh->e_entry;
    if(stack_pa_out) *stack_pa_out = stack_pa;
    if(sp_out) *sp_out = stack_page + 0xFF0UL;
    return 0;
}

int elf64_exec_ramfs(const char *path)
{
    /* Build the new address space without switching TTBR0. The kernel
     * identity map makes the fresh pages writable from here even if a timer
     * interrupt schedules another task midway through the load. */
    mmu_as_t as;
    kmemset(&as, 0, sizeof(as));
    if(mmu_as_create(&as, 0) != 0) { kprintf("execelf: AS alloc failed\n"); return -19; }

    unsigned long entry = 0, sp = 0;
    void *stack_pa = 0;
    int rc = elf_load_into(&as, path, &entry, &stack_pa, &sp, "execelf");
    if(rc != 0) { mmu_as_destroy(&as); return rc; }

    kprintf("execelf: entry=%lx (stage02: static ET_EXEC, W^X, per-process TTBR0/ASID, no argv/env)\n", entry);
    int id = sched_spawn_user_elf(path, entry, &as, stack_pa, sp);
    if(id < 0) {
        mmu_as_destroy(&as);
        kprintf("execelf: spawn failed\n");
        return -18;
    }
    kprintf("execelf: spawned pid=%d\n", id);
    return id;
}

/* Replace the current task's image in place (SYS_EXEC). The caller must pass a
 * kernel-resident path: the old user AS is destroyed before the new image
 * starts, so a user pointer would no longer be readable. */
int elf64_exec_replace(const char *path, trap_frame_t *tf)
{
    mmu_as_t *old = mmu_current_as();
    if(!tf || !old || !old->active || old == mmu_kernel_as()) return -1;

    mmu_as_t new_as;
    kmemset(&new_as, 0, sizeof(new_as));
    if(mmu_as_create(&new_as, 0) != 0) { kprintf("exec: AS alloc failed\n"); return -2; }

    unsigned long entry = 0, sp = 0;
    int rc = elf_load_into(&new_as, path, &entry, 0, &sp, "exec");
    if(rc != 0) { mmu_as_destroy(&new_as); return rc; }

    /* Commit point: destroy the old AS and publish the new one with
     * interrupts masked so the scheduler cannot resume us on freed tables. */
    unsigned long flags = irq_save();
    mmu_as_switch(mmu_kernel_as());
    mmu_as_destroy(old);
    *old = new_as;
    mmu_as_switch(old);

    kmemset(tf->x, 0, sizeof(tf->x));
    tf->elr = entry;
    tf->spsr = 0;          /* EL0t */
    tf->sp_el0 = sp;
    irq_restore(flags);

    kprintf("exec: pid=%d entry=%lx (in-place, no argv/env)\n", sched_current_id(), entry);
    return 0;
}

void cmd_execelf(const char *path)
{
    if(!path || !*path) { kprintf("usage: execelf /path\n"); return; }
    elf64_exec_ramfs(path);
}
