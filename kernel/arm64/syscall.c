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

#define MAP_FIXED 0x10UL
#define SYS_EAGAIN_OR_EWOULDBLOCK 11UL

static unsigned long page_up(unsigned long v)
{
    if(v > ~0UL - 0xFFFUL) return 0;
    return (v + 0xFFFUL) & ~0xFFFUL;
}

static int mmap_range_free(mmu_as_t *as, unsigned long va, unsigned long len)
{
    for(unsigned long p=va; p<va+len; p+=MMU_PAGE_SIZE)
        if(mmu_as_present(as, p)) return 0;
    return 1;
}

static unsigned long mmap_find_free(mmu_as_t *as, unsigned long len,
                                    unsigned long hint, int fixed)
{
    unsigned long lo = MMU_USER_MMAP_BASE;
    unsigned long hi = MMU_USER_MMAP_END;
    if(len > hi - lo) return 0;
    if(fixed) {
        if(hint < lo || hint > hi - len) return 0;
        return mmap_range_free(as, hint, len) ? hint : 0;
    }
    if(hint && hint >= lo && hint <= hi - len && mmap_range_free(as, hint, len))
        return hint;
    for(unsigned long va = hi - len; ; va -= MMU_PAGE_SIZE) {
        if(mmap_range_free(as, va, len)) return va;
        if(va == lo) break;
    }
    return 0;
}

static int mmap_map_range(mmu_as_t *as, unsigned long va, unsigned long len,
                          int writable, int executable)
{
    unsigned long p = va;
    for(; p<va+len; p+=MMU_PAGE_SIZE) {
        void *pa = pmm_alloc_page();
        if(!pa) break;
        kmemset(pa, 0, MMU_PAGE_SIZE);
        if(mmu_as_map(as, p, (unsigned long)pa, writable, executable) != 0) {
            pmm_free_page(pa);
            break;
        }
    }
    if(p == va + len) return 0;
    /* Roll back pages mapped by this call only. */
    for(unsigned long q=va; q<p; q+=MMU_PAGE_SIZE) {
        unsigned long pa = 0;
        if(mmu_as_take_page(as, q, &pa) == 0) pmm_free_page((void*)pa);
    }
    return -1;
}

static void mmap_unmap_range(mmu_as_t *as, unsigned long va, unsigned long len)
{
    for(unsigned long p=va; p<va+len; p+=MMU_PAGE_SIZE) {
        unsigned long pa = 0;
        if(mmu_as_take_page(as, p, &pa) == 0 && pa) pmm_free_page((void*)pa);
    }
}

static unsigned long sys_brk(unsigned long newbrk)
{
    mmu_as_t *as = mmu_current_as();
    if(!as || !as->active) return 0;
    if(!as->brk) as->brk = MMU_USER_BRK_BASE;
    if(newbrk == 0) return as->brk;
    if(newbrk < MMU_USER_BRK_BASE || newbrk > MMU_USER_MMAP_END) return as->brk;

    unsigned long old_end = page_up(as->brk);
    unsigned long new_end = page_up(newbrk);
    if(!old_end || !new_end) return as->brk;

    if(newbrk > as->brk) {
        unsigned long p = old_end;
        for(; p<new_end; p+=MMU_PAGE_SIZE) {
            if(mmu_as_present(as, p)) break;
            void *pa = pmm_alloc_page();
            if(!pa) break;
            kmemset(pa, 0, MMU_PAGE_SIZE);
            if(mmu_as_map(as, p, (unsigned long)pa, 1, 0) != 0) {
                pmm_free_page(pa);
                break;
            }
        }
        if(p != new_end) {
            mmap_unmap_range(as, old_end, p - old_end);
            return as->brk;
        }
    } else if(newbrk < as->brk) {
        mmap_unmap_range(as, new_end, old_end - new_end);
    }
    as->brk = newbrk;
    return as->brk;
}

