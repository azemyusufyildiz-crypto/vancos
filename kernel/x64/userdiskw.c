/* FAT16 disk yazma testi: DISK.TXT'yi okur, ayni uzunlukta yeni metin
   yazar, geri okuyup dogrular ve orijinal icerigi geri koyar.
   Buyume yok; overwrite yolu ATA PIO CMD_WRITE_SECTORS kullanir. */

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
    static const char original[] = "VancOs disk OK\n";
    static const char replaced[] = "VancOs WRITES!\n";
    static const char openmsg[] = "userdiskw: open DISK.TXT\r\n";
    static const char writemsg[] = "userdiskw: write OK\r\n";
    static const char verifyok[] = "userdiskw: verify OK\r\n";
    static const char restoreok[] = "userdiskw: restore OK\r\n";
    static const char badmsg[] = "userdiskw: BAD\r\n";
    static const char nommsg[] = "userdiskw: no disk\r\n";
    char buf[64];
    char check[64];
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
    if (n != (long)(sizeof(original) - 1) ||
        !same(buf, original, (unsigned long)n))
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    if (u_lseek(fd, 0, 0) != 0 ||
        u_write((unsigned long)fd, replaced, sizeof(replaced) - 1) != n)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    u_write(1, writemsg, sizeof(writemsg) - 1);

    if (u_lseek(fd, 0, 0) != 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    m = u_read(fd, check, sizeof(check) - 1);
    if (m != n || !same(check, replaced, (unsigned long)n))
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    u_write(1, verifyok, sizeof(verifyok) - 1);

    /* Disk imajini test sonrasi eski haline getir; test tekrarlanabilir. */
    if (u_lseek(fd, 0, 0) != 0 ||
        u_write((unsigned long)fd, original, sizeof(original) - 1) != n)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    if (u_lseek(fd, 0, 0) != 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    m = u_read(fd, check, sizeof(check) - 1);
    if (m != n || !same(check, original, (unsigned long)n))
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    u_write(1, restoreok, sizeof(restoreok) - 1);
    u_close(fd);
    u_exit(0);
}
