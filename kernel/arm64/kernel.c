#include "uart.h"

#define VERSION "0.1-arm64-dev"

static int streq(const char *a, const char *b) { while(*a && *b){ if(*a!=*b) return 0; a++; b++; } return *a==*b; }
static int starts(const char *s, const char *p) { while(*p){ if(*s++!=*p++) return 0; } return 1; }

static void puthex(unsigned long v)
{
    static const char h[] = "0123456789abcdef";
    char buf[19];
    int i;
    buf[0]='0'; buf[1]='x';
    for(i=0;i<16;i++) buf[2+i]=h[(v >> ((15-i)*4)) & 0xF];
    buf[18]=0;
    uart_puts(buf);
}

static unsigned long read_cntpct(void)
{
    unsigned long v;
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(v));
    return v;
}
static unsigned long read_cntfrq(void)
{
    unsigned long v;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(v));
    return v;
}

static void cmd_help(void)
{
    uart_puts("Commands:\n");
    uart_puts("  help     - show this help\n");
    uart_puts("  ver      - version info\n");
    uart_puts("  uname    - kernel/arch info\n");
    uart_puts("  echo ... - print text\n");
    uart_puts("  clear    - clear screen\n");
    uart_puts("  ticks    - timer counter/frequency\n");
    uart_puts("  meminfo  - basic memory info\n");
    uart_puts("  panic    - trigger exception test\n");
    uart_puts("  halt     - stop CPU (WFE loop)\n");
}

static void cmd_meminfo(void)
{
    extern char __bss_start[], __bss_end[], __stack_top[], __end[];
    uart_puts("Memory (linker symbols):\n");
    uart_puts("  bss_start: "); puthex((unsigned long)__bss_start); uart_puts("\n");
    uart_puts("  bss_end:   "); puthex((unsigned long)__bss_end); uart_puts("\n");
    uart_puts("  end:       "); puthex((unsigned long)__end); uart_puts("\n");
    uart_puts("  stack_top: "); puthex((unsigned long)__stack_top); uart_puts("\n");
}

static void cmd_ticks(void)
{
    unsigned long f = read_cntfrq();
    unsigned long p = read_cntpct();
    uart_puts("cntfrq:  "); puthex(f); uart_puts("\n");
    uart_puts("cntpct:  "); puthex(p); uart_puts("\n");
}

static void run_cmd(char *line)
{
    while (*line == ' ') line++;
    if (*line == 0) return;
    if (streq(line, "help")) { cmd_help(); return; }
    if (streq(line, "ver")) { uart_puts("VancOs ARM64 kernel " VERSION "\n"); return; }
    if (streq(line, "uname")) { uart_puts("VancOs arm64 aarch64 QEMU-virt\n"); return; }
    if (streq(line, "clear")) { uart_puts("\033[2J\033[H"); return; }
    if (streq(line, "ticks")) { cmd_ticks(); return; }
    if (streq(line, "meminfo")) { cmd_meminfo(); return; }
    if (streq(line, "halt")) { uart_puts("Halting.\n"); for(;;) __asm__ volatile("wfe"); }
    if (streq(line, "panic")) { uart_puts("Triggering exception...\n"); __asm__ volatile("brk #1"); return; }
    if (starts(line, "echo ")) { uart_puts(line+5); uart_puts("\n"); return; }
    uart_puts("unknown command: "); uart_puts(line); uart_puts(" (try help)\n");
}

void kernel_main(void)
{
    char line[128];
    unsigned int n = 0;

    uart_init();
    uart_puts("\nVancOs ARM64 kernel " VERSION "\n");
    uart_puts("PL011 UART @ 0x09000000\n");
    uart_puts("Type 'help' for commands.\n\n");

    uart_puts("vancos-arm64# ");
    for (;;) {
        char c = uart_getc();
        if (c == '\r' || c == '\n') {
            uart_puts("\n");
            line[n] = 0;
            run_cmd(line);
            n = 0;
            uart_puts("vancos-arm64# ");
        } else if (c == 0x7f || c == 0x08) {
            if (n > 0) { n--; uart_puts("\b \b"); }
        } else if (c >= 32 && c < 127 && n < sizeof(line)-1) {
            line[n++] = c;
            uart_putc(c);
        }
    }
}
