#ifndef VANCOS_ARM64_UART_H
#define VANCOS_ARM64_UART_H

void uart_init(void);
void uart_putc(char c);
void uart_putc_raw(char c);
void uart_puts(const char *s);
void uart_flush(void);
int  uart_getc_nonblock(void);
char uart_getc(void);

#endif
