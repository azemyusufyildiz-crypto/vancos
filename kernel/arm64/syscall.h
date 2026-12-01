#ifndef VANCOS_ARM64_SYSCALL_H
#define VANCOS_ARM64_SYSCALL_H

#include "trap.h"

/* VancOs ARM64 syscall ABI (SVC #0, arguments x0-x3, return x0). */
#define SYS_WRITE  0UL   /* x0=buf, x1=len */
#define SYS_EXIT   1UL   /* x0=status */
#define SYS_GETPID 2UL
#define SYS_YIELD  3UL
#define SYS_SLEEP  4UL   /* x0=milliseconds */
#define SYS_MEMINFO 5UL  /* kernel-only diagnostic */

unsigned long syscall_dispatch(unsigned long n, unsigned long a0,
                               unsigned long a1, unsigned long a2,
                               unsigned long a3, trap_frame_t *tf);
void syscall_init(void);
void cmd_syscall_test(void);

#endif
