/* FAT16 disk test: QEMU IDE imajindaki DISK.TXT dosyasini acar, okur,
   lseek ile basa doner ve icerigi dogrular. Disk yoksa sessizce cikar. */

extern long u_write(unsigned long fd, const char *s, unsigned long n);
extern int u_open(const char *name, unsigned long len, unsigned long flags);
extern long u_read(int fd, char *buf, unsigned long len);
extern int u_close(int fd);
extern long u_lseek(int fd, unsigned long off, unsigned long whence);
extern void u_exit(unsigned long code) __attribute__((noreturn));

static int same(const char *a, const char *b, unsigned long n)
{
    unsigned long i;
    for (i = 0; i < n; i++)
    {
        if (a[i] != b[i])
        {
            return 0;
        }
    }
    return 1;
}

void _start(void)
{
    static const char expect[] = "VancOs disk OK\n";
    static const char openmsg[] = "userdisk: open DISK.TXT\n";
    static const char okmsg[] = "userdisk: DISKFS read OK\n";
    static const char seekmsg[] = "userdisk: lseek OK\n";
    static const char badmsg[] = "userdisk: DISKFS read BAD\n";
    static const char nommsg[] = "userdisk: no disk\n";
    char buf[64];
    char buf2[64];
    long n, m;
    int fd;

    fd = u_open("DISK.TXT", 8, 0);
    if (fd < 0)
    {
        u_write(1, nommsg, sizeof(nommsg) - 1);
        u_exit(0);
    }
    u_write(1, openmsg, sizeof(openmsg) - 1);
    n = u_read(fd, buf, sizeof(buf) - 1);
    if (u_lseek(fd, 0, 0) != 0)
    {
        u_write(1, "userdisk: lseek BAD\n", 20);
        u_close(fd);
        u_exit(0);
    }
    m = u_read(fd, buf2, sizeof(buf2) - 1);
    u_close(fd);

    if (n == (long)sizeof(expect) - 1 && m == n &&
        same(buf, expect, n) && same(buf2, expect, n))
    {
        u_write(1, buf, (unsigned long)n);
        u_write(1, okmsg, sizeof(okmsg) - 1);
        u_write(1, seekmsg, sizeof(seekmsg) - 1);
    }
    else
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
    }
    u_exit(0);
}
