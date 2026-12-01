#ifndef VANCOS_ARM64_TRAP_H
#define VANCOS_ARM64_TRAP_H

/* Exact layout used by vectors.S SAVE_REGS/RESTORE_REGS.
 * x0..x30 (31*8=248), elr 248, spsr 256, esr 264, far 272, sp_el0 280.
 * ksp is metadata only: where this frame lives on that task's kernel stack.
 */
typedef struct trap_frame {
    unsigned long x[31];
    unsigned long elr;
    unsigned long spsr;
    unsigned long esr;
    unsigned long far;
    unsigned long sp_el0;
    unsigned long ksp;
} trap_frame_t;

#define TRAP_FRAME_SAVE_SIZE 288UL
#define TRAP_FRAME_ALLOC_SIZE 296UL

/* Implemented in vectors.S: switch SP to a saved frame and ERET into it. */
void sched_resume(void *frame) __attribute__((noreturn));

#endif
