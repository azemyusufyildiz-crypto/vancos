#include "sched.h"
#include "kheap.h"
#include "timer.h"
#include "mmu.h"
#include "pmm.h"
#include "syscall.h"
#include "fs.h"
#include "smp.h"
#include "spinlock.h"

/* SMP round-robin scheduler.
 *
 * Global task table + per-CPU execution state. A task may run on any CPU but
 * only on one CPU at a time: the READY -> RUNNING transition and the on-CPU
 * bookkeeping happen under sched_lock. Each CPU has its own current task,
 * switch flag, round-robin cursor and idle task. Kernel stacks are owned by a
 * task slot and kept for reuse, so a task exiting on one CPU never frees a
 * stack that another CPU is still unwinding.
 *
 * Locking rule: sched_lock is never held across mmu_as_destroy() or a
 * synchronous TLB shootdown. Those paths run after the task is marked
 * TASK_EXITING and before it becomes reapable.
 */

#define SPSR_EL1H_DI   0x3C5UL  /* EL1h, DAIF masked */
#define SPSR_EL1H_IRQ  0x005UL  /* EL1h, IRQs enabled (idle loop) */
#define SLICE_TICKS 10UL        /* 100ms at 100Hz */
#define WAIT_NONE (-2)

static task_t tasks[TASK_MAX];
static int cpu_cur[SMP_MAX];
static volatile int cpu_need_switch[SMP_MAX];
static int cpu_rr[SMP_MAX];
static int cpu_prev[SMP_MAX];   /* task we left; finalized after the switch */
static int idle_id[SMP_MAX];
static spinlock_t sched_lock = SPINLOCK_INIT;
static unsigned int fork_count;
static unsigned int reap_count;

static void task_trampoline(void);
static void idle_entry(void);
static task_t *pick_next_locked(unsigned int cpu, task_t *cur);

static inline unsigned int this_cpu(void) { return smp_cpu_id(); }

/* ---------------- helpers (sched_lock held unless noted) ---------------- */

static void release_task_locked(task_t *t)
{
    if(!t) return;
    int id = t->id;
    void *stack = t->stack;
    kmemset(t, 0, sizeof(*t));
    t->id = id;
    t->stack = stack;      /* stacks are reused, never freed here */
    t->state = TASK_UNUSED;
    t->wait_pid = WAIT_NONE;
    t->running_on = -1;
    t->affinity = -1;
}

static void release_task(task_t *t)
{
    unsigned long flags;
    spin_lock_irqsave(&sched_lock, &flags);
    release_task_locked(t);
    spin_unlock_irqrestore(&sched_lock, flags);
}

/* Reserve a slot and mark it TASK_INIT so no CPU schedules it. */
static task_t *slot_alloc(void)
{
    unsigned long flags;
    task_t *t = (task_t*)0;
    spin_lock_irqsave(&sched_lock, &flags);
    for(int i=0;i<TASK_MAX;i++)
        if(tasks[i].state == TASK_UNUSED) { t = &tasks[i]; break; }

    if(!t) {
        /* Table full: reclaim a reaped zombie that no CPU is running. */
        for(int i=0;i<TASK_MAX;i++) {
            if(tasks[i].state != TASK_DONE || tasks[i].is_idle) continue;
            if(tasks[i].running_on >= 0) continue;
            int p = tasks[i].parent_id;
            if(p >= 0 && p < TASK_MAX && tasks[p].state == TASK_SLEEPING &&
               (tasks[p].wait_pid == -1 || tasks[p].wait_pid == i))
                continue;
            t = &tasks[i];
            break;
        }
    }
    if(t) {
        int id = t->id;
        void *stack = t->stack;
        kmemset(t, 0, sizeof(*t));
        t->id = id;
        t->stack = stack;
        t->state = TASK_INIT;
        t->running_on = -1;
        t->affinity = -1;
        t->wait_pid = WAIT_NONE;
        t->parent_id = -1;
    }
    spin_unlock_irqrestore(&sched_lock, flags);
    return t;
}

static void set_ready(task_t *t)
{
    unsigned long flags;
    spin_lock_irqsave(&sched_lock, &flags);
    t->state = TASK_READY;
    spin_unlock_irqrestore(&sched_lock, flags);
}

/* Allocate the slot's persistent kernel stack (once). Caller must have the
 * slot reserved with TASK_INIT, so no other CPU can race on t->stack. */
static void *task_stack(task_t *t)
{
    if(!t->stack) t->stack = kmalloc(TASK_STACK);
    return t->stack;
}

