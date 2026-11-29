/* Kendi x64 cekirdegimizin icinde calisan ilk kullanic programi.
   libc yok: syscall'lar usercalls.S uzerinden cagrilir. */

extern long u_write(unsigned long fd, const char *s, unsigned long n);
extern unsigned long u_getpid(void);
extern unsigned long u_gettick(void);
extern void u_exit(unsigned long code) __attribute__((noreturn));

static void put_hex(unsigned long v)
{
    static const char hex[] = "0123456789abcdef";
    char b[18];
    unsigned int i;

    b[0] = '0';
    b[1] = 'x';
    for (i = 0; i < 16; i++)
    {
        b[2 + i] = hex[(v >> (60 - 4 * i)) & 0xF];
    }
    u_write(1, b, sizeof(b));
}

void _start(void)
{
    static const char msg[] = "user mode OK: syscall write/exit from x64 kernel\n";
    volatile unsigned long i;

    u_write(1, msg, sizeof(msg) - 1);
    u_write(1, "userprog pid=", 13);
    put_hex(u_getpid());
    u_write(1, " ticks=", 7);
    put_hex(u_gettick());
    u_write(1, "\n", 1);

    /* PIT tick'ini gercekten gormek icin ~1.2 saniye bekle (120 tick). */
    i = u_gettick();
    while (u_gettick() - i < 120UL)
    {
        __asm__ volatile("pause");
    }
    u_exit(0);
}
