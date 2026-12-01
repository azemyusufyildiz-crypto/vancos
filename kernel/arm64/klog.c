#include "klog.h"
#include "uart.h"
#include <stdarg.h>

#define KLOG_SIZE 4096
static char klog_buf[KLOG_SIZE];
static size_t klog_head;
static size_t klog_len;

void klog_init(void){ klog_head=0; klog_len=0; }

void klog_putc(char c)
{
    klog_buf[klog_head] = c;
    klog_head = (klog_head + 1) % KLOG_SIZE;
    if(klog_len < KLOG_SIZE) klog_len++;
}

void klog_puts(const char *s){ while(*s) klog_putc(*s++); }

static void klog_dec_unsigned(unsigned long v)
{
    char buf[32]; int i=0;
    if(v==0){ klog_putc('0'); return; }
    while(v){ buf[i++]=(char)('0'+(v%10)); v/=10; }
    while(i--) klog_putc(buf[i]);
}
static void klog_dec_signed(long v){ if(v<0){ klog_putc('-'); klog_dec_unsigned((unsigned long)(-v)); } else klog_dec_unsigned((unsigned long)v); }
static void klog_hex64(unsigned long v)
{
    static const char h[]="0123456789abcdef";
    char buf[19]; buf[0]='0'; buf[1]='x';
    for(int i=0;i<16;i++) buf[2+i]=h[(v>>((15-i)*4))&0xF]; buf[18]=0;
    klog_puts(buf);
}

void klog_printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    for(; *fmt; fmt++){
        if(*fmt!='%'){ klog_putc(*fmt); continue; }
        fmt++;
        if(*fmt=='s'){ const char *s=va_arg(ap,const char*); klog_puts(s?s:"(null)"); }
        else if(*fmt=='c'){ klog_putc((char)va_arg(ap,int)); }
        else if(*fmt=='d'){ klog_dec_signed(va_arg(ap,int)); }
        else if(*fmt=='l' && fmt[1]=='u'){ fmt++; klog_dec_unsigned(va_arg(ap,unsigned long)); }
        else if(*fmt=='l' && fmt[1]=='d'){ fmt++; klog_dec_signed(va_arg(ap,long)); }
        else if(*fmt=='l' && fmt[1]=='x'){ fmt++; klog_hex64(va_arg(ap,unsigned long)); }
        else if(*fmt=='x'){ klog_hex64((unsigned long)va_arg(ap,unsigned int)); }
        else if(*fmt=='p'){ klog_hex64((unsigned long)va_arg(ap,void*)); }
        else if(*fmt=='%'){ klog_putc('%'); }
        else { klog_putc('%'); klog_putc(*fmt); }
    }
    va_end(ap);
}

void cmd_dmesg(void)
{
    size_t start = (klog_len == KLOG_SIZE) ? klog_head : 0;
    kprintf("--- klog (%lu bytes) ---\n", (unsigned long)klog_len);
    for(size_t i=0;i<klog_len;i++){
        char c = klog_buf[(start+i)%KLOG_SIZE];
        uart_putc(c);
    }
    if(klog_len==0 || klog_buf[(start+klog_len-1)%KLOG_SIZE] != '\n') uart_putc('\n');
}
