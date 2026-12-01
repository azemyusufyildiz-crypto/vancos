#ifndef VANCOS_ARM64_PMM_H
#define VANCOS_ARM64_PMM_H

#include "lib.h"

void pmm_init(void);
void *pmm_alloc_page(void);
void *pmm_alloc_pages(unsigned long count);
void pmm_free_pages(void *p, unsigned long count);
void pmm_free_page(void *p);
void cmd_pmm(void);

#endif
