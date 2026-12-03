#include "lib.h"
#include "uart.h"
#include <stdarg.h>

size_t kstrlen(const char *s){ size_t n=0; while(s[n]) n++; return n; }
int kstrcmp(const char *a,const char *b){ while(*a&&*b){ if(*a!=*b) return (unsigned char)*a-(unsigned char)*b; a++; b++; } return (unsigned char)*a-(unsigned char)*b; }
int kstrncmp(const char *a,const char *b,size_t n){ for(size_t i=0;i<n;i++){ if(a[i]!=b[i]||!a[i]||!b[i]) return (unsigned char)a[i]-(unsigned char)b[i]; } return 0; }
int kstarts(const char *s,const char *p){ while(*p){ if(*s++!=*p++) return 0; } return 1; }
void *kmemset(void *d,int c,size_t n){ volatile unsigned char *p=(volatile unsigned char*)d; for(size_t i=0;i<n;i++) p[i]=(unsigned char)c; return d; }
void *kmemcpy(void *d,const void *s,size_t n){ volatile unsigned char *p=(volatile unsigned char*)d; const volatile unsigned char *q=(const volatile unsigned char*)s; for(size_t i=0;i<n;i++) p[i]=q[i]; return d; }
char *kstrcpy(char *d, const char *s){ char *r=d; while((*d++=*s++) != 0) {} return r; }

void kputhex64(unsigned long v)
{
    static const char h[]="0123456789abcdef";
    char buf[19]; buf[0]='0'; buf[1]='x';
    for(int i=0;i<16;i++) buf[2+i]=h[(v>>((15-i)*4))&0xF];
    buf[18]=0; uart_puts(buf);
}

static void putdec_unsigned(unsigned long v)
{
    char buf[32]; int i=0;
    if(v==0){ uart_putc('0'); return; }
    while(v){ buf[i++]=(char)('0'+(v%10)); v/=10; }
    while(i--) uart_putc(buf[i]);
}

static void putdec_signed(long v)
{
    if(v<0){ uart_putc('-'); putdec_unsigned((unsigned long)(-v)); }
    else putdec_unsigned((unsigned long)v);
}

void kprintf(const char *fmt, ...)
{
    /* Serialise a whole line: a timer IRQ that switches to another task in
     * the middle of a kprintf otherwise interleaves the two lines. */
    unsigned long daif;
    __asm__ volatile("mrs %0, daif" : "=r"(daif));
    __asm__ volatile("msr daifset, #2" ::: "memory");

    va_list ap;
    va_start(ap, fmt);
    for(; *fmt; fmt++){
        if(*fmt!='%'){ uart_putc(*fmt); continue; }
        fmt++;
        if(*fmt=='s'){ const char *s=va_arg(ap,const char*); uart_puts(s?s:"(null)"); }
        else if(*fmt=='c'){ uart_putc((char)va_arg(ap,int)); }
        else if(*fmt=='u'){ putdec_unsigned((unsigned long)va_arg(ap,unsigned int)); }
        else if(*fmt=='d'){ putdec_signed(va_arg(ap,int)); }
        else if(*fmt=='l' && fmt[1]=='u'){ fmt++; putdec_unsigned(va_arg(ap,unsigned long)); }
        else if(*fmt=='l' && fmt[1]=='d'){ fmt++; putdec_signed(va_arg(ap,long)); }
        else if(*fmt=='l' && fmt[1]=='x'){ fmt++; kputhex64(va_arg(ap,unsigned long)); }
        else if(*fmt=='x'){ kputhex64((unsigned long)va_arg(ap,unsigned int)); }
        else if(*fmt=='p'){ kputhex64((unsigned long)va_arg(ap,void*)); }
        else if(*fmt=='%'){ uart_putc('%'); }
        else { uart_putc('%'); uart_putc(*fmt); }
    }
    va_end(ap);
    __asm__ volatile("msr daif, %0" :: "r"(daif) : "memory");
}

/* Compiler-emitted structure copies may reference memcpy/memset even with
 * -fno-builtin. Keep them inside the freestanding runtime. */
void *memcpy(void *d, const void *s, size_t n) { return kmemcpy(d, s, n); }
void *memset(void *d, int c, size_t n) { return kmemset(d, c, n); }
