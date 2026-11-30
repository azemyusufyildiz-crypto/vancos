/* FAT16 disk yazma testi: DISK.TXT'yi okur, ayni uzunlukta yeni metin
   yazar, geri okuyup dogrular ve orijinal icerigi geri koyar. Ardindan
   NEW.TXT dosyasini olusturup 2560 bayt yazar (kume sinirini gecer) ve
   diskten geri okuyarak dogrular. */

extern long u_write(unsigned long fd, const char *s, unsigned long n);
extern int u_open(const char *name, unsigned long len, unsigned long flags);
extern int u_create(const char *name, unsigned long len, unsigned long flags);
extern long u_read(int fd, char *buf, unsigned long len);
extern int u_close(int fd);
extern long u_lseek(int fd, unsigned long off, unsigned long whence);
extern int u_mkdir(const char *name, unsigned long len);
extern int u_unlink(const char *name, unsigned long len);
extern int u_rmdir(const char *name, unsigned long len);
extern int u_defrag(void);
extern void u_exit(unsigned long code) __attribute__((noreturn));

/* volatile: cekirdek SSE'i etkinlestirmedigi icin derleyicinin 16 baytlik
   karsilastirmayi SSE2'ye cevirmesini engeller (#UD). */
static int same(volatile const char *a, volatile const char *b,
                unsigned long n)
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
    static const char pat[] = "VancOs NEW FILE\n";   /* 16 bayt */
    static const char openmsg[] = "userdiskw: open DISK.TXT\r\n";
    static const char writemsg[] = "userdiskw: write OK\r\n";
    static const char verifyok[] = "userdiskw: verify OK\r\n";
    static const char restoreok[] = "userdiskw: restore OK\r\n";
    static const char createmsg[] = "userdiskw: create NEW.TXT OK\r\n";
    static const char growmsg[] = "userdiskw: grow 2560 bytes OK\r\n";
    static const char newverify[] = "userdiskw: new file verify OK\r\n";
    static const char mkdirmsg[] = "userdiskw: mkdir OK\r\n";
    static const char nestedmsg[] = "userdiskw: nested create OK\r\n";
    static const char nestedok[] = "userdiskw: nested read OK\r\n";
    static const char unlinkmsg[] = "userdiskw: unlink OK\r\n";
    static const char rmdirmsg[] = "userdiskw: rmdir OK\r\n";
    static const char lfnmsg[] = "userdiskw: LFN create OK\r\n";
    static const char lfnwrite[] = "userdiskw: LFN write OK\r\n";
    static const char lfnopen[] = "userdiskw: LFN open OK\r\n";
    static const char lfnok[] = "userdiskw: LFN read OK\r\n";
    static const char defragmsg[] = "userdiskw: defrag OK\r\n";
    static const char nested[] = "NESTED OK\n";
    static const char lfndata[] = "LFN OK\n";
    static const char badmsg[] = "userdiskw: BAD\r\n";
    static const char nommsg[] = "userdiskw: no disk\r\n";
    char buf[64];
    char check[64];
    long n, m;
    int fd;
    unsigned int i;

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

    /* Yeni dosya + kume ayirma: 160 x 16 = 2560 bayt, iki kume. */
    fd = u_create("NEW.TXT", 7, 0);
    if (fd < 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_exit(0);
    }
    u_write(1, createmsg, sizeof(createmsg) - 1);
    for (i = 0; i < 160U; i++)
    {
        if (u_write((unsigned long)fd, pat, sizeof(pat) - 1) !=
            (long)(sizeof(pat) - 1))
        {
            u_write(1, badmsg, sizeof(badmsg) - 1);
            u_close(fd);
            u_exit(0);
        }
    }
    u_write(1, growmsg, sizeof(growmsg) - 1);

    if (u_lseek(fd, 0, 0) != 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    for (i = 0; i < 160U; i++)
    {
        m = u_read(fd, check, sizeof(pat) - 1);
        if (m != (long)(sizeof(pat) - 1) ||
            !same(check, pat, sizeof(pat) - 1))
        {
            u_write(1, badmsg, sizeof(badmsg) - 1);
            u_close(fd);
            u_exit(0);
        }
    }
    u_write(1, newverify, sizeof(newverify) - 1);
    u_close(fd);

    /* Alt dizin: TESTDIR/IN.TXT olustur, yaz, oku, sil, dizini sil. */
    if (u_mkdir("TESTDIR", 7) != 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_exit(0);
    }
    u_write(1, mkdirmsg, sizeof(mkdirmsg) - 1);

    fd = u_create("TESTDIR/IN.TXT", 14, 0);
    if (fd < 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_exit(0);
    }
    u_write(1, nestedmsg, sizeof(nestedmsg) - 1);
    if (u_write((unsigned long)fd, nested, sizeof(nested) - 1) !=
        (long)(sizeof(nested) - 1))
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    u_close(fd);
    fd = u_open("TESTDIR/IN.TXT", 14, 0);
    if (fd < 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_exit(0);
    }
    m = u_read(fd, check, sizeof(check) - 1);
    if (m != (long)(sizeof(nested) - 1) ||
        !same(check, nested, (unsigned long)m))
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    u_close(fd);
    u_write(1, nestedok, sizeof(nestedok) - 1);

    if (u_unlink("TESTDIR/IN.TXT", 14) != 0 ||
        u_open("TESTDIR/IN.TXT", 14, 0) >= 0 ||
        u_rmdir("TESTDIR", 7) != 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_exit(0);
    }
    u_write(1, unlinkmsg, sizeof(unlinkmsg) - 1);
    u_write(1, rmdirmsg, sizeof(rmdirmsg) - 1);

    /* VFAT LFN: kucuk harfli ad uzun ad girdisi uretir. */
    fd = u_create("uzunad.txt", 10, 0);
    if (fd < 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_exit(0);
    }
    u_write(1, lfnmsg, sizeof(lfnmsg) - 1);
    if (u_write((unsigned long)fd, lfndata, sizeof(lfndata) - 1) !=
        (long)(sizeof(lfndata) - 1))
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    u_write(1, lfnwrite, sizeof(lfnwrite) - 1);
    u_close(fd);
    fd = u_open("uzunad.txt", 10, 0);
    if (fd < 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_exit(0);
    }
    u_write(1, lfnopen, sizeof(lfnopen) - 1);
    m = u_read(fd, check, sizeof(check) - 1);
    if (m != (long)(sizeof(lfndata) - 1) ||
        !same(check, lfndata, (unsigned long)m))
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_close(fd);
        u_exit(0);
    }
    u_close(fd);
    u_write(1, lfnok, sizeof(lfnok) - 1);

    if (u_defrag() != 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_exit(0);
    }
    fd = u_open("NEW.TXT", 7, 0);
    if (fd < 0)
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        u_exit(0);
    }
    do
    {
        m = u_read(fd, check, sizeof(check) - 1);
        if (m < 0)
        {
            u_write(1, badmsg, sizeof(badmsg) - 1);
            u_close(fd);
            u_exit(0);
        }
    } while (m > 0);
    u_close(fd);
    fd = u_open("uzunad.txt", 10, 0);
    if (fd < 0 || u_read(fd, check, sizeof(check) - 1) !=
        (long)(sizeof(lfndata) - 1) ||
        !same(check, lfndata, sizeof(lfndata) - 1))
    {
        u_write(1, badmsg, sizeof(badmsg) - 1);
        if (fd >= 0)
        {
            u_close(fd);
        }
        u_exit(0);
    }
    u_close(fd);
    u_write(1, defragmsg, sizeof(defragmsg) - 1);
    u_exit(0);
}
