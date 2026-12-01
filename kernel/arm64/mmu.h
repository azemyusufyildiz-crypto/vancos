#ifndef VANCOS_ARM64_MMU_H
#define VANCOS_ARM64_MMU_H

void mmu_init(void);
void mmu_map_user_page(unsigned long va, unsigned long pa, int writable, int executable);
void cmd_mmu(void);

#endif
