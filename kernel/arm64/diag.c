#include "diag.h"
#include "lib.h"
#include "uart.h"

static unsigned long parse_hex(const char *s, int *ok)
{
    unsigned long v=0; int any=0;
    if(s[0]=='0' && (s[1]=='x'||s[1]=='X')) s+=2;
    while(*s){
        char c=*s++;
        unsigned d;
        if(c>='0'&&c<='9') d=c-'0';
        else if(c>='a'&&c<='f') d=10+c-'a';
        else if(c>='A'&&c<='F') d=10+c-'A';
        else break;
        v=(v<<4)|d; any=1;
    }
    if(ok) *ok=any;
    return v;
}

static unsigned long parse_num(const char *s, int *ok)
{
    if(s[0]=='0' && (s[1]=='x'||s[1]=='X')) return parse_hex(s,ok);
    unsigned long v=0; int any=0;
    while(*s>='0'&&*s<='9'){ v=v*10+(*s-'0'); s++; any=1; }
    if(ok) *ok=any;
    return v;
}

void cmd_mem(const char *args)
{
    while(*args==' ') args++;
    if(!*args){ kprintf("mem: usage: mem <addr> [len]\n"); return; }
    char a1[32]={0}, a2[32]={0};
    int i=0; while(args[i] && args[i]!=' ' && i<31){ a1[i]=args[i]; i++; } a1[i]=0;
    while(args[i]==' ') i++;
    int j=0; while(args[i] && args[i]!=' ' && j<31){ a2[j]=args[i]; i++; j++; } a2[j]=0;
    int ok=0; unsigned long addr=parse_num(a1,&ok);
    if(!ok){ kprintf("mem: bad addr\n"); return; }
    unsigned long len=64;
    if(a2[0]){ int ok2=0; len=parse_num(a2,&ok2); if(!ok2) len=64; }
    if(len>256) len=256;
    volatile unsigned char *p=(volatile unsigned char*)addr;
    for(unsigned long off=0; off<len; off+=16){
        kprintf("%lx: ", addr+off);
        for(unsigned long k=0;k<16 && off+k<len;k++) {
            unsigned int b=p[off+k];
            const char *hx="0123456789abcdef";
            uart_putc(hx[(b>>4)&0xF]); uart_putc(hx[b&0xF]); uart_putc(' ');
        }
        uart_putc('\n');
    }
}

void cmd_hexdump(const char *args)
{
    cmd_mem(args);
}

void cmd_memtest(void)
{
    static unsigned int buf[256];
    unsigned int bad=0;
    for(int i=0;i<256;i++) buf[i]=0xA5A50000u + (unsigned)i;
    for(int i=0;i<256;i++) if(buf[i]!=0xA5A50000u + (unsigned)i) bad++;
    for(int i=0;i<256;i++) buf[i]=~buf[i];
    for(int i=0;i<256;i++) if(buf[i]!=~(0xA5A50000u + (unsigned)i)) bad++;
    kprintf("memtest: %s (%u errors, 1KB pattern)\n", bad?"FAIL":"OK", bad);
}
