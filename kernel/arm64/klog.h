#ifndef VANCOS_ARM64_KLOG_H
#define VANCOS_ARM64_KLOG_H
#include "lib.h"

void klog_init(void);
void klog_putc(char c);
void klog_puts(const char *s);
void klog_printf(const char *fmt, ...);
void cmd_dmesg(void);

#endif
