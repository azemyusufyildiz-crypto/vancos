#ifndef VANCOS_ARM64_TASK_H
#define VANCOS_ARM64_TASK_H

/* Backward-compatible names for older callers. The real implementation is
 * sched.c (preemptive, exception-frame based). */
#include "sched.h"

#define task_init        sched_init
#define task_spawn       sched_spawn_kernel
#define task_yield       sched_yield
#define task_sleep_ticks sched_sleep_ticks
#define task_tick        sched_tick
#define task_exit        sched_exit_current

#endif