static void init_frame(task_t *t, unsigned long elr, unsigned long spsr,
                       unsigned long sp_el0, void *kstack)
{
    unsigned long stack_top = ((unsigned long)kstack + TASK_STACK) & ~15UL;
    unsigned long frame_base = (stack_top - TRAP_FRAME_ALLOC_SIZE) & ~15UL;
    kmemset(&t->frame, 0, sizeof(t->frame));
    t->frame.elr = elr;
    t->frame.spsr = spsr;
    t->frame.sp_el0 = sp_el0;
    t->frame.ksp = frame_base;
    kmemcpy((void*)frame_base, &t->frame, TRAP_FRAME_SAVE_SIZE);
}

static void sync_frame(task_t *t)
{
    if(!t->frame.ksp) return;
    kmemcpy((void*)t->frame.ksp, &t->frame, TRAP_FRAME_SAVE_SIZE);
}

/* ---------------- init / per-CPU bring-up ---------------- */

void sched_init(void)
{
    for(int i=0;i<TASK_MAX;i++) kmemset(&tasks[i], 0, sizeof(tasks[i]));
    for(unsigned int c=0;c<SMP_MAX;c++) {
        cpu_cur[c] = 0;
        cpu_need_switch[c] = 0;
        cpu_rr[c] = 0;
        cpu_prev[c] = -1;
        idle_id[c] = -1;
    }
    for(int i=0;i<TASK_MAX;i++) {
        tasks[i].id = i;
        tasks[i].state = TASK_UNUSED;
        tasks[i].running_on = -1;
        tasks[i].affinity = -1;
        tasks[i].wait_pid = WAIT_NONE;
    }

    /* Task 0 is the boot shell context; it stays on CPU0. */
    tasks[0].state = TASK_RUNNING;
    tasks[0].is_user = 0;
    tasks[0].is_idle = 0;
    tasks[0].affinity = 0;
    tasks[0].running_on = 0;
    tasks[0].parent_id = -1;
    tasks[0].wait_pid = WAIT_NONE;
    for(int i=0;i<23 && "shell"[i];i++) tasks[0].name[i]="shell"[i];
    cpu_cur[0] = 0;
    cpu_rr[0] = 0;

    /* One idle task per CPU (ids 1..SMP_MAX). CPU0 falls back to idle0 when
     * the shell is asleep; secondaries run their idle task until work arrives. */
    for(unsigned int c=0;c<SMP_MAX;c++) {
        int id = 1 + (int)c;
        if(id >= TASK_MAX) break;
        task_t *t = &tasks[id];
        void *stack = kmalloc(TASK_STACK);
        if(!stack) continue;
        t->id = id;
        t->is_idle = 1;
        t->is_user = 0;
        t->affinity = (int)c;
        t->running_on = -1;
        t->parent_id = -1;
        t->wait_pid = WAIT_NONE;
        t->state = TASK_READY;
        t->stack = stack;
        for(int i=0;i<23;i++) t->name[i]=0;
        t->name[0]='i'; t->name[1]='d'; t->name[2]='l'; t->name[3]='e';
        t->name[4]=(char)('0'+c);
        init_frame(t, (unsigned long)idle_entry, SPSR_EL1H_IRQ, 0, stack);
        idle_id[c] = id;
    }

    fork_count = reap_count = 0;
}

/* Called from a secondary CPU after its arch/GIC/timer init. Jumps into the
 * CPU's idle task; never returns. */
void sched_cpu_online(unsigned int cpu)
{
    if(cpu >= SMP_MAX || idle_id[cpu] < 0) {
        for(;;) __asm__ volatile("wfe");
    }
    unsigned long flags;
    spin_lock_irqsave(&sched_lock, &flags);
    task_t *it = &tasks[idle_id[cpu]];
    cpu_cur[cpu] = it->id;
    cpu_need_switch[cpu] = 0;
    cpu_rr[cpu] = it->id;
    cpu_prev[cpu] = -1;      /* nothing to finalize on the first entry */
    it->state = TASK_RUNNING;
    it->running_on = (int)cpu;
    void *dst = (void*)it->frame.ksp;
    spin_unlock_irqrestore(&sched_lock, flags);

    if(dst) {
        kmemcpy(dst, &it->frame, TRAP_FRAME_SAVE_SIZE);
        sched_resume(dst);
    }
    for(;;) __asm__ volatile("wfe");
}

/* ---------------- scheduler core ---------------- */

