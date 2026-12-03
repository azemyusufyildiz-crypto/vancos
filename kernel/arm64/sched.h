#ifndef VANCOS_ARM64_SCHED_H
#define VANCOS_ARM64_SCHED_H

#include "lib.h"
#include "trap.h"
#include "mmu.h"

typedef enum {
    TASK_UNUSED = 0,
    TASK_READY = 1,
    TASK_RUNNING = 2,
    TASK_SLEEPING = 3,
    TASK_DONE = 4,
    TASK_INIT = 5,  /* being constructed; never scheduled */
    TASK_EXITING = 6 /* AS teardown in progress; not reapable yet */
} task_state_t;

#define TASK_MAX 16
#define TASK_STACK 8192UL

/* User VA region: per-process AS, same VA window, isolated by TTBR0/ASID. */
#define USER_VA_BASE  MMU_USER_VA_BASE
#define USER_VA_SPAN  MMU_USER_VA_SPAN

#define TASK_FD_MAX 8

typedef struct task_fd {
    void *node; /* fs_node_t* */
    unsigned long off;
    int used;
} task_fd_t;

typedef struct task {
    int id;
    task_state_t state;
    int is_user;
    int is_idle;        /* per-CPU fallback task; never chosen over real work */
    int affinity;       /* -1 = any CPU, else fixed CPU id */
    int running_on;     /* CPU currently executing this task, -1 = none */
    char name[24];
    unsigned long ticks_run;
    unsigned long wake_tick;
    void *stack;
    void *ustack_va;
    void *user_code_pa;
    void *user_stack_pa;
    mmu_as_t as;
    task_fd_t fds[TASK_FD_MAX];
    trap_frame_t frame;
    int parent_id;      /* task that may wait() for this one */
    int exit_status;
    int wait_pid;       /* -2 = not waiting; else pid or -1 for any */
} task_t;

int sched_fd_open(const char *path);
int sched_fd_close(int fd);
int sched_fd_read(int fd, void *buf, unsigned long len);

void sched_init(void);
void sched_cpu_online(unsigned int cpu);
void sched_tick(void);
int sched_need_switch(void);
void sched_schedule(trap_frame_t *tf);
void sched_switch_complete(void);
void sched_print_cpus(void);
void sched_clear_need_switch(void);
void sched_exit_current(int status);
int sched_fork(trap_frame_t *tf);
int sched_wait(int pid, int *status_out);
int sched_reap_count(void);
int sched_fork_count(void);
int sched_spawn_kernel(const char *name, void (*entry)(void*), void *arg);
int sched_spawn_user(const char *name);
int sched_spawn_user_elf(const char *name, unsigned long entry, mmu_as_t *loaded_as,
                         void *user_stack_pa, unsigned long user_sp);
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
