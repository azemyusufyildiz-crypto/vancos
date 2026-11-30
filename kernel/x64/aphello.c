/* AP (ikinci CPU) uzerinde ring3'te calisan kullanci programi.
   BSP'nin global surec/scheduler durumuna dokunmadan kendi syscall
   yolu write/gettick/exit cagirir. */

extern long u_write(unsigned long fd, const char *s, unsigned long n);
extern unsigned long u_gettick(void);
extern void u_exit(unsigned long code) __attribute__((noreturn));

void _start(void)
{
    static const char msg[] = "AP user mode OK: syscall write/gettick\n";
    static const char ticks[] = "AP user ticks OK: BSP IPI IRQ\n";
    static const char stuck[] = "AP user ticks STUCK\n";
    unsigned long t0, outer, j;

    u_write(1, msg, sizeof(msg) - 1);
    u_write(1, "AP second syscall OK\n", 21);
    t0 = u_gettick();
    for (outer = 0; outer < 20000UL; outer++)
    {
        if (u_gettick() - t0 >= 10UL)
        {
            u_write(1, ticks, sizeof(ticks) - 1);
            break;
        }
        for (j = 0; j < 1000UL; j++)
        {
            __asm__ volatile("pause");
        }
    }
    if (outer == 20000UL)
    {
        u_write(1, stuck, sizeof(stuck) - 1);
    }
    u_exit(0);
}