void sched_clear_need_switch(void) { cpu_need_switch[this_cpu()] = 0; }
int sched_need_switch(void) { return cpu_need_switch[this_cpu()]; }
int sched_current_id(void) { return cpu_cur[this_cpu()]; }

static void wake_sleepers_locked(void)
{
    unsigned long now = timer_ticks();
    for(int i=0;i<TASK_MAX;i++) {
        if(tasks[i].state == TASK_SLEEPING && now >= tasks[i].wake_tick) {
            tasks[i].state = TASK_READY;
        }
    }
}

void sched_tick(void)
{
    unsigned int cpu = this_cpu();
    if(cpu >= SMP_MAX) return;
    unsigned long flags;
    spin_lock_irqsave(&sched_lock, &flags);
    task_t *cur = &tasks[cpu_cur[cpu]];
    if(cur->state == TASK_RUNNING) {
        if(cur->is_idle) {
            /* Poll for newly runnable work without spinning the slice. */
            cpu_need_switch[cpu] = 1;
        } else {
            cur->ticks_run++;
            if(cur->ticks_run >= SLICE_TICKS) {
                cur->ticks_run = 0;
                cpu_need_switch[cpu] = 1;
            }
        }
    }
    wake_sleepers_locked();
    spin_unlock_irqrestore(&sched_lock, flags);
}

/* Choose the next task for `cpu`. Real tasks win over the idle task; the idle
 * task only runs when nothing else is runnable on this CPU. */
static task_t *pick_next_locked(unsigned int cpu, task_t *cur)
{
    int start = cpu_rr[cpu];
    if(start < 0 || start >= TASK_MAX) start = 0;

    for(int n=1;n<=TASK_MAX;n++) {
        int i = (start + n) % TASK_MAX;
        task_t *t = &tasks[i];
        if(t != cur && t->state != TASK_READY) continue;
        if(t == cur && t->state != TASK_READY && t->state != TASK_RUNNING) continue;
        if(t->is_idle) continue;
        /* `cur` is still marked running on this CPU; no other CPU can pick it
         * while we hold sched_lock, so it is a valid candidate here. */
        if(t != cur && t->running_on >= 0) continue;
        if(t->affinity >= 0 && t->affinity != (int)cpu) continue;
        return t;
    }

    /* Keep the current real task if it is still runnable. */
    if(cur && !cur->is_idle &&
       (cur->state == TASK_RUNNING || cur->state == TASK_READY) &&
       (cur->affinity < 0 || cur->affinity == (int)cpu))
        return cur;

    int iid = idle_id[cpu];
    if(iid >= 0) {
        task_t *it = &tasks[iid];
        if(it == cur) return it;
        if(it->state == TASK_READY && it->running_on < 0) return it;
    }

    if(cur && (cur->state == TASK_RUNNING || cur->state == TASK_READY)) return cur;
    return &tasks[0];
}

/* Called from an exception/syscall with tf pointing at the live saved frame.
 * NEVER returns to the caller: it resumes the chosen task via sched_resume. */
void sched_schedule(trap_frame_t *tf)
{
    unsigned int cpu = this_cpu();
    if(cpu >= SMP_MAX) cpu = 0;
    unsigned long flags;
    spin_lock_irqsave(&sched_lock, &flags);

    int cid = cpu_cur[cpu];
    task_t *cur = &tasks[cid];

    if(tf && cur->running_on == (int)cpu) {
        kmemcpy(&cur->frame, tf, TRAP_FRAME_SAVE_SIZE);
        cur->frame.ksp = (unsigned long)tf;
    }
    if(cur->state == TASK_RUNNING) cur->state = TASK_READY;

    wake_sleepers_locked();

    task_t *next = pick_next_locked(cpu, cur);
    if(!next) next = &tasks[0];

    cpu_need_switch[cpu] = 0;
    cpu_prev[cpu] = cid;   /* finalized by sched_switch_complete, off-stack */
    next->state = TASK_RUNNING;
    next->running_on = (int)cpu;
    cpu_cur[cpu] = next->id;
    cpu_rr[cpu] = next->id;

    mmu_as_t *as = (next->is_user && next->as.active) ? &next->as : mmu_kernel_as();
    void *dst = (void*)next->frame.ksp;

    spin_unlock_irqrestore(&sched_lock, flags);

    /* TTBR0 is per-CPU; switch it on this core only. IRQs are still masked
     * from the exception entry, so no other task can run here before the
     * eret. */
    mmu_as_switch(as);

    if(dst) {
        kmemcpy(dst, &next->frame, TRAP_FRAME_SAVE_SIZE);
        sched_resume(dst);   /* runs sched_switch_complete on the new stack */
    }

    /* No frame: fall back to the boot task. */
    cpu_cur[cpu] = 0;
    tasks[0].state = TASK_RUNNING;
    tasks[0].running_on = (int)cpu;
    mmu_as_switch(mmu_kernel_as());
}

