#ifndef VANCOS_ARM64_UART_H
#define VANCOS_ARM64_UART_H

void uart_init(void);
void uart_putc(char c);
void uart_putc_raw(char c);
void uart_puts(const char *s);
void uart_write(const char *s, unsigned long len);
void uart_flush(void);

/* Whole-line console lock shared by kprintf, uart_puts and user writes so a
 * multi-character message cannot be interleaved by another CPU. */
void uart_console_lock(unsigned long *flags);
void uart_console_unlock(unsigned long flags);

int  uart_getc_nonblock(void);
char uart_getc(void);

#endif
