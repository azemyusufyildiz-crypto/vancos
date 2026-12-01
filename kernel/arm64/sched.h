#ifndef VANCOS_ARM64_SCHED_H
#define VANCOS_ARM64_SCHED_H

#include "lib.h"
#include "trap.h"

typedef enum {
    TASK_UNUSED = 0,
    TASK_READY = 1,
    TASK_RUNNING = 2,
    TASK_SLEEPING = 3,
    TASK_DONE = 4
} task_state_t;

#define TASK_MAX 8
#define TASK_STACK 8192UL

/* User VA region: two 4KB pages per task (code + stack). */
#define USER_VA_BASE  0x10000000UL
#define USER_VA_SPAN  (TASK_MAX * 2UL * 4096UL)

typedef struct task {
    int id;
    task_state_t state;
    int is_user;
    char name[24];
    unsigned long ticks_run;
    unsigned long wake_tick;
    void *stack;
    void *ustack_va;
    void *user_code_pa;
    void *user_stack_pa;
    trap_frame_t frame;
} task_t;

void sched_init(void);
void sched_tick(void);
int sched_need_switch(void);
void sched_schedule(trap_frame_t *tf);
void sched_clear_need_switch(void);
void sched_exit_current(void);
int sched_spawn_kernel(const char *name, void (*entry)(void*), void *arg);
int sched_spawn_user(const char *name);
int sched_current_id(void);

/* Called from syscall context (has a trap frame). */
void sched_mark_sleeping(unsigned long ticks);

/* Called from kernel code: enters SVC so the switch has a saved frame. */
void sched_yield(void);
void sched_sleep_ticks(unsigned long ticks);

void cmd_ps(void);
void cmd_spawn_demo(void);
void cmd_spawn_user(void);
void cmd_sleep(const char *arg);

#endif
