#include "uart.h"

#define UART0_BASE 0x09000000UL
#define UART_DR    (*(volatile unsigned int *)(UART0_BASE + 0x00))
#define UART_FR    (*(volatile unsigned int *)(UART0_BASE + 0x18))
#define UART_IBRD  (*(volatile unsigned int *)(UART0_BASE + 0x24))
#define UART_FBRD  (*(volatile unsigned int *)(UART0_BASE + 0x28))
#define UART_LCRH  (*(volatile unsigned int *)(UART0_BASE + 0x2C))
#define UART_CR    (*(volatile unsigned int *)(UART0_BASE + 0x30))
#define UART_IMSC  (*(volatile unsigned int *)(UART0_BASE + 0x38))
#define UART_ICR   (*(volatile unsigned int *)(UART0_BASE + 0x44))

#define FR_TXFF (1u << 5)
#define FR_RXFE (1u << 4)

void uart_init(void)
{
    UART_CR = 0;
    UART_ICR = 0x7FF;
    UART_IBRD = 13;
    UART_FBRD = 1;
    UART_LCRH = (3u << 5) | (1u << 4); /* 8N1, FIFO enable */
    UART_IMSC = 0;
    UART_CR = (1u << 0) | (1u << 8) | (1u << 9); /* UARTEN, TXE, RXE */
}

#include "klog.h"

static inline unsigned long irq_save(void){ unsigned long daif; __asm__ volatile("mrs %0, daif":"=r"(daif)); __asm__ volatile("msr daifset,#2":::"memory"); return daif; }
static inline void irq_restore(unsigned long daif){ __asm__ volatile("msr daif,%0"::"r"(daif):"memory"); }

void uart_putc_raw(char c)
{
    while (UART_FR & FR_TXFF) { }
    UART_DR = (unsigned int)c;
}

void uart_putc(char c)
{
    unsigned long f = irq_save();
    klog_putc(c);
    if (c == '\n') uart_putc_raw('\r');
    uart_putc_raw(c);
    irq_restore(f);
}

void uart_puts(const char *s)
{
    while (*s) uart_putc(*s++);
}

int uart_getc_nonblock(void)
{
    if (UART_FR & FR_RXFE) return -1;
    return (int)(UART_DR & 0xFF);
}

char uart_getc(void)
{
    int c;
    while ((c = uart_getc_nonblock()) < 0) { }
    return (char)c;
}
