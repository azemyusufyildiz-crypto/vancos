#include "syscall.h"
#include "lib.h"
#include "uart.h"
#include "sched.h"

/* SVC ABI: x0 = syscall number, x1-x4 = arguments, x0 = return value.
 * EL1 kernel tasks and EL0 user tasks use the same dispatch path. */

static const char *svc_name(unsigned long n)
{
    switch(n){
        case SYS_WRITE:   return "write";
        case SYS_EXIT:    return "exit";
        case SYS_GETPID:  return "getpid";
        case SYS_YIELD:   return "yield";
        case SYS_SLEEP:   return "sleep";
        case SYS_MEMINFO: return "meminfo";
        case SYS_OPEN:    return "open";
        case SYS_CLOSE:   return "close";
        case SYS_READ:    return "read";
        default: return "unknown";
    }
}

static int is_el0(trap_frame_t *tf)
{
    return (tf->spsr & 0xFUL) == 0UL;
}

static int valid_user_range(unsigned long addr, unsigned long len)
{
    if(len == 0) return 1;
    if(addr < USER_VA_BASE) return 0;
    if(addr >= USER_VA_BASE + USER_VA_SPAN) return 0;
    if(len > USER_VA_BASE + USER_VA_SPAN - addr) return 0;
    return 1;
}

unsigned long syscall_dispatch(unsigned long n, unsigned long a0,
                               unsigned long a1, unsigned long a2,
                               unsigned long a3, trap_frame_t *tf)
{
    (void)a2; (void)a3;

    if(n == SYS_WRITE) {
        /* Compat: old ABI (buf,len) or new (fd,buf,len). */
        unsigned long fd, buf, len;
        if(a0 == 1 || a0 == 2) { fd=a0; buf=a1; len=a2; }
        else { fd=1; buf=a0; len=a1; }
        (void)fd;
        if(tf && is_el0(tf) && !valid_user_range(buf, len))
            return (unsigned long)-1; /* EFAULT */
        const char *s = (const char*)buf;
        for(unsigned long i=0;i<len;i++) uart_putc(s[i]);
        return len;
    }

    if(n == SYS_GETPID)
        return (unsigned long)sched_current_id();

    if(n == SYS_MEMINFO) {
        if(tf && is_el0(tf)) return (unsigned long)-1; /* EPERM */
        kprintf("[svc] meminfo: pid=%d\n", sched_current_id());
        return 0;
    }

    if(!tf) {
        /* Direct shell test: no trap frame to switch from. */
        if(n == SYS_EXIT) { kprintf("[svc] exit requested (test only)\n"); return 0; }
        if(n == SYS_YIELD) { kprintf("[svc] yield requested (test only)\n"); return 0; }
        if(n == SYS_SLEEP) { kprintf("[svc] sleep %lu ms (test only)\n", a0); return 0; }
        return (unsigned long)-1;
    }

    if(n == SYS_SLEEP) {
        unsigned long ticks = (a0 * 100UL) / 1000UL;
        if(ticks == 0) ticks = 1;
        sched_mark_sleeping(ticks);
        sched_schedule(tf);
        return 0;
    }

    if(n == SYS_OPEN) {
        if(!tf || !is_el0(tf)) return (unsigned long)-1;
        if(!valid_user_range(a0, 1)) return (unsigned long)-1;
        extern int sched_fd_open(const char *path);
        return (unsigned long)(long)sched_fd_open((const char*)a0);
    }
    if(n == SYS_CLOSE) {
        if(!tf || !is_el0(tf)) return (unsigned long)-1;
        extern int sched_fd_close(int fd);
        return (unsigned long)(long)sched_fd_close((int)a0);
    }
    if(n == SYS_READ) {
        if(!tf || !is_el0(tf)) return (unsigned long)-1;
        if(!valid_user_range(a1, a2)) return (unsigned long)-1;
        extern int sched_fd_read(int fd, void *buf, unsigned long len);
        return (unsigned long)(long)sched_fd_read((int)a0, (void*)a1, a2);
    }

    if(n == SYS_YIELD) {
        sched_schedule(tf);
        return 0;
    }

    if(n == SYS_EXIT) {
        sched_exit_current();
        sched_schedule(tf);
        return tf->x[0];
    }

    /* Experimental: stale I-cache on QEMU can trigger SVC EC on a non-SVC insn.
     * Safer fallback: terminate EL0 task instead of executing random data. */
    if(tf && is_el0(tf) && tf->elr >= USER_VA_BASE && tf->elr < USER_VA_BASE + USER_VA_SPAN) {
        unsigned int ins = *(volatile unsigned int*)tf->elr;
        if((ins & 0xffe0001f) != 0xd4000001) {
            sched_exit_current();
            sched_schedule(tf);
            return 0;
        }
    }
    kprintf("[svc] bad syscall %lu (%s)\n", n, svc_name(n));
    if(tf && is_el0(tf)) {
        sched_exit_current();
        sched_schedule(tf);
        return tf->x[0];
    }
    return (unsigned long)-1; /* ENOSYS */
}

void syscall_init(void)
{
    /* VBAR/SVC routing is installed by vectors.S before kernel_main. */
    kprintf("syscall: SVC ABI write/getpid/exit/yield/sleep/meminfo/open/close/read\n");
}

void cmd_syscall_test(void)
{
    kprintf("syscall test: direct EL1 dispatcher checks\n");
    syscall_dispatch(SYS_WRITE, (unsigned long)"hello-from-svc\n", 15, 0, 0, (trap_frame_t*)0);
    kprintf("syscall test: getpid=%lu\n", syscall_dispatch(SYS_GETPID, 0, 0, 0, 0, (trap_frame_t*)0));
    kprintf("syscall test: use 'spawnuser' for a real EL0 SVC task\n");
}
