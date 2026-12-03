#ifndef VANCOS_ARM64_DIAG_H
#define VANCOS_ARM64_DIAG_H
void cmd_mem(const char *args);
void cmd_hexdump(const char *args);
void cmd_memtest(void);
void cmd_mmutest(void);
void cmd_mmaptest(void);
void cmd_elftest(void);
void cmd_fdt(void);
void cmd_asidtest(void);
#endif
