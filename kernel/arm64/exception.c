#include "uart.h"
#include "lib.h"
#include "trap.h"
#include "syscall.h"
#include "sched.h"
#include "probe.h"

static void puthex(unsigned long v)
{
    static const char h[] = "0123456789abcdef";
    char buf[19]; int i;
    buf[0]='0'; buf[1]='x';
    for(i=0;i<16;i++) buf[2+i]=h[(v>>((15-i)*4))&0xF];
    buf[18]=0;
    uart_puts(buf);
}

static const char *vec_name(unsigned long t)
{
    static const char *names[] = {
        "SP0_SYNC","SP0_IRQ","SP0_FIQ","SP0_SERR",
        "SPX_SYNC","SPX_IRQ","SPX_FIQ","SPX_SERR",
        "A64_SYNC","A64_IRQ","A64_FIQ","A64_SERR",
        "A32_SYNC","A32_IRQ","A32_FIQ","A32_SERR"
    };
    if (t < 16) return names[t];
    return "UNKNOWN";
}

static int is_el0_tf(const trap_frame_t *tf)
{
    return (tf->spsr & 0xFUL) == 0UL;
}

static void dump_exception(unsigned long type, trap_frame_t *tf, int fatal)
{
    unsigned long ec = (tf->esr >> 26) & 0x3f;
    int sync = (type == 0 || type == 4 || type == 8 || type == 12);
    uart_puts("\n*** EXCEPTION ***\n");
    uart_puts("type: "); uart_puts(vec_name(type)); uart_puts("\n");
    uart_puts("pid:  "); puthex((unsigned long)sched_current_id()); uart_puts("\n");
    uart_puts("ELR:  "); puthex(tf->elr); uart_puts("\n");
    uart_puts("SPSR: "); puthex(tf->spsr); uart_puts("\n");
    if(sync) {
        uart_puts("ESR:  "); puthex(tf->esr); uart_puts("\n");
        uart_puts("EC:   "); puthex(ec); uart_puts("\n");
        uart_puts("FAR:  "); puthex(tf->far); uart_puts("\n");
    } else {
        uart_puts("ESR/FAR: (not valid for async exception)\n");
    }
    uart_puts("x0:   "); puthex(tf->x[0]); uart_puts(" x1: "); puthex(tf->x[1]); uart_puts("\n");
    uart_puts("x30:  "); puthex(tf->x[30]); uart_puts("\n");
    uart_puts("SP0:  "); puthex(tf->sp_el0); uart_puts("\n");
    uart_puts(fatal ? "System halted.\n" : "User task terminated.\n");
}

void exception_handler(unsigned long type, trap_frame_t *tf)
{
    unsigned long ec = (tf->esr >> 26) & 0x3f;

    /* Early-boot RAM probing: resume after a faulting data abort. */
    if((ec == 0x24 || ec == 0x25) && probe_data_abort(tf)) return;

    /* SVC from AArch64: EC=0x15, works from EL1h kernel tasks and EL0 tasks. */
    if(ec == 0x15) {
        /* On AArch64 ELR already holds the address after SVC. A blocking
         * syscall that wants to re-run the SVC subtracts 4 itself. */
        unsigned long ret = syscall_dispatch(tf->x[0], tf->x[1], tf->x[2],
                                             tf->x[3], tf->x[4], tf);
        if(ret != SYS_RETRY) tf->x[0] = ret;
        return;
    }

    /* Stage 01: isolate recoverable EL0 faults to the offending process. */
    if(is_el0_tf(tf) && (type == 8 || type == 9 || type == 10 || type == 11)) {
        dump_exception(type, tf, 0);
        sched_exit_current(128);
        sched_schedule(tf);
        return;
    }

    dump_exception(type, tf, 1);
    for(;;) __asm__ volatile("wfe");
}
