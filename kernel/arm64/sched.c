#include "sched.h"
#include "kheap.h"
#include "timer.h"
#include "mmu.h"
#include "pmm.h"
#include "syscall.h"

/* Preemptive round-robin scheduler driven by the CNTP timer IRQ.
 * Context is the saved exception frame, so EL1 kernel tasks and EL0 user
 * tasks share one switch path. */

#define SPSR_EL1H_DI 0x3C5UL /* EL1h, DAIF masked */
#define SLICE_TICKS 10UL     /* 100ms at 100Hz */

static task_t tasks[TASK_MAX];
static int current_id;
static volatile int need_switch;

static void task_trampoline(void);
static task_t *pick_next(void);

void sched_init(void)
{
    for(int i=0;i<TASK_MAX;i++) kmemset(&tasks[i], 0, sizeof(tasks[i]));
    tasks[0].id = 0;
    tasks[0].state = TASK_RUNNING;
    tasks[0].is_user = 0;
    for(int i=0;i<23 && "shell"[i];i++) tasks[0].name[i]="shell"[i];
    current_id = 0;
    need_switch = 0;
}

void sched_clear_need_switch(void) { need_switch = 0; }
int sched_need_switch(void) { return need_switch; }
int sched_current_id(void) { return current_id; }

static task_t *slot_alloc(void)
{
    for(int i=0;i<TASK_MAX;i++) {
        if(tasks[i].state == TASK_UNUSED || tasks[i].state == TASK_DONE) return &tasks[i];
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
}

int sched_spawn_kernel(const char *name, void (*entry)(void*), void *arg)
{
    task_t *t = slot_alloc();
    if(!t) return -1;
    void *stack = kmalloc(TASK_STACK);
    if(!stack) return -2;

    kmemset(t, 0, sizeof(*t));
    t->id = (int)(t - tasks);
    t->state = TASK_READY;
    t->is_user = 0;
    for(int i=0;i<23 && name[i];i++) t->name[i] = name[i];

    init_frame(t, (unsigned long)task_trampoline, SPSR_EL1H_DI, 0, stack);
    t->frame.x[19] = (unsigned long)entry;
    t->frame.x[20] = (unsigned long)arg;
    return t->id;
}

static void flush_code(void *p)
{
    __asm__ volatile("dc civac, %0\n\t"
                     "ic ivau, %0\n\t"
                     "dsb sy\n\t"
                     "isb" :: "r"(p) : "memory");
}

int sched_spawn_user(const char *name)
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

    kmemset(t, 0, sizeof(*t));
    t->id = (int)(t - tasks);
    t->state = TASK_READY;
    t->is_user = 1;
    t->user_code_pa = code_pa;
    t->user_stack_pa = stack_pa;
    for(int i=0;i<23 && name[i];i++) t->name[i] = name[i];

    unsigned long base = USER_VA_BASE + (unsigned long)t->id * 8192UL;
    t->ustack_va = (void*)(base + 8192UL - 16UL);

    /* EL0 demo: getpid, exit, then loop (exit should switch away first). */
    unsigned int *code = (unsigned int*)code_pa;
    code[0] = 0xD2800040u; /* movz x0, #2  (getpid) */
    code[1] = 0xD4000001u; /* svc #0 */
    code[2] = 0xD2800020u; /* movz x0, #1  (exit)   */
    code[3] = 0xD4000001u; /* svc #0 */
    code[4] = 0xD503205Fu; /* wfe */
    code[5] = 0x14000000u; /* b . */
    flush_code(code_pa);

    mmu_map_user_page(base,      (unsigned long)code_pa,  0, 1);
    mmu_map_user_page(base+4096, (unsigned long)stack_pa, 1, 0);

    init_frame(t, base, 0x0UL, (unsigned long)t->ustack_va, stack);
    return t->id;
}

static void wake_sleepers(void)
{
    unsigned long now = timer_ticks();
    for(int i=0;i<TASK_MAX;i++) {
        if(tasks[i].state == TASK_SLEEPING && now >= tasks[i].wake_tick)
            tasks[i].state = TASK_READY;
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

/* Called from an exception handler with tf pointing at the saved frame. */
void sched_schedule(trap_frame_t *tf)
{
    task_t *cur = &tasks[current_id];
    kmemcpy(&cur->frame, tf, TRAP_FRAME_SAVE_SIZE);
    cur->frame.ksp = (unsigned long)tf;

    if(cur->state == TASK_RUNNING) cur->state = TASK_READY;
    wake_sleepers();

    task_t *next = pick_next();
    need_switch = 0;

    if(next == cur) {
        cur->state = TASK_RUNNING;
        return;
    }

    next->state = TASK_RUNNING;
    current_id = next->id;

    void *dst = (void*)next->frame.ksp;
    if(!dst) { current_id = 0; tasks[0].state = TASK_RUNNING; return; }
    kmemcpy(dst, &next->frame, TRAP_FRAME_SAVE_SIZE);

    /* Never returns: restores the new frame and ERETs from vector context. */
    sched_resume(dst);
}

void sched_exit_current(void)
{
    task_t *t = &tasks[current_id];
    if(t->is_user) {
        if(t->user_code_pa) pmm_free_page(t->user_code_pa);
        if(t->user_stack_pa) pmm_free_page(t->user_stack_pa);
        t->user_code_pa = 0;
        t->user_stack_pa = 0;
    }
    t->state = TASK_DONE;
    need_switch = 1;
}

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
    sched_exit_current();
    sched_yield();
    for(;;) __asm__ volatile("wfe");
}

void cmd_ps(void)
{
    kprintf("ID STATE    U TICKS  NAME\n");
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
        kprintf("%d  %-7s %d %5lu  %s%s\n", tasks[i].id, st, tasks[i].is_user,
                tasks[i].ticks_run, tasks[i].name, i==current_id?" *":"");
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
    kprintf(id < 0 ? "user spawn: failed\n" : "spawned EL0 task %d @ VA %lx\n",
            id, USER_VA_BASE + (unsigned long)((id>0?id:0))*8192UL);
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
