#ifndef VANCOS_ARM64_FDT_H
#define VANCOS_ARM64_FDT_H

/* Minimal flattened device-tree reader used before the MMU is enabled.
 * Only the first /memory reg pair and total DTB size are exposed. */
int fdt_available(void);
unsigned long fdt_base(void);
unsigned long fdt_total_size(void);
int fdt_memory_range(unsigned long *base, unsigned long *size);
unsigned long fdt_fwcfg_ram_size(void);
unsigned int fdt_fwcfg_debug(unsigned int sel);
int fdt_ram_range(unsigned long *base, unsigned long *size);

#endif
