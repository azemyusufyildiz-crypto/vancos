#ifndef VANCOS_ARM64_LIB_H
#define VANCOS_ARM64_LIB_H

typedef unsigned long size_t;
typedef unsigned long uintptr_t;
typedef unsigned int  uint32_t;
typedef unsigned long uint64_t;

size_t kstrlen(const char *s);
int kstrcmp(const char *a, const char *b);
int kstrncmp(const char *a, const char *b, size_t n);
int kstarts(const char *s, const char *p);
void *kmemset(void *d, int c, size_t n);
void *kmemcpy(void *d, const void *s, size_t n);
char *kstrcpy(char *d, const char *s);
void kputhex64(unsigned long v);
void kprintf(const char *fmt, ...);

#endif