/* Runs from sched_resume() *after* SP has been moved to the next task's
 * kernel stack. Only now is it safe to mark the previous task as no longer
 * running: another CPU may then reap it and reuse its stack slot. */
void sched_switch_complete(void)
{
    unsigned int cpu = this_cpu();
    if(cpu >= SMP_MAX) return;
    unsigned long flags;
    spin_lock_irqsave(&sched_lock, &flags);

    int prev = cpu_prev[cpu];
    cpu_prev[cpu] = -1;
    int cur = cpu_cur[cpu];
    if(prev < 0 || prev >= TASK_MAX || prev == cur) {
        spin_unlock_irqrestore(&sched_lock, flags);
        return;
    }

    task_t *p = &tasks[prev];
    if(p->running_on == (int)cpu) p->running_on = -1;

    /* Completion wake-up for a parent blocked in sched_wait(). Doing it here
     * means the child is guaranteed to be off its kernel stack first. */
    if(p->state == TASK_DONE || p->state == TASK_EXITING) {
        int par = p->parent_id;
        if(par >= 0 && par < TASK_MAX && tasks[par].state == TASK_SLEEPING &&
           (tasks[par].wait_pid == -1 || tasks[par].wait_pid == p->id)) {
            tasks[par].state = TASK_READY;
            tasks[par].wait_pid = WAIT_NONE;
        }
    }
    spin_unlock_irqrestore(&sched_lock, flags);
}

void sched_idle_wfe(void)
{
    for(;;) __asm__ volatile("wfe");
}

/* ---------------- task creation ---------------- */

int sched_spawn_kernel(const char *name, void (*entry)(void*), void *arg)
{
    task_t *t = slot_alloc();
    if(!t) return -1;
    void *stack = task_stack(t);
    if(!stack) { release_task(t); return -2; }

    t->is_user = 0;
    t->is_idle = 0;
    t->parent_id = sched_current_id();
    for(int i=0;i<23 && name[i];i++) t->name[i] = name[i];

    init_frame(t, (unsigned long)task_trampoline, SPSR_EL1H_DI, 0, stack);
    t->frame.x[19] = (unsigned long)entry;
    t->frame.x[20] = (unsigned long)arg;
    sync_frame(t);
    set_ready(t);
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
    void *stack = task_stack(t);
    void *code_pa = pmm_alloc_page();
    void *stack_pa = pmm_alloc_page();
    if(!stack || !code_pa || !stack_pa) {
        if(code_pa) pmm_free_page(code_pa);
        if(stack_pa) pmm_free_page(stack_pa);
        release_task(t);
        return -2;
    }

    kmemset(code_pa, 0, 4096);
    kmemset(stack_pa, 0, 4096);
    if(code_src && code_len) {
        if(code_len > 4096) code_len = 4096;
        kmemcpy(code_pa, code_src, code_len);
    }
    flush_code(code_pa);

    t->is_user = 1;
    t->is_idle = 0;
    t->parent_id = sched_current_id();
    t->user_code_pa = code_pa;
    t->user_stack_pa = stack_pa;
    for(int i=0;i<23 && name[i];i++) t->name[i] = name[i];

    /* Per-process AS: allocate ASID from bitmap. */
    if(mmu_as_create(&t->as, 0) != 0) {
        pmm_free_page(code_pa); pmm_free_page(stack_pa);
        release_task(t); return -3;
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
        release_task(t); return -4;
    }

    init_frame(t, entry, 0x0UL, (unsigned long)t->ustack_va, stack);
    set_ready(t);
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
    if(!loaded_as || !loaded_as->active) { release_task(t); return -3; }
    void *stack = task_stack(t);
    if(!stack) { release_task(t); return -2; }

    t->is_user = 1;
    t->is_idle = 0;
    t->parent_id = sched_current_id();
    /* Inherit the open-fd table (spawn is a child, not an in-place exec). */
    task_t *cur = &tasks[sched_current_id()];
    for(int fd=0; fd<TASK_FD_MAX; fd++) t->fds[fd] = cur->fds[fd];
    /* Take ownership of the fully loaded address space. The loader never
     * switched TTBR0, so current_as is untouched here. */
    t->as = *loaded_as;
    kmemset(loaded_as, 0, sizeof(*loaded_as));
    t->user_code_pa = 0; /* pages tracked in t->as.l3 and freed by mmu_as_destroy */
    t->user_stack_pa = user_stack_pa;
    for(int i=0;i<23 && name[i];i++) t->name[i] = name[i];
    t->ustack_va = (void*)user_sp;
    init_frame(t, entry, 0x0UL, user_sp, stack);
    set_ready(t);
    return t->id;
}

