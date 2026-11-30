/* İkinci kullanıcı süreci: kendi ELF'i, kendi yığını, brk ile heap. */

extern long u_write(unsigned long fd, const char *s, unsigned long n);
extern unsigned long u_brk(unsigned long addr);
extern unsigned long u_gettick(void);
extern unsigned long u_fork(void);
extern void u_exec(const char *name, unsigned long len);
extern long u_wait(unsigned long pid);
extern int u_open(const char *name, unsigned long len, unsigned long flags);
extern long u_read(int fd, char *buf, unsigned long len);
extern int u_close(int fd);
extern void u_exit(unsigned long code) __attribute__((noreturn));

static void copy(char *dst, const char *src, unsigned long n)
{
    while (n--)
    {
        *dst++ = *src++;
    }
}

void _start(void)
{
    static const char msg[] = "userprog2: round-robin scheduler OK\n";
    static const char heapmsg[] = "userprog2: brk heap OK\n";
    static const char sockok[] = "userprog2: socket wait OK\n";
    static const char sockbad[] = "userprog2: socket wait BAD\n";
    volatile unsigned long i;
    unsigned long base, expect, pid;
    long code, n;
    int fd;
    char *heap;
    char rbuf[32];

    u_write(1, msg, sizeof(msg) - 1);

    base = u_brk(0);
    expect = base + 64;
    if (u_brk(expect) != expect)
    {
        u_write(1, "userprog2: brk failed\n", 22);
        u_exit(1);
    }
    heap = (char *)base;
    copy(heap, heapmsg, sizeof(heapmsg) - 1);
    u_write(1, heap, sizeof(heapmsg) - 1);

    /* RAM fs: banner dosyasini ac, oku, kapat ve icerigini yaz. */
    fd = u_open("banner", 6, 0);
    n = fd >= 0 ? u_read(fd, rbuf, sizeof(rbuf) - 1) : -1;
    if (fd >= 0)
    {
        u_close(fd);
    }
    if (n > 0)
    {
        u_write(1, rbuf, (unsigned long)n);
    }
    u_write(1, n == 14 ? "userprog2: RAMFS read OK\n"
                       : "userprog2: RAMFS read BAD\n",
            n == 14 ? 25 : 26);

    /* fork/exec/wait: cocuk userdisk'i exec eder (FAT16 disk testi),
       ebeveyn cikis kodunu bekler. Disk yoksa userdisk yine 0 ile cikar. */
    pid = u_fork();
    if (pid == 0)
    {
        u_exec("userdisk", 8);
        u_exit(9);                /* exec basarisiz olursa */
    }
    code = u_wait(pid);
    u_write(1, code == 0 ? "userprog2: wait OK\n" : "userprog2: wait BAD\n",
            code == 0 ? 19 : 20);

    /* Ikinci cocuk: diskten UWRITE ELF'ini exec eder. ATA yazma yolu
       DISK.TXT'yi degistirip geri koyar; ebeveyn sirayla bekler. */
    pid = u_fork();
    if (pid == 0)
    {
        u_exec("UWRITE", 6);
        u_exit(9);
    }
    code = u_wait(pid);
    u_write(1, code == 0 ? "userprog2: disk write wait OK\n"
                         : "userprog2: disk write wait BAD\n",
            code == 0 ? 30 : 31);

    /* Ucuncu cocuk: socket ABI'sini kullanici tarafindan calistirir. */
    pid = u_fork();
    if (pid == 0)
    {
        u_exec("usertcp", 7);
        u_exit(9);
    }
    code = u_wait(pid);
    u_write(1, code == 0 ? sockok : sockbad,
            code == 0 ? sizeof(sockok) - 1 : sizeof(sockbad) - 1);

    /* Kisa bir sure daha calisip PIT tick'inin gectigini dogrular. */
    i = u_gettick();
    while (u_gettick() - i < 20UL)
    {
        __asm__ volatile("pause");
    }
    u_exit(0);
}
