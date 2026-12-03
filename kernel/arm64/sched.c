#include "sched.h"
#include "kheap.h"
#include "timer.h"
#include "mmu.h"
#include "pmm.h"
#include "syscall.h"
#include "fs.h"

/* Preemptive RR scheduler. Stage 02: per-process user AS (TTBR0+ASID).
 * Each user task gets its own L0/L1/L2/L3 and ASID; switch happens in
 * sched_schedule before resuming the target frame. */


#define SPSR_EL1H_DI 0x3C5UL /* EL1h, DAIF masked */
#define SLICE_TICKS 10UL     /* 100ms at 100Hz */

static task_t tasks[TASK_MAX];
static int current_id;
static volatile int need_switch;
static unsigned int fork_count;
static unsigned int reap_count;

#define WAIT_NONE (-2)

static void task_trampoline(void);
static task_t *pick_next(void);

void sched_init(void)
{
    for(int i=0;i<TASK_MAX;i++) kmemset(&tasks[i], 0, sizeof(tasks[i]));
    tasks[0].id = 0;
    tasks[0].state = TASK_RUNNING;
    tasks[0].is_user = 0;
    tasks[0].as = *mmu_kernel_as();
    tasks[0].as.active = 1;
    tasks[0].parent_id = -1;
    tasks[0].wait_pid = WAIT_NONE;
    for(int i=0;i<23 && "shell"[i];i++) tasks[0].name[i]="shell"[i];
    current_id = 0;
    need_switch = 0;
    fork_count = reap_count = 0;
}

void sched_clear_need_switch(void) { need_switch = 0; }
int sched_need_switch(void) { return need_switch; }
int sched_current_id(void) { return current_id; }

static void release_task(task_t *t)
{
    if(t->stack) kfree(t->stack);
    int id = t->id;
    kmemset(t, 0, sizeof(*t));
    t->id = id;
    t->state = TASK_UNUSED;
    t->wait_pid = WAIT_NONE;
}

static task_t *slot_alloc(void)
{
    for(int i=0;i<TASK_MAX;i++)
        if(tasks[i].state == TASK_UNUSED) return &tasks[i];

    /* Table full: reclaim a zombie nobody is blocked on. */
    for(int i=0;i<TASK_MAX;i++) {
        if(tasks[i].state != TASK_DONE || i == current_id) continue;
        int p = tasks[i].parent_id;
        if(p >= 0 && p < TASK_MAX && tasks[p].state == TASK_SLEEPING &&
           (tasks[p].wait_pid == -1 || tasks[p].wait_pid == i))
            continue;
        release_task(&tasks[i]);
        return &tasks[i];
    }
    return (task_t*)0;
}

static void init_frame(task_t *t, unsigned long elr, unsigned long spsr,
                       unsigned long sp_el0, void *kstack)
{
    unsigned long stack_top = ((unsigned long)kstack + TASK_STACK) & ~15UL;
    unsigned long frame_base = (stack_top - TRAP_FRAME_ALLOC_SIZE) & ~15UL;
    kmemset(&t->frame, 0, sizeof(t->frame));
    t->stack = kstack;
    t->frame.elr = elr;
    t->frame.spsr = spsr;
    t->frame.sp_el0 = sp_el0;
    t->frame.ksp = frame_base;
    kmemcpy((void*)frame_base, &t->frame, TRAP_FRAME_SAVE_SIZE);
}

int sched_spawn_kernel(const char *name, void (*entry)(void*), void *arg)
{
    task_t *t = slot_alloc();
    if(!t) return -1;
    void *stack = kmalloc(TASK_STACK);
    if(!stack) return -2;

    kmemset(t, 0, sizeof(*t));
    t->id = (int)(t - tasks);
    t->state = TASK_INIT;
    t->is_user = 0;
    t->parent_id = current_id;
    t->wait_pid = WAIT_NONE;
    for(int i=0;i<23 && name[i];i++) t->name[i] = name[i];

    init_frame(t, (unsigned long)task_trampoline, SPSR_EL1H_DI, 0, stack);
    t->frame.x[19] = (unsigned long)entry;
    t->frame.x[20] = (unsigned long)arg;
    t->state = TASK_READY;
    return t->id;
}

