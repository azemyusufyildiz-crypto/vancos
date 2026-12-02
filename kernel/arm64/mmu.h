#ifndef VANCOS_ARM64_MMU_H
#define VANCOS_ARM64_MMU_H

#define MMU_PAGE_SIZE 4096UL

typedef struct {
    unsigned long sctlr;
    unsigned long mair;
    unsigned long tcr;
    unsigned long ttbr0;
    unsigned int user_mapped;
    unsigned int user_max;
} mmu_info_t;

void mmu_init(void);
int mmu_map_user_page(unsigned long va, unsigned long pa, int writable, int executable);
int mmu_unmap_user_page(unsigned long va);
int mmu_user_page_present(unsigned long va);
int mmu_user_addr_valid(unsigned long va, unsigned long len, int write);
void mmu_get_info(mmu_info_t *out);
void cmd_mmu(void);

#endif
