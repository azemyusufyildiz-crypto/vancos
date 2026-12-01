#include "uart.h"
#include "lib.h"

unsigned long syscall_dispatch(unsigned long n, unsigned long a0, unsigned long a1, unsigned long a2);

struct trap_frame {
    unsigned long x[31];
    unsigned long elr;
    unsigned long spsr;
    unsigned long esr;
    unsigned long far;
};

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

void exception_handler(unsigned long type, struct trap_frame *tf)
{
    unsigned long ec = (tf->esr >> 26) & 0x3f;
    /* SVC from AArch64: EC 0x15 (EL1) or 0x15 from lower EL AArch64 is 0x15; EL0 SVC is 0x15 too.
     * Here we handle any SVC if coming as sync. */
    if(ec == 0x15) {
        unsigned long ret = syscall_dispatch(tf->x[0], tf->x[1], tf->x[2], tf->x[3]);
        tf->x[0] = ret;
        tf->elr += 4; /* skip svc instruction */
        return;
    }
    uart_puts("\n*** EXCEPTION ***\n");
    uart_puts("type: "); uart_puts(vec_name(type)); uart_puts("\n");
    uart_puts("ELR:  "); puthex(tf->elr); uart_puts("\n");
    uart_puts("SPSR: "); puthex(tf->spsr); uart_puts("\n");
    uart_puts("ESR:  "); puthex(tf->esr); uart_puts("\n");
    uart_puts("EC:   "); puthex(ec); uart_puts("\n");
    uart_puts("FAR:  "); puthex(tf->far); uart_puts("\n");
    uart_puts("x30:  "); puthex(tf->x[30]); uart_puts("\n");
    uart_puts("System halted.\n");
    for(;;) __asm__ volatile("wfe");
}