static void flush_code(void *p)
{
    __asm__ volatile("dc civac, %0\n\t"
                     "ic ivau, %0\n\t"
                     "dsb sy\n\t"
                     "isb" :: "r"(p) : "memory");
}

static int spawn_user_common(const char *name, unsigned long entry, const void *code_src, unsigned long code_len)
{
    task_t *t = slot_alloc();
    if(!t) return -1;
    void *stack = kmalloc(TASK_STACK);
    void *code_pa = pmm_alloc_page();
    void *stack_pa = pmm_alloc_page();
    if(!stack || !code_pa || !stack_pa) {
        if(stack) kfree(stack);
        if(code_pa) pmm_free_page(code_pa);
        if(stack_pa) pmm_free_page(stack_pa);
        return -2;
    }

    kmemset(code_pa, 0, 4096);
    kmemset(stack_pa, 0, 4096);
    if(code_src && code_len) {
        if(code_len > 4096) code_len = 4096;
        kmemcpy(code_pa, code_src, code_len);
    }
    flush_code(code_pa);

    kmemset(t, 0, sizeof(*t));
    t->id = (int)(t - tasks);
    t->state = TASK_INIT;
    t->is_user = 1;
    t->parent_id = current_id;
    t->wait_pid = WAIT_NONE;
    t->user_code_pa = code_pa;
    t->user_stack_pa = stack_pa;
    for(int i=0;i<23 && name[i];i++) t->name[i] = name[i];

    /* Per-process AS: allocate ASID from bitmap. */
    if(mmu_as_create(&t->as, 0) != 0) {
        kfree(stack); pmm_free_page(code_pa); pmm_free_page(stack_pa);
        kmemset(t, 0, sizeof(*t)); t->state = TASK_UNUSED; return -3;
    }

    unsigned long base = MMU_USER_VA_BASE;
    t->ustack_va = (void*)(base + 8192UL - 16UL);
    int m1 = mmu_as_map(&t->as, base,      (unsigned long)code_pa,  0, 1);
    int m2 = (m1 == 0) ? mmu_as_map(&t->as, base+4096, (unsigned long)stack_pa, 1, 0) : -1;
    if(m1 != 0 || m2 != 0) {
        /* Destroy frees only PAs present in L3. */
        mmu_as_destroy(&t->as);
        if(m1 != 0) pmm_free_page(code_pa);
        if(m2 != 0) pmm_free_page(stack_pa);
        kfree(stack);
        kmemset(t, 0, sizeof(*t)); t->state = TASK_UNUSED; return -4;
    }

    init_frame(t, entry, 0x0UL, (unsigned long)t->ustack_va, stack);
    t->state = TASK_READY;
    return t->id;
}

int sched_spawn_user(const char *name)
{
    unsigned int code[6];
    code[0] = 0xD2800040u;
    code[1] = 0xD4000001u;
    code[2] = 0xD2800020u;
    code[3] = 0xD4000001u;
    code[4] = 0xD503205Fu;
    code[5] = 0x14000000u;
    return spawn_user_common(name, MMU_USER_VA_BASE, code, sizeof(code));
}

int sched_spawn_user_elf(const char *name, unsigned long entry, mmu_as_t *loaded_as,
                         void *user_stack_pa, unsigned long user_sp)
{
    task_t *t = slot_alloc();
    if(!t) return -1;
    if(!loaded_as || !loaded_as->active) return -3;
    void *stack = kmalloc(TASK_STACK);
    if(!stack) return -2;
    kmemset(t, 0, sizeof(*t));
    t->id = (int)(t - tasks);
    t->state = TASK_INIT;
    t->is_user = 1;
    t->parent_id = current_id;
    t->wait_pid = WAIT_NONE;
    /* Inherit the open-fd table (spawn is a child, not an in-place exec). */
    for(int fd=0; fd<TASK_FD_MAX; fd++) t->fds[fd] = tasks[current_id].fds[fd];
    /* Take ownership of the fully loaded address space. The loader never
     * switched TTBR0, so current_as is untouched here. */
    t->as = *loaded_as;
    kmemset(loaded_as, 0, sizeof(*loaded_as));
    t->user_code_pa = 0; /* pages tracked in t->as.l3 and freed by mmu_as_destroy */
    t->user_stack_pa = user_stack_pa;
    for(int i=0;i<23 && name[i];i++) t->name[i] = name[i];
    t->ustack_va = (void*)user_sp;
    init_frame(t, entry, 0x0UL, user_sp, stack);
    t->state = TASK_READY;
    return t->id;
}

