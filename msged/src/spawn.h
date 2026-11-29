/*
 *  SPAWN.H
 *
 *  Released to the public domain.
 *
 *  Prototypes for SPAWN.ASM.
 */

#ifndef SPAWN_H_INCLUDED
#define SPAWN_H_INCLUDED

#if defined(MSDOS) && defined(__WATCOMC__)
#define DOSPREF cdecl
#else
#define DOSPREF
#endif

int DOSPREF do_spawn(int swapping, char *execfname, char *cmdtail,
                     unsigned envlen, char *envp);
int DOSPREF prep_swap(unsigned method, char *swapfname);

#endif
