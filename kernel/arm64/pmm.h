#ifndef VANCOS_ARM64_PMM_H
#define VANCOS_ARM64_PMM_H

#include "lib.h"

#define PMM_PAGE_SIZE 4096UL

typedef struct {
    unsigned long base;
    unsigned long pages;
    unsigned long used;
    unsigned long free;
    unsigned long alloc_ok;
    unsigned long alloc_fail;
    unsigned long free_ok;
    unsigned long free_fail;
    unsigned long double_free;
    unsigned long invalid_free;
} pmm_stats_t;

void pmm_init(void);
void *pmm_alloc_page(void);
void *pmm_alloc_pages(unsigned long count);
int pmm_free_pages(void *p, unsigned long count);
int pmm_free_page(void *p);
int pmm_page_valid(void *p);
void pmm_get_stats(pmm_stats_t *out);
void cmd_pmm(void);

#endif
