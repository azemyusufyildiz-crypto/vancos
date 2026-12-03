#ifndef VANCOS_ARM64_MMU_H
#define VANCOS_ARM64_MMU_H

#include "lib.h"

#define MMU_PAGE_SIZE 4096UL
#define MMU_USER_VA_BASE 0x10000000UL
#define MMU_USER_VA_SPAN 0x00200000UL
#define MMU_USER_PAGES   (MMU_USER_VA_SPAN / MMU_PAGE_SIZE)

/* Stage 02 heap/mmap window: ELF image starts at VA_BASE, stack is the last
 * page of the span. brk grows up from BRK_BASE; mmap allocates top-down. */
#define MMU_USER_BRK_BASE  (MMU_USER_VA_BASE + 0x00100000UL)
#define MMU_USER_MMAP_BASE MMU_USER_BRK_BASE
#define MMU_USER_MMAP_END  (MMU_USER_VA_BASE + 0x001FF000UL)

typedef struct __attribute__((aligned(16))) {
    unsigned long *l0;
    unsigned long *l1;
    unsigned long *l2;
    unsigned long *l3;
    unsigned int asid;
    unsigned int mapped;
    unsigned long brk;
    int active;
} mmu_as_t;

typedef struct {
    unsigned long sctlr;
    unsigned long mair;
    unsigned long tcr;
    unsigned long ttbr0;
    unsigned int user_mapped;
    unsigned int user_max;
    unsigned int asid;
} mmu_info_t;

void mmu_init(void);
void mmu_cpu_init(void);
void mmu_sync_for_smp(void);
mmu_as_t *mmu_kernel_as(void);
mmu_as_t *mmu_current_as(void);
int mmu_as_create(mmu_as_t *as, unsigned int asid);
void mmu_as_destroy(mmu_as_t *as);
int mmu_as_map(mmu_as_t *as, unsigned long va, unsigned long pa, int writable, int executable);
int mmu_as_unmap(mmu_as_t *as, unsigned long va);
int mmu_as_clone(mmu_as_t *dst, const mmu_as_t *src);
int mmu_as_take_page(mmu_as_t *as, unsigned long va, unsigned long *pa_out);
int mmu_as_present(mmu_as_t *as, unsigned long va);
int mmu_as_user_addr_valid(mmu_as_t *as, unsigned long va, unsigned long len, int write);
void mmu_as_switch(mmu_as_t *as);
unsigned int mmu_asid_in_use(void);
unsigned int mmu_asid_generation(void);
unsigned int mmu_asid_live(void);

/* Compatibility wrappers operating on current address space. */
int mmu_map_user_page(unsigned long va, unsigned long pa, int writable, int executable);
int mmu_unmap_user_page(unsigned long va);
int mmu_user_page_present(unsigned long va);
int mmu_user_addr_valid(unsigned long va, unsigned long len, int write);
void mmu_get_info(mmu_info_t *out);
void cmd_mmu(void);

#endif