static void wake_sleepers(void)
{
    unsigned long now = timer_ticks();
    for(int i=0;i<TASK_MAX;i++) {
        if(tasks[i].state == TASK_SLEEPING && now >= tasks[i].wake_tick) {
            tasks[i].state = TASK_READY;
            need_switch = 1;
        }
    }
}

void sched_tick(void)
{
    task_t *cur = &tasks[current_id];
    if(cur->state == TASK_RUNNING) {
        cur->ticks_run++;
        if(cur->ticks_run >= SLICE_TICKS) {
            cur->ticks_run = 0;
            need_switch = 1;
        }
    }
    wake_sleepers();
}

static task_t *pick_next(void)
{
    for(int n=1;n<=TASK_MAX;n++) {
        int i = (current_id + n) % TASK_MAX;
        if(tasks[i].state == TASK_READY) return &tasks[i];
    }
    task_t *cur = &tasks[current_id];
    if(cur->state == TASK_RUNNING || cur->state == TASK_READY) return cur;
    return &tasks[0];
}

void sched_idle_wfe(void)
{
    for(;;) __asm__ volatile("wfe");
}

/* Called from an exception handler with tf pointing at the saved frame. */
void sched_schedule(trap_frame_t *tf)
{
    task_t *cur = &tasks[current_id];
    kmemcpy(&cur->frame, tf, TRAP_FRAME_SAVE_SIZE);
    cur->frame.ksp = (unsigned long)tf;

    int cur_was_done = (cur->state == TASK_DONE);
    int cur_was_sleep = (cur->state == TASK_SLEEPING);
    if(cur->state == TASK_RUNNING) cur->state = TASK_READY;
    wake_sleepers();

    task_t *next = pick_next();
    need_switch = 0;

    if(next == cur) {
        if(cur_was_done || cur_was_sleep) {
            if(tasks[0].state == TASK_SLEEPING) tasks[0].state = TASK_READY;
            current_id = 0;
            tasks[0].state = TASK_RUNNING;
            mmu_as_switch(mmu_kernel_as());
            void *dst0 = (void*)tasks[0].frame.ksp;
            if(dst0) { kmemcpy(dst0, &tasks[0].frame, TRAP_FRAME_SAVE_SIZE); sched_resume(dst0); }
            return;
        }
        cur->state = TASK_RUNNING;
        if(cur->is_user && cur->as.active) mmu_as_switch(&cur->as);
        else mmu_as_switch(mmu_kernel_as());
        return;
    }

    next->state = TASK_RUNNING;
    current_id = next->id;

    /* Switch address space before resuming user/kernel task. */
    if(next->is_user && next->as.active) mmu_as_switch(&next->as);
    else mmu_as_switch(mmu_kernel_as());

    void *dst = (void*)next->frame.ksp;
    if(!dst) { current_id = 0; tasks[0].state = TASK_RUNNING; mmu_as_switch(mmu_kernel_as()); return; }
    kmemcpy(dst, &next->frame, TRAP_FRAME_SAVE_SIZE);
    sched_resume(dst);
}

int sched_fd_open(const char *path)
{
    task_t *t = &tasks[current_id];
    fs_node_t *n = fs_resolve(path);
    if(!n || n->type != FS_FILE) return -1;
    for(int fd=3; fd<TASK_FD_MAX; fd++) {
        if(!t->fds[fd].used) {
            t->fds[fd].used = 1;
            t->fds[fd].node = n;
            t->fds[fd].off = 0;
            return fd;
        }
    }
    return -1;
}

