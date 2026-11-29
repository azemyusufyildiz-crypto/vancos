/*
 *  CRITICAL.H
 *
 *  Written by Matthew Parker and released to the public domain.
 *
 *  MS-DOS critical error handler for Msged.
 */

#ifndef CRITICAL_H_INCLUDED
#define CRITICAL_H_INCLUDED

#if defined(MSDOS) && defined(__WATCOMC__)
#define DOSPREF cdecl
#else
#define DOSPREF
#endif

void DOSPREF install24h(void);
void DOSPREF remove24h(void);

#endif