unsigned long syscall_dispatch(unsigned long n, unsigned long a0,
                               unsigned long a1, unsigned long a2,
                               unsigned long a3, trap_frame_t *tf)
{
    if(n == SYS_WRITE) {
        unsigned long fd, buf, len;
        if(a0 == 1 || a0 == 2) { fd=a0; buf=a1; len=a2; }
        else { fd=1; buf=a0; len=a1; }
        if(fd != 1 && fd != 2) return sys_err(SYS_EINVAL);
        if(!user_range_ok(tf, buf, len, 0)) return sys_err(SYS_EFAULT);
        const char *s = (const char*)buf;
        uart_write(s, len);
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
    if(n == SYS_MMAP || n == SYS_MUNMAP || n == SYS_BRK) {
        if(tf && !is_el0(tf)) return sys_err(SYS_EPERM);
        if(n == SYS_MMAP) {
            unsigned long hint = a0, len = a1, prot = a2, flags = a3;
            if(len == 0) return sys_err(SYS_EINVAL);
            unsigned long rounded;
            if(__builtin_add_overflow(len, 0xFFFUL, &rounded)) return sys_err(SYS_ENOMEM);
            rounded &= ~0xFFFUL;
            if(rounded > MMU_USER_MMAP_END - MMU_USER_MMAP_BASE) return sys_err(SYS_ENOMEM);
            if(prot & ~7UL) return sys_err(SYS_EINVAL);
            if(!prot) prot = 3UL; /* default read/write */
            int writable = (prot & 2UL) != 0;
            int executable = (prot & 4UL) != 0;
            if(writable && executable) return sys_err(SYS_EINVAL);
            mmu_as_t *as = mmu_current_as();
            if(!as || !as->active) return sys_err(SYS_EINVAL);
            unsigned long va = mmap_find_free(as, rounded, hint & ~0xFFFUL, (flags & MAP_FIXED) != 0);
            if(!va) return sys_err(SYS_ENOMEM);
            if(mmap_map_range(as, va, rounded, writable, executable) != 0)
                return sys_err(SYS_ENOMEM);
            return va;
        }
        if(n == SYS_MUNMAP) {
            unsigned long addr = a0, len = a1;
            if(len == 0) return 0;
            unsigned long rounded;
            if(__builtin_add_overflow(len, 0xFFFUL, &rounded)) return sys_err(SYS_EINVAL);
            rounded &= ~0xFFFUL;
            if(addr & 0xFFFUL) return sys_err(SYS_EINVAL);
            if(addr < MMU_USER_MMAP_BASE || addr > MMU_USER_MMAP_END) return sys_err(SYS_EINVAL);
            if(rounded > MMU_USER_MMAP_END - addr) return sys_err(SYS_EINVAL);
            mmu_as_t *as = mmu_current_as();
            if(!as || !as->active) return sys_err(SYS_EINVAL);
            mmap_unmap_range(as, addr, rounded);
            return 0;
        }
        return sys_brk(a0);
    }
    if(n == SYS_FORK) {
        if(tf && !is_el0(tf)) return sys_err(SYS_EPERM);
        int r = sched_fork(tf);
        return r < 0 ? sys_err(SYS_ENOMEM) : (unsigned long)r;
    }
    if(n == SYS_WAIT) {
        if(tf && !is_el0(tf)) return sys_err(SYS_EPERM);
        long pid = (long)a0;
        for(;;) {
            int st = 0;
            int r = sched_wait((int)pid, &st);
            if(r > 0) {
                if(a1) {
                    if(!user_range_ok(tf, a1, sizeof(int), 1)) return sys_err(SYS_EFAULT);
                    *(int*)a1 = st;
                }
                return (unsigned long)r;
            }
            if(r == -1) return sys_err(SYS_ECHILD);
            /* -2: child is still alive. Rewind the SVC and retry wait() after
             * the timer wakes us. sched_wait already put us to sleep under
             * the scheduler lock, so a concurrent child exit is not lost. */
            if(!tf) return sys_err(SYS_EAGAIN_OR_EWOULDBLOCK);
            tf->elr -= 4;
            tf->x[0] = SYS_WAIT;
            sched_schedule(tf);
            return SYS_RETRY;
        }
    }
    if(n == SYS_SPAWN) {
        if(tf && !is_el0(tf)) return sys_err(SYS_EPERM);
        if(!user_cstr_ok(tf, a0, 128)) return sys_err(SYS_EFAULT);
        /* The loader switches address spaces; copy the path into kernel RAM
         * first so it stays readable under every AS. */
        char kpath[128];
        const char *p = (const char*)a0;
        if(tf && is_el0(tf)) {
            int i = 0;
            for(; i<127 && ((const char*)a0)[i]; i++) kpath[i] = ((const char*)a0)[i];
            kpath[i] = 0;
            p = kpath;
        }
        extern int elf64_exec_ramfs(const char *path);
        int r = elf64_exec_ramfs(p);
        return r < 0 ? sys_err(SYS_ENOENT) : (unsigned long)r;
    }
    if(n == SYS_EXEC) {
        if(tf && !is_el0(tf)) return sys_err(SYS_EPERM);
        if(!tf) return sys_err(SYS_ENOSYS);
        if(!user_cstr_ok(tf, a0, 128)) return sys_err(SYS_EFAULT);
        char kpath[128];
        int i = 0;
        for(; i<127 && ((const char*)a0)[i]; i++) kpath[i] = ((const char*)a0)[i];
        kpath[i] = 0;
        extern int elf64_exec_replace(const char *path, trap_frame_t *tf);
        int r = elf64_exec_replace(kpath, tf);
        return r < 0 ? sys_err(SYS_ENOENT) : 0;
    }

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
        sched_exit_current((int)a0);
        sched_schedule(tf);
        return 0;
    }

    unsigned long svc_elr = tf ? tf->elr - 4 : 0;
    if(is_el0(tf) && svc_elr >= USER_VA_BASE && svc_elr < USER_VA_BASE + USER_VA_SPAN) {
        unsigned int ins = *(volatile unsigned int*)svc_elr;
        if((ins & 0xffe0001f) != 0xd4000001) {
            sched_exit_current(38);
            sched_schedule(tf);
            return 0;
        }
    }
    kprintf("[svc] bad syscall %lu (%s)\n", n, svc_name(n));
    if(is_el0(tf)) { sched_exit_current(38); sched_schedule(tf); return sys_err(SYS_ENOSYS); }
    return sys_err(SYS_ENOSYS);
}


void syscall_init(void)
{
    kprintf("syscall: ABI v0.2-stage02 write/exit/getpid/yield/sleep/meminfo/open/close/read/gettime/mmap/munmap/brk/fork/wait/spawn/exec\n");
}

void cmd_syscall_test(void)
{
    kprintf("syscall test: direct EL1 dispatcher checks\n");
    syscall_dispatch(SYS_WRITE, (unsigned long)"hello-from-svc\n", 15, 0, 0, (trap_frame_t*)0);
    kprintf("syscall test: getpid=%lu\n", syscall_dispatch(SYS_GETPID, 0, 0, 0, 0, (trap_frame_t*)0));
    kprintf("syscall test: gettime=%lu ms\n", syscall_dispatch(SYS_GETTIME, 0, 0, 0, 0, (trap_frame_t*)0));
    kprintf("syscall test: fork=%ld (needs an EL0 frame)\n", (long)syscall_dispatch(SYS_FORK, 0, 0, 0, 0, (trap_frame_t*)0));
    kprintf("syscall test: wait=%ld (needs an EL0 frame)\n", (long)syscall_dispatch(SYS_WAIT, (unsigned long)-1, 0, 0, 0, (trap_frame_t*)0));
}
