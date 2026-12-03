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

/*
 * Format a whole message into a local buffer and emit it with one uart_write
 * call. uart_write holds the cross-CPU console lock for the whole burst, so a
 * kprintf line can no longer be split by another CPU or by the shell echoing a
 * typed character in the middle of it.
 */
#define KPRINTF_MAX 512

struct kbuf {
    char b[KPRINTF_MAX];
    unsigned len;
};

static void kb_putc(struct kbuf *k, char c)
{
    if(k->len < KPRINTF_MAX) k->b[k->len++] = c;
}

static void kb_puts(struct kbuf *k, const char *s)
{
    if(!s) s = "(null)";
    while(*s) kb_putc(k, *s++);
}

static void kb_dec_unsigned(struct kbuf *k, unsigned long v)
{
    char buf[32]; int i=0;
    if(v==0){ kb_putc(k, '0'); return; }
    while(v){ buf[i++]=(char)('0'+(v%10)); v/=10; }
    while(i--) kb_putc(k, buf[i]);
}

static void kb_dec_signed(struct kbuf *k, long v)
{
    if(v<0){ kb_putc(k, '-'); kb_dec_unsigned(k, (unsigned long)(-v)); }
    else kb_dec_unsigned(k, (unsigned long)v);
}

static void kb_hex64(struct kbuf *k, unsigned long v)
{
    static const char h[]="0123456789abcdef";
    kb_putc(k, '0'); kb_putc(k, 'x');
    for(int i=0;i<16;i++) kb_putc(k, h[(v>>((15-i)*4))&0xF]);
}

void kprintf(const char *fmt, ...)
{
    struct kbuf k;
    k.len = 0;

    va_list ap;
    va_start(ap, fmt);
    for(; *fmt; fmt++){
        if(*fmt!='%'){ kb_putc(&k, *fmt); continue; }
        fmt++;
        if(*fmt=='s'){ kb_puts(&k, va_arg(ap,const char*)); }
        else if(*fmt=='c'){ kb_putc(&k, (char)va_arg(ap,int)); }
        else if(*fmt=='u'){ kb_dec_unsigned(&k, (unsigned long)va_arg(ap,unsigned int)); }
        else if(*fmt=='d'){ kb_dec_signed(&k, va_arg(ap,int)); }
        else if(*fmt=='l' && fmt[1]=='u'){ fmt++; kb_dec_unsigned(&k, va_arg(ap,unsigned long)); }
        else if(*fmt=='l' && fmt[1]=='d'){ fmt++; kb_dec_signed(&k, va_arg(ap,long)); }
        else if(*fmt=='l' && fmt[1]=='x'){ fmt++; kb_hex64(&k, va_arg(ap,unsigned long)); }
        else if(*fmt=='x'){ kb_hex64(&k, (unsigned long)va_arg(ap,unsigned int)); }
        else if(*fmt=='p'){ kb_hex64(&k, (unsigned long)va_arg(ap,void*)); }
        else if(*fmt=='%'){ kb_putc(&k, '%'); }
        else { kb_putc(&k, '%'); kb_putc(&k, *fmt); }
    }
    va_end(ap);

    uart_write(k.b, k.len);
}

/* Standalone hex dump helper (not used by kprintf). Kept atomic by writing the
 * whole token with uart_write. */
void kputhex64(unsigned long v)
{
    struct kbuf k; k.len = 0;
    kb_hex64(&k, v);
    uart_write(k.b, k.len);
}

/* Compiler-emitted structure copies may reference memcpy/memset even with
 * -fno-builtin. Keep them inside the freestanding runtime. */
void *memcpy(void *d, const void *s, size_t n) { return kmemcpy(d, s, n); }
void *memset(void *d, int c, size_t n) { return kmemset(d, c, n); }
