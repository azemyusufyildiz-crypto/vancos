#ifndef VANCOS_ARM64_SYSCALL_H
#define VANCOS_ARM64_SYSCALL_H

#include "trap.h"

/* VancOs ARM64 syscall ABI (SVC #0, x0=syscall, x1-x4=args, x0=return).
 * Errors return negative -ERRNO values. Stage 01: partial, single-core. */
#define SYS_WRITE   0UL   /* x1=fd, x2=buf, x3=len */
#define SYS_EXIT    1UL   /* x1=status */
#define SYS_GETPID  2UL
#define SYS_YIELD   3UL
#define SYS_SLEEP   4UL   /* x1=milliseconds */
#define SYS_MEMINFO 5UL   /* kernel-only diagnostic */
#define SYS_OPEN    6UL   /* x1=path, x2=flags */
#define SYS_CLOSE   7UL   /* x1=fd */
#define SYS_READ    8UL   /* x1=fd, x2=buf, x3=len */
#define SYS_MMAP    9UL   /* x1=hint, x2=len, x3=prot, x4=flags; anonymous only */
#define SYS_MUNMAP  10UL  /* x1=addr, x2=len */
#define SYS_BRK     11UL  /* x1=new brk, 0=query */
#define SYS_GETTIME 12UL  /* x1=user timespec* optional; returns ticks/ms for now */
#define SYS_FORK    13UL  /* clone current user AS, returns 0 in child */
#define SYS_EXEC    14UL  /* replace current image (fixed-VA ET_EXEC) */
#define SYS_WAIT    15UL  /* x1=pid (-1 any), x2=status*; reaps a child */
#define SYS_SPAWN   16UL  /* x1=path; load a child ELF from RAMFS */

/* Internal: syscall frame was rewound for a blocking-wait retry. */
#define SYS_RETRY   0x5359535245545259UL

#define SYS_EPERM   1UL
#define SYS_ENOENT  2UL
#define SYS_ECHILD  10UL
#define SYS_ENOMEM  12UL
#define SYS_EFAULT  14UL
#define SYS_EINVAL  22UL
#define SYS_ENOSYS  38UL

unsigned long syscall_dispatch(unsigned long n, unsigned long a0,
                               unsigned long a1, unsigned long a2,
                               unsigned long a3, trap_frame_t *tf);
void syscall_init(void);
void cmd_syscall_test(void);

#endif