int sched_fd_close(int fd)
{
    task_t *t = &tasks[current_id];
    if(fd < 3 || fd >= TASK_FD_MAX || !t->fds[fd].used) return -1;
    t->fds[fd].used = 0;
    t->fds[fd].node = 0;
    t->fds[fd].off = 0;
    return 0;
}

int sched_fd_read(int fd, void *buf, unsigned long len)
{
    task_t *t = &tasks[current_id];
    if(fd < 3 || fd >= TASK_FD_MAX || !t->fds[fd].used) return -1;
    fs_node_t *n = (fs_node_t*)t->fds[fd].node;
    if(!n || n->type != FS_FILE) return -1;
    if(t->fds[fd].off >= n->size) return 0;
    unsigned long avail = n->size - t->fds[fd].off;
    if(len > avail) len = avail;
    kmemcpy(buf, n->data + t->fds[fd].off, len);
    t->fds[fd].off += len;
    return (int)len;
}

void sched_exit_current(int status)
{
    task_t *t = &tasks[current_id];
    for(int fd=3; fd<TASK_FD_MAX; fd++) { t->fds[fd].used = 0; t->fds[fd].node = 0; t->fds[fd].off = 0; }
    if(t->is_user) {
        /* Destroy per-process AS; frees mapped user pages and page tables. */
        mmu_as_destroy(&t->as);
        /* PAs were tracked/freed by mmu_as_destroy via L3 entries. */
        t->user_code_pa = 0;
        t->user_stack_pa = 0;
        t->ustack_va = 0;
    }
    t->exit_status = status;
    t->state = TASK_DONE;

    /* Wake a parent blocked in wait() for this pid (or any pid). */
    int p = t->parent_id;
    if(p >= 0 && p < TASK_MAX && tasks[p].state == TASK_SLEEPING &&
       (tasks[p].wait_pid == -1 || tasks[p].wait_pid == t->id)) {
        tasks[p].state = TASK_READY;
        tasks[p].wait_pid = WAIT_NONE;
    }
    need_switch = 1;
}

int sched_fork(trap_frame_t *tf)
{
    task_t *cur = &tasks[current_id];
    if(!tf || !cur->is_user || !cur->as.active) return -1;
    task_t *t = slot_alloc();
    if(!t) return -2;
    void *stack = kmalloc(TASK_STACK);
    if(!stack) return -3;

    int id = (int)(t - tasks);
    kmemset(t, 0, sizeof(*t));
    t->id = id;
    t->state = TASK_INIT;
    t->is_user = 1;
    t->parent_id = current_id;
    t->wait_pid = WAIT_NONE;
    for(int i=0;i<23 && cur->name[i];i++) t->name[i] = cur->name[i];
    for(int fd=0; fd<TASK_FD_MAX; fd++) t->fds[fd] = cur->fds[fd];

    if(mmu_as_create(&t->as, 0) != 0) { kfree(stack); release_task(t); return -4; }
    if(mmu_as_clone(&t->as, &cur->as) != 0) {
        mmu_as_destroy(&t->as);
        kfree(stack);
        release_task(t);
        return -5;
    }

    t->ustack_va = cur->ustack_va;
    t->stack = stack;
    t->frame = *tf;
    t->frame.x[0] = 0; /* fork() returns 0 in the child */
    t->frame.ksp = ((unsigned long)stack + TASK_STACK - TRAP_FRAME_ALLOC_SIZE) & ~15UL;
    kmemcpy((void*)t->frame.ksp, &t->frame, TRAP_FRAME_SAVE_SIZE);
    t->state = TASK_READY;
    fork_count++;
    return id;
}

