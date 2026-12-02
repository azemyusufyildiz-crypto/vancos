#ifndef VANCOS_ARM64_SYSCALL_H
#define VANCOS_ARM64_SYSCALL_H

#include "trap.h"

/* VancOs ARM64 syscall ABI (SVC #0, arguments x0-x3, return x0). */
#define SYS_WRITE   0UL   /* x1=fd, x2=buf, x3=len */
#define SYS_EXIT    1UL   /* x1=status */
#define SYS_GETPID  2UL
#define SYS_YIELD   3UL
#define SYS_SLEEP   4UL   /* x1=milliseconds */
#define SYS_MEMINFO 5UL   /* kernel-only diagnostic */
#define SYS_OPEN    6UL   /* x1=path, x2=flags */
#define SYS_CLOSE   7UL   /* x1=fd */
#define SYS_READ    8UL   /* x1=fd, x2=buf, x3=len */

unsigned long syscall_dispatch(unsigned long n, unsigned long a0,
                               unsigned long a1, unsigned long a2,
                               unsigned long a3, trap_frame_t *tf);
void syscall_init(void);
void cmd_syscall_test(void);

#endif
