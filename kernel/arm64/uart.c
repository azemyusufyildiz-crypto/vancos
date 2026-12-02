#include "uart.h"
#include "klog.h"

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

#define TX_RING 4096u
static volatile char tx_ring[TX_RING];
static volatile unsigned tx_head;
static volatile unsigned tx_tail;
static volatile unsigned tx_count;

static inline unsigned long irq_save(void){ unsigned long daif; __asm__ volatile("mrs %0, daif":"=r"(daif)); __asm__ volatile("msr daifset,#2":::"memory"); return daif; }
static inline void irq_restore(unsigned long daif){ __asm__ volatile("msr daif,%0"::"r"(daif):"memory"); }

void uart_init(void)
{
    UART_CR = 0;
    UART_ICR = 0x7FF;
    UART_IBRD = 13;
    UART_FBRD = 1;
    UART_LCRH = (3u << 5) | (1u << 4); /* 8N1, FIFO enable */
    UART_IMSC = 0;
    UART_CR = (1u << 0) | (1u << 8) | (1u << 9); /* UARTEN, TXE, RXE */
    tx_head = tx_tail = tx_count = 0;
}

static void tx_push(char c)
{
    if(tx_count >= TX_RING) return; /* drop on overflow */
    tx_ring[tx_tail] = c;
    tx_tail = (tx_tail + 1u) % TX_RING;
    tx_count++;
}

void uart_flush(void)
{
    for(;;) {
        unsigned long f = irq_save();
        if(tx_count == 0 || (UART_FR & FR_TXFF)) { irq_restore(f); return; }
        char c = tx_ring[tx_head];
        tx_head = (tx_head + 1u) % TX_RING;
        tx_count--;
        irq_restore(f);
        UART_DR = (unsigned int)c;
    }
}

void uart_putc_raw(char c)
{
    while (UART_FR & FR_TXFF) { }
    UART_DR = (unsigned int)c;
}

void uart_putc(char c)
{
    unsigned long f = irq_save();
    klog_putc(c);
    if(c == '\n') tx_push('\r');
    tx_push(c);
    irq_restore(f);
    uart_flush();
}

void uart_puts(const char *s)
{
    if(!s) s = "(null)";
    unsigned long f = irq_save();
    while(*s) {
        klog_putc(*s);
        if(*s == '\n') tx_push('\r');
        tx_push(*s);
        s++;
    }
    irq_restore(f);
    uart_flush();
}

int uart_getc_nonblock(void)
{
    uart_flush();
    if (UART_FR & FR_RXFE) return -1;
    return (int)(UART_DR & 0xFF);
}

char uart_getc(void)
{
    int c;
    while ((c = uart_getc_nonblock()) < 0) {
        uart_flush();
        /* QEMU stdio PL011 RX has no IRQ here; avoid WFE starvation when
         * timer IRQs are masked/disabled. */
        __asm__ volatile("yield");
    }
    return (char)c;
}
