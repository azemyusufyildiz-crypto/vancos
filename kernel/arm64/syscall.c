#include "syscall.h"
#include "lib.h"
#include "uart.h"

/* Minimal SVC handler scaffold. Full EL0 user task needs ELR/SPSR/SP_EL0 setup + MMU/user pages.
 * For now: handle SVC from EL1 for testing handler path. */

static const char *svc_name(unsigned long n)
{
    switch(n){
        case 0: return "write";
        case 1: return "exit";
        case 2: return "getpid";
        default: return "unknown";
    }
}

unsigned long syscall_dispatch(unsigned long n, unsigned long a0, unsigned long a1, unsigned long a2)
{
    kprintf("[svc] n=%lu(%s) a0=%lx a1=%lx a2=%lx\n", n, svc_name(n), a0, a1, a2);
    if(n==0) { /* write: a0=ptr, a1=len - only safe for kernel pointers in this test */ 
        const char *s=(const char*)a0; for(unsigned long i=0;i<a1;i++) uart_putc(s[i]); 
        return a1;
    }
    if(n==2) return 0;
    if(n==1) { kprintf("[svc] exit requested\n"); return 0; }
    return (unsigned long)-1;
}

void syscall_init(void)
{
    /* SVC from EL1 is caught by current vectors as sync exception; full routing TODO. */
}

void cmd_syscall_test(void)
{
    kprintf("syscall test: invoking dispatcher directly (EL1 scaffold)\n");
    syscall_dispatch(0, (unsigned long)"hello-from-svc\n", 15, 0);
    syscall_dispatch(2, 0, 0, 0);
    kprintf("syscall test: EL0 SVC path not enabled yet (needs MMU/user task)\n");
}