/* ---------------- fd table ---------------- */

int sched_fd_open(const char *path)
{
    unsigned int cpu = this_cpu();
    task_t *t = &tasks[cpu_cur[cpu]];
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
    unsigned int cpu = this_cpu();
    task_t *t = &tasks[cpu_cur[cpu]];
    if(fd < 3 || fd >= TASK_FD_MAX || !t->fds[fd].used) return -1;
    t->fds[fd].used = 0;
    t->fds[fd].node = 0;
    t->fds[fd].off = 0;
    return 0;
}

int sched_fd_read(int fd, void *buf, unsigned long len)
{
    unsigned int cpu = this_cpu();
    task_t *t = &tasks[cpu_cur[cpu]];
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

/* ---------------- process lifecycle ---------------- */

void sched_exit_current(int status)
{
    unsigned int cpu = this_cpu();
    unsigned long flags;

    spin_lock_irqsave(&sched_lock, &flags);
    task_t *t = &tasks[cpu_cur[cpu]];
    for(int fd=3; fd<TASK_FD_MAX; fd++) { t->fds[fd].used = 0; t->fds[fd].node = 0; t->fds[fd].off = 0; }
    t->exit_status = status;
    t->state = TASK_EXITING;
    spin_unlock_irqrestore(&sched_lock, flags);

    /* Destroy the user address space with no scheduler lock held: this frees
     * pages/ASID and broadcasts a TLB shootdown. */
    if(t->is_user) {
        if(t->as.active) mmu_as_destroy(&t->as);
        t->user_code_pa = 0;
        t->user_stack_pa = 0;
        t->ustack_va = 0;
    }

    spin_lock_irqsave(&sched_lock, &flags);
    t->state = TASK_DONE;
    int p = t->parent_id;
    if(p >= 0 && p < TASK_MAX && tasks[p].state == TASK_SLEEPING &&
       (tasks[p].wait_pid == -1 || tasks[p].wait_pid == t->id)) {
        tasks[p].state = TASK_READY;
        tasks[p].wait_pid = WAIT_NONE;
    }
    cpu_need_switch[cpu] = 1;
    spin_unlock_irqrestore(&sched_lock, flags);
}

int sched_fork(trap_frame_t *tf)
{
    task_t *cur = &tasks[sched_current_id()];
    if(!tf || !cur->is_user || !cur->as.active) return -1;
    task_t *t = slot_alloc();
    if(!t) return -2;
    void *stack = task_stack(t);
    if(!stack) { release_task(t); return -3; }

    int id = t->id;
    t->is_user = 1;
    t->is_idle = 0;
    t->parent_id = cur->id;
    for(int i=0;i<23 && cur->name[i];i++) t->name[i] = cur->name[i];
    for(int fd=0; fd<TASK_FD_MAX; fd++) t->fds[fd] = cur->fds[fd];

    if(mmu_as_create(&t->as, 0) != 0) { release_task(t); return -4; }
    if(mmu_as_clone(&t->as, &cur->as) != 0) {
        mmu_as_destroy(&t->as);
        release_task(t);
        return -5;
    }

    t->ustack_va = cur->ustack_va;
    t->frame = *tf;
    t->frame.x[0] = 0; /* fork() returns 0 in the child */
    t->frame.ksp = ((unsigned long)stack + TASK_STACK - TRAP_FRAME_ALLOC_SIZE) & ~15UL;
    kmemcpy((void*)t->frame.ksp, &t->frame, TRAP_FRAME_SAVE_SIZE);
    set_ready(t);

    unsigned long flags;
    spin_lock_irqsave(&sched_lock, &flags);
    fork_count++;
    spin_unlock_irqrestore(&sched_lock, flags);
    return id;
}

int sched_wait(int pid, int *status_out)
{
    unsigned int cpu = this_cpu();
    unsigned long flags;
    spin_lock_irqsave(&sched_lock, &flags);
    task_t *me = &tasks[cpu_cur[cpu]];
    me->wait_pid = pid;

    for(int i=0;i<TASK_MAX;i++) {
        if(i == cpu_cur[cpu]) continue;
        if(tasks[i].state != TASK_DONE) continue;
        if(tasks[i].running_on >= 0) continue;   /* still unwinding on a CPU */
        if(tasks[i].parent_id != cpu_cur[cpu]) continue;
        if(pid != -1 && pid != i) continue;
        if(status_out) *status_out = tasks[i].exit_status;
        int id = tasks[i].id;
        release_task_locked(&tasks[i]);
        me->wait_pid = WAIT_NONE;
        reap_count++;
        spin_unlock_irqrestore(&sched_lock, flags);
        return id;
    }

    for(int i=0;i<TASK_MAX;i++) {
        if(i == cpu_cur[cpu]) continue;
        if(tasks[i].state == TASK_UNUSED) continue;
        if(tasks[i].parent_id != cpu_cur[cpu]) continue;
        if(pid != -1 && pid != i) continue;
        /* Child exists but has not exited (or is still exiting). Sleep one
         * tick and retry. Set the sleep state under the same lock so a child
         * exit cannot be lost between the scan and the schedule. */
        me->wake_tick = timer_ticks() + 1;
        me->state = TASK_SLEEPING;
        cpu_need_switch[cpu] = 1;
        spin_unlock_irqrestore(&sched_lock, flags);
        return -2;
    }

    me->wait_pid = WAIT_NONE;
    spin_unlock_irqrestore(&sched_lock, flags);
    return -1; /* ECHILD */
}

int sched_reap_count(void) { return (int)reap_count; }
int sched_fork_count(void) { return (int)fork_count; }

/* Diagnostic: snapshot each CPU's current task without holding the scheduler
 * lock while printing. */
void sched_print_cpus(void)
{
    int cur[SMP_MAX];
    int state[SMP_MAX];
    unsigned long flags;
    spin_lock_irqsave(&sched_lock, &flags);
    for(unsigned int c=0;c<SMP_MAX;c++) {
        int id = cpu_cur[c];
        cur[c] = (id >= 0 && id < TASK_MAX) ? id : -1;
        state[c] = (cur[c] >= 0) ? (int)tasks[cur[c]].state : (int)TASK_UNUSED;
    }
    spin_unlock_irqrestore(&sched_lock, flags);
    for(unsigned int c=0;c<SMP_MAX;c++)
        kprintf("  cpu%u: task %d state %d\n", c, cur[c], state[c]);
}

void sched_mark_sleeping(unsigned long ticks)
{
    unsigned int cpu = this_cpu();
    unsigned long flags;
    spin_lock_irqsave(&sched_lock, &flags);
    task_t *t = &tasks[cpu_cur[cpu]];
    t->wake_tick = timer_ticks() + ticks;
    t->state = TASK_SLEEPING;
    cpu_need_switch[cpu] = 1;
    spin_unlock_irqrestore(&sched_lock, flags);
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

static void idle_entry(void)
{
    __asm__ volatile("msr daifclr, #2" ::: "memory");
    for(;;) {
        __asm__ volatile("wfe" ::: "memory");
    }
}

/* ---------------- diagnostics / commands ---------------- */

void cmd_ps(void)
{
    int me = sched_current_id();
    kprintf("ID STATE   U TICKS NAME\n");
    for(int i=0;i<TASK_MAX;i++) {
        if(tasks[i].state == TASK_UNUSED) continue;
        const char *st="unused";
        switch(tasks[i].state){
            case TASK_READY: st="ready"; break;
            case TASK_RUNNING: st="run"; break;
            case TASK_SLEEPING: st="sleep"; break;
            case TASK_DONE: st="done"; break;
            case TASK_INIT: st="init"; break;
            case TASK_EXITING: st="exit"; break;
            default: break;
        }
        kprintf("%d  %s  %d %lu  %s ppid=%d status=%d%s\n", tasks[i].id, st,
                tasks[i].is_user, tasks[i].ticks_run, tasks[i].name,
                tasks[i].parent_id, tasks[i].exit_status,
                i==me?" *":"");
    }
}

static void demo_task(void *arg)
{
    int n = (int)(unsigned long)arg;
    for(int i=0;i<n;i++) {
        kprintf("[k%d cpu%u] tick %d\n", sched_current_id(), smp_cpu_id(), i);
        sched_sleep_ticks(10);
    }
    kprintf("[k%d cpu%u] done\n", sched_current_id(), smp_cpu_id());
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
