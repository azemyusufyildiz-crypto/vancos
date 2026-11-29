/* Kasitli izolasyon ihlali testi: user modundan kernel yiginina yazmaya
   calisir. Sayfa U/S=0 oldugu icin #PF gelmeli ve surec sonlandirilmalidir. */

extern long u_write(unsigned long fd, const char *s, unsigned long n);
extern void u_exit(unsigned long code) __attribute__((noreturn));

void _start(void)
{
    u_write(1, "userbad: kernel write attempt\n", 30);
    *(volatile unsigned long *)0x150000UL = 0xDEADBEEFUL;
    u_exit(0);                 /* asla ulasilmamali */
}
