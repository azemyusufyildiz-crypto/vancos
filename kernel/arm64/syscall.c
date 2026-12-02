#include "syscall.h"
#include "lib.h"
#include "uart.h"
#include "sched.h"
#include "mmu.h"
#include "pmm.h"
#include "timer.h"

/* SVC ABI: x0=syscall, x1-x4=args, x0=return. Negative return = -errno. */

static unsigned long sys_err(unsigned long e) { return (unsigned long)(-(long)e); }

static const char *svc_name(unsigned long n)
{
    switch(n){
        case SYS_WRITE: return "write"; case SYS_EXIT: return "exit"; case SYS_GETPID: return "getpid";
        case SYS_YIELD: return "yield"; case SYS_SLEEP: return "sleep"; case SYS_MEMINFO: return "meminfo";
        case SYS_OPEN: return "open"; case SYS_CLOSE: return "close"; case SYS_READ: return "read";
        case SYS_MMAP: return "mmap"; case SYS_MUNMAP: return "munmap"; case SYS_BRK: return "brk";
        case SYS_GETTIME: return "gettime"; case SYS_FORK: return "fork"; case SYS_EXEC: return "exec";
        case SYS_WAIT: return "wait"; case SYS_SPAWN: return "spawn"; default: return "unknown";
    }
}

static int is_el0(trap_frame_t *tf) { return tf && (tf->spsr & 0xFUL) == 0UL; }

static int user_range_ok(trap_frame_t *tf, unsigned long addr, unsigned long len, int write)
{
    if(!tf || !is_el0(tf)) return 1; /* kernel-originated direct call */
    if(len == 0) return 1;
    if(!mmu_user_addr_valid(addr, len, write)) return 0;
    return 1;
}

static int user_cstr_ok(trap_frame_t *tf, unsigned long addr, unsigned long max)
{
    if(!tf || !is_el0(tf)) return 1;
    for(unsigned long i=0;i<max;i++) {
        unsigned long p = addr + i;
        if(!mmu_user_addr_valid(p, 1, 0)) return 0;
        if(((const char*)p)[0] == 0) return 1;
    }
    return 0;
}

unsigned long syscall_dispatch(unsigned long n, unsigned long a0,
                               unsigned long a1, unsigned long a2,
                               unsigned long a3, trap_frame_t *tf)
{
    (void)a3;
    if(n == SYS_WRITE) {
        unsigned long fd, buf, len;
        if(a0 == 1 || a0 == 2) { fd=a0; buf=a1; len=a2; }
        else { fd=1; buf=a0; len=a1; }
        if(fd != 1 && fd != 2) return sys_err(SYS_EINVAL);
        if(!user_range_ok(tf, buf, len, 0)) return sys_err(SYS_EFAULT);
        const char *s = (const char*)buf;
        for(unsigned long i=0;i<len;i++) uart_putc(s[i]);
        return len;
    }
    if(n == SYS_GETPID) return (unsigned long)sched_current_id();
    if(n == SYS_MEMINFO) {
        if(is_el0(tf)) return sys_err(SYS_EPERM);
        pmm_stats_t ps; pmm_get_stats(&ps);
        kprintf("[svc] meminfo pid=%d pmm_used=%lu pmm_free=%lu\n", sched_current_id(), ps.used, ps.free);
        return 0;
    }
    if(n == SYS_GETTIME) {
        unsigned long ms = timer_ticks() * 10UL;
        if(a0 && is_el0(tf)) {
            if(!user_range_ok(tf, a0, 16, 1)) return sys_err(SYS_EFAULT);
            unsigned long *ts = (unsigned long*)a0;
            ts[0] = ms / 1000UL;
            ts[1] = (ms % 1000UL) * 1000000UL;
        }
        return ms;
    }
    if(n == SYS_MMAP || n == SYS_MUNMAP || n == SYS_BRK)
        return sys_err(SYS_ENOSYS);
    if(n == SYS_FORK || n == SYS_EXEC || n == SYS_WAIT || n == SYS_SPAWN)
        return sys_err(SYS_ENOSYS);

    if(!tf) {
        if(n == SYS_EXIT || n == SYS_YIELD) return 0;
        if(n == SYS_SLEEP) return 0;
        return sys_err(SYS_ENOSYS);
    }

    if(n == SYS_SLEEP) {
        unsigned long ticks = (a0 * 100UL) / 1000UL;
        if(ticks == 0) ticks = 1;
        sched_mark_sleeping(ticks);
        sched_schedule(tf);
        return 0;
    }
    if(n == SYS_OPEN) {
        if(!is_el0(tf)) return sys_err(SYS_EPERM);
        if(!user_cstr_ok(tf, a0, 128)) return sys_err(SYS_EFAULT);
        extern int sched_fd_open(const char *path);
        int r = sched_fd_open((const char*)a0);
        return r < 0 ? sys_err(SYS_ENOENT) : (unsigned long)r;
    }
    if(n == SYS_CLOSE) {
        if(!is_el0(tf)) return sys_err(SYS_EPERM);
        extern int sched_fd_close(int fd);
        int r = sched_fd_close((int)a0);
        return r < 0 ? sys_err(SYS_EINVAL) : 0;
    }
    if(n == SYS_READ) {
        if(!is_el0(tf)) return sys_err(SYS_EPERM);
        if(!user_range_ok(tf, a1, a2, 1)) return sys_err(SYS_EFAULT);
        extern int sched_fd_read(int fd, void *buf, unsigned long len);
        int r = sched_fd_read((int)a0, (void*)a1, a2);
        return r < 0 ? sys_err(SYS_EINVAL) : (unsigned long)r;
    }
    if(n == SYS_YIELD) { sched_schedule(tf); return 0; }
    if(n == SYS_EXIT) {
        sched_exit_current();
        sched_schedule(tf);
        return 0;
    }

    if(is_el0(tf) && tf->elr >= USER_VA_BASE && tf->elr < USER_VA_BASE + USER_VA_SPAN) {
        unsigned int ins = *(volatile unsigned int*)tf->elr;
        if((ins & 0xffe0001f) != 0xd4000001) {
            sched_exit_current();
            sched_schedule(tf);
            return 0;
        }
    }
    kprintf("[svc] bad syscall %lu (%s)\n", n, svc_name(n));
    if(is_el0(tf)) { sched_exit_current(); sched_schedule(tf); return sys_err(SYS_ENOSYS); }
    return sys_err(SYS_ENOSYS);
}


void syscall_init(void)
{
    kprintf("syscall: ABI v0.1-stage01 write/exit/getpid/yield/sleep/meminfo/open/close/read/gettime + stubs\n");
}

void cmd_syscall_test(void)
{
    kprintf("syscall test: direct EL1 dispatcher checks\n");
    syscall_dispatch(SYS_WRITE, (unsigned long)"hello-from-svc\n", 15, 0, 0, (trap_frame_t*)0);
    kprintf("syscall test: getpid=%lu\n", syscall_dispatch(SYS_GETPID, 0, 0, 0, 0, (trap_frame_t*)0));
    kprintf("syscall test: gettime=%lu ms\n", syscall_dispatch(SYS_GETTIME, 0, 0, 0, 0, (trap_frame_t*)0));
    kprintf("syscall test: mmap=%ld (expect -ENOSYS)\n", (long)syscall_dispatch(SYS_MMAP, 0, 0, 0, 0, (trap_frame_t*)0));
}
