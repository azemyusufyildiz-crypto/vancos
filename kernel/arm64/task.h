#ifndef VANCOS_ARM64_TASK_H
#define VANCOS_ARM64_TASK_H

#include "lib.h"

#define TASK_MAX 8
#define TASK_STACK 4096

typedef enum { TASK_UNUSED=0, TASK_READY=1, TASK_RUNNING=2, TASK_SLEEPING=3, TASK_DONE=4 } task_state_t;

typedef struct task_ctx {
    unsigned long x19, x20, x21, x22, x23, x24, x25, x26, x27, x28, x29, x30;
    unsigned long sp;
} task_ctx_t;

typedef struct task {
    int id;
    task_state_t state;
    char name[24];
    task_ctx_t ctx;
    void *stack;
    unsigned long wake_tick;
    unsigned long ticks_run;
} task_t;

void task_init(void);
int task_spawn(const char *name, void (*entry)(void*), void *arg);
void task_yield(void);
void task_sleep_ticks(unsigned long ticks);
void task_tick(void);
void task_exit(void);
void cmd_ps(void);
void cmd_spawn_demo(void);
void cmd_sleep(const char *arg);

#endif
