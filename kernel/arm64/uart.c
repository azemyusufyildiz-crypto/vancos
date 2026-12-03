#include "uart.h"
#include "klog.h"
#include "spinlock.h"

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

/* Protects the TX ring indices and the drain path. On SMP several CPUs print
 * concurrently; without this lock the indices race and the drain loop replays
 * stale buffer contents (which looked like a second kernel boot on the wire). */
static spinlock_t tx_lock = SPINLOCK_INIT;
/* Serialises multi-character output (a kprintf line, a user write, a prompt)
 * across CPUs. Lock order is console_lock -> tx_lock everywhere. */
static spinlock_t console_lock = SPINLOCK_INIT;

void uart_console_lock(unsigned long *flags)
{
    spin_lock_irqsave(&console_lock, flags);
}
void uart_console_unlock(unsigned long flags)
{
    spin_unlock_irqrestore(&console_lock, flags);
}

static int uart_tx_ready(void) { return (UART_FR & FR_TXFF) == 0; }

void uart_init(void)
{
    UART_CR = 0;
    UART_ICR = 0x7FF;
    UART_IBRD = 13;
    UART_FBRD = 1;
    UART_LCRH = (3u << 5) | (1u << 4); /* 8N1, FIFO enable */
    UART_IMSC = 0;
    UART_CR = (1u << 0) | (1u << 8) | (1u << 9); /* UARTEN, TXE, RXE */
    unsigned long f;
    spin_lock_irqsave(&tx_lock, &f);
    tx_head = tx_tail = tx_count = 0;
    spin_unlock_irqrestore(&tx_lock, f);
}

/* Caller holds tx_lock. */
static void tx_push_locked(char c)
{
    if(tx_count >= TX_RING) return; /* drop on overflow */
    tx_ring[tx_tail] = c;
    tx_tail = (tx_tail + 1u) % TX_RING;
    tx_count++;
}

/* Caller holds tx_lock. Push as much as the FIFO accepts. */
static void tx_drain_locked(void)
{
    while(tx_count && uart_tx_ready()) {
        char c = tx_ring[tx_head];
        tx_head = (tx_head + 1u) % TX_RING;
        tx_count--;
        UART_DR = (unsigned int)c;
    }
}

void uart_flush(void)
{
    unsigned long f;
    spin_lock_irqsave(&tx_lock, &f);
    tx_drain_locked();
    spin_unlock_irqrestore(&tx_lock, f);
}

void uart_putc_raw(char c)
{
    while (UART_FR & FR_TXFF) { }
    UART_DR = (unsigned int)c;
}

/* Caller must hold console_lock (unless it is a standalone single byte). */
static void uart_putc_console_locked(char c)
{
    unsigned long f;
    spin_lock_irqsave(&tx_lock, &f);
    klog_putc(c);
    if(c == '\n') tx_push_locked('\r');
    tx_push_locked(c);
    tx_drain_locked();
    spin_unlock_irqrestore(&tx_lock, f);
}

void uart_putc(char c)
{
    unsigned long cf;
    uart_console_lock(&cf);
    uart_putc_console_locked(c);
    uart_console_unlock(cf);
}

void uart_puts(const char *s)
{
    if(!s) s = "(null)";
    unsigned long cf;
    uart_console_lock(&cf);
    while(*s) uart_putc_console_locked(*s++);
    uart_console_unlock(cf);
}

/* Write a raw buffer (kprintf line, user write) as one uninterleaved burst. */
void uart_write(const char *s, unsigned long len)
{
    unsigned long cf;
    uart_console_lock(&cf);
    for(unsigned long i=0;i<len;i++) uart_putc_console_locked(s[i]);
    uart_console_unlock(cf);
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