int sched_wait(int pid, int *status_out)
{
    /* Remember what we are waiting for so exit can wake us directly. */
    tasks[current_id].wait_pid = pid;
    for(int i=0;i<TASK_MAX;i++) {
        if(i == current_id) continue;
        if(tasks[i].state != TASK_DONE) continue;
        if(tasks[i].parent_id != current_id) continue;
        if(pid != -1 && pid != i) continue;
        if(status_out) *status_out = tasks[i].exit_status;
        int id = tasks[i].id;
        release_task(&tasks[i]);
        tasks[current_id].wait_pid = WAIT_NONE;
        reap_count++;
        return id;
    }
    for(int i=0;i<TASK_MAX;i++) {
        if(i == current_id) continue;
        if(tasks[i].state == TASK_UNUSED) continue;
        if(tasks[i].parent_id != current_id) continue;
        if(pid != -1 && pid != i) continue;
        return -2; /* child exists but has not exited; keep wait_pid */
    }
    tasks[current_id].wait_pid = WAIT_NONE;
    return -1; /* ECHILD */
}

int sched_reap_count(void) { return (int)reap_count; }
int sched_fork_count(void) { return (int)fork_count; }

void sched_mark_sleeping(unsigned long ticks)
{
    tasks[current_id].wake_tick = timer_ticks() + ticks;
    tasks[current_id].state = TASK_SLEEPING;
    need_switch = 1;
}

void sched_yield(void)
{
    register unsigned long x0 asm("x0") = SYS_YIELD;
    __asm__ volatile("svc #0" : "+r"(x0) : : "memory");
}

void sched_sleep_ticks(unsigned long ticks)
{
    register unsigned long x0 asm("x0") = SYS_SLEEP;
    register unsigned long x1 asm("x1") = ticks;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x1) : "memory");
}

static void task_trampoline(void)
{
    unsigned long fn, arg;
    __asm__ volatile("mov %0, x19\n\tmov %1, x20" : "=r"(fn), "=r"(arg));
    ((void (*)(void*))fn)((void*)arg);
    sched_exit_current(0);
    sched_yield();
    for(;;) __asm__ volatile("wfe");
}

void cmd_ps(void)
{
    kprintf("ID STATE   U TICKS NAME\n");
    for(int i=0;i<TASK_MAX;i++) {
        if(tasks[i].state == TASK_UNUSED) continue;
        const char *st="unused";
        switch(tasks[i].state){
            case TASK_READY: st="ready"; break;
            case TASK_RUNNING: st="run"; break;
            case TASK_SLEEPING: st="sleep"; break;
            case TASK_DONE: st="done"; break;
            default: break;
        }
        kprintf("%d  %s  %d %lu  %s ppid=%d status=%d%s\n", tasks[i].id, st,
                tasks[i].is_user, tasks[i].ticks_run, tasks[i].name,
                tasks[i].parent_id, tasks[i].exit_status,
                i==current_id?" *":"");
    }
}

static void demo_task(void *arg)
{
    int n = (int)(unsigned long)arg;
    for(int i=0;i<n;i++) {
        kprintf("[k%d] tick %d\n", current_id, i);
        sched_sleep_ticks(10);
    }
    kprintf("[k%d] done\n", current_id);
}

void cmd_spawn_demo(void)
{
    int id = sched_spawn_kernel("demo", demo_task, (void*)5);
    kprintf(id < 0 ? "spawn: failed\n" : "spawned kernel task %d\n", id);
}

void cmd_spawn_user(void)
{
    int id = sched_spawn_user("el0-demo");
    if(id < 0) kprintf("user spawn: failed\n");
    else kprintf("spawned EL0 task %d @ VA %lx (ASID %u)\n", id, MMU_USER_VA_BASE, tasks[id].as.asid);
}

void cmd_sleep(const char *arg)
{
    unsigned long ms = 0;
    if(!arg || !*arg) ms = 1000;
    else {
        while(*arg) { if(*arg>='0'&&*arg<='9') ms=ms*10+(*arg-'0'); arg++; }
    }
    unsigned long ticks = (ms * 100UL) / 1000UL;
    if(ticks==0) ticks=1;
    kprintf("sleep %lu ms...\n", ms);
    sched_sleep_ticks(ticks);
    kprintf("awake\n");
}
