/*
 *  STREXTRA.H
 *
 *  Written on 30-Jul-90 by jim nutt.  Changes on 10-Jul-94 by John Dennis,
 *  Paul Edwards and Andrew Clarke.  Released to the public domain.
 *
 *  A few string handling routines for Msged.
 */

#ifndef STREXTRA_H_INCLUDED
#define STREXTRA_H_INCLUDED

#include <stddef.h>

int strncmpi(const char *s, const char *t, size_t n);
void strdel(char *l, int x);
int stricmp(const char *s, const char *t);
char *strdup(const char *s);
#ifndef __IBMC__
int memicmp(const void *s1, const void *s2, size_t n);
#else
int memicmp(void *s1, void *s2, size_t n);
#endif
char *strlwr(char *s);
char *strupr(char *s);
#ifndef PACIFIC
const char *stristr(const char *s1, const char *s2);
#endif
#define strend(str)  ((str) + strlen(str) - 1)

#endif
