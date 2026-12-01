#include "task.h"
#include "kheap.h"
#include "timer.h"

extern void ctx_switch(task_ctx_t *old, task_ctx_t *new);

static task_t tasks[TASK_MAX];
static int current = 0;
static int task_count = 0;

static void task_trampoline(void);

void task_init(void)
{
    kmemset(tasks, 0, sizeof(tasks));
    tasks[0].id = 0;
    tasks[0].state = TASK_RUNNING;
    const char *nm="shell"; for(int i=0;i<23 && nm[i];i++) tasks[0].name[i]=nm[i];
    current = 0;
    task_count = 1;
}

static task_t *pick_next(void)
{
    int i = current;
    for(int n=0;n<TASK_MAX;n++) {
        i = (i + 1) % TASK_MAX;
        if(tasks[i].state == TASK_READY) return &tasks[i];
        if(tasks[i].state == TASK_RUNNING && i == current) return &tasks[i];
    }
    return &tasks[0];
}

void task_yield(void)
{
    task_t *prev = &tasks[current];
    /* wake sleepers */
    unsigned long now = timer_ticks();
    for(int i=0;i<TASK_MAX;i++) {
        if(tasks[i].state == TASK_SLEEPING && now >= tasks[i].wake_tick) tasks[i].state = TASK_READY;
    }
    task_t *next = pick_next();
    if(next == prev) return;
    if(prev->state == TASK_RUNNING) prev->state = TASK_READY;
    next->state = TASK_RUNNING;
    current = (int)(next - tasks);
    ctx_switch(&prev->ctx, &next->ctx);
}

void task_sleep_ticks(unsigned long ticks)
{
    task_t *t = &tasks[current];
    t->wake_tick = timer_ticks() + ticks;
    t->state = TASK_SLEEPING;
    task_yield();
}

void task_tick(void)
{
    if(tasks[current].state == TASK_RUNNING) tasks[current].ticks_run++;
    /* cooperative for now: don't preempt, just wake sleepers on yield */
}

void task_exit(void)
{
    tasks[current].state = TASK_DONE;
    task_yield();
    for(;;) __asm__ volatile("wfe");
}

typedef struct { void (*entry)(void*); void *arg; } task_start_t;

static void task_trampoline(void)
{
    /* x19,x20 set by spawn */
    register unsigned long fn asm("x19");
    register unsigned long arg asm("x20");
    ((void (*)(void*))fn)((void*)arg);
    task_exit();
}

int task_spawn(const char *name, void (*entry)(void*), void *arg)
{
    int slot = -1;
    for(int i=1;i<TASK_MAX;i++) if(tasks[i].state==TASK_UNUSED || tasks[i].state==TASK_DONE){ slot=i; break; }
    if(slot<0) return -1;
    task_t *t = &tasks[slot];
    kmemset(t, 0, sizeof(*t));
    t->id = slot;
    t->state = TASK_READY;
    for(int i=0;i<23 && name[i];i++) t->name[i]=name[i];
    t->stack = kmalloc(TASK_STACK);
    if(!t->stack) { t->state=TASK_UNUSED; return -2; }
    unsigned long sp = ((unsigned long)t->stack + TASK_STACK) & ~15UL;
    kmemset(&t->ctx, 0, sizeof(t->ctx));
    t->ctx.x19 = (unsigned long)entry;
    t->ctx.x20 = (unsigned long)arg;
    t->ctx.x30 = (unsigned long)task_trampoline;
    t->ctx.sp = sp;
    task_count++;
    return slot;
}

void cmd_ps(void)
{
    kprintf("ID STATE    TICKS   NAME\n");
    for(int i=0;i<TASK_MAX;i++) {
        if(tasks[i].state==TASK_UNUSED) continue;
        const char *st = "unused";
        switch(tasks[i].state){
            case TASK_READY: st="ready"; break;
            case TASK_RUNNING: st="run"; break;
            case TASK_SLEEPING: st="sleep"; break;
            case TASK_DONE: st="done"; break;
            default: break;
        }
        kprintf("%d  %-7s %lu  %s%s\n", tasks[i].id, st, tasks[i].ticks_run, tasks[i].name, i==current?" *":"");
    }
}

static void demo_task(void *arg)
{
    int n = (int)(unsigned long)arg;
    for(int i=0;i<n;i++) {
        kprintf("[task%d] tick %d\n", current, i);
        task_sleep_ticks(100);
    }
    kprintf("[task%d] done\n", current);
}

void cmd_spawn_demo(void)
{
    int id = task_spawn("demo", demo_task, (void*)5);
    if(id<0) kprintf("spawn: failed %d\n", id);
    else kprintf("spawned task %d\n", id);
}

void cmd_sleep(const char *arg)
{
    unsigned long ms = 0;
    if(!arg || !*arg) ms = 1000;
    else {
        while(*arg) { if(*arg>='0'&&*arg<='9') ms=ms*10+(*arg-'0'); arg++; }
    }
    unsigned long ticks = (ms * 100) / 1000;
    if(ticks==0) ticks=1;
    kprintf("sleep %lu ms...\n", ms);
    task_sleep_ticks(ticks);
    kprintf("awake\n");
}
