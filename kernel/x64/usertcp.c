/* Socket ABI'sini gerçek kullanıcı sürecinden doğrular:
   socket -> connect -> send -> recv -> close. */

extern long u_write(unsigned long fd, const char *s, unsigned long n);
extern int u_socket(unsigned long domain, unsigned long type,
                    unsigned long protocol);
extern int u_connect(int fd, const void *addr, unsigned long len);
extern long u_send(int fd, const char *buf, unsigned long len,
                   unsigned long flags);
extern long u_recv(int fd, char *buf, unsigned long len,
                   unsigned long flags);
extern int u_close(int fd);
extern void u_exit(unsigned long code) __attribute__((noreturn));

struct sockaddr_in
{
    unsigned short family;
    unsigned char port[2];       /* büyük-endian: 9999 = 0x27 0x0f */
    unsigned char ip[4];
    unsigned char pad[8];
} __attribute__((packed));

static int same(const char *a, const char *b, unsigned long n)
{
    while (n-- != 0)
    {
        if (*a++ != *b++)
        {
            return 0;
        }
    }
    return 1;
}

void _start(void)
{
    static const struct sockaddr_in addr = {
        2, {0x27, 0x0F}, {10, 0, 2, 2}, {0, 0, 0, 0, 0, 0, 0, 0}
    };
    static const char ok[] = "USER TCP OK: socket/connect/send/recv/close\n";
    static const char bad[] = "USER TCP BAD: socket zinciri\n";
    static const char payload[] = "PING-SOCKET";
    static const char prefix[] = "TCP-ACK:";
    char buf[64];
    int fd;
    long n;

    fd = u_socket(2, 1, 0);
    if (fd < 0 || u_connect(fd, &addr, sizeof(addr)) != 0)
    {
        u_write(1, bad, sizeof(bad) - 1);
        u_exit(1);
    }
    if (u_send(fd, payload, sizeof(payload) - 1, 0) !=
        (long)(sizeof(payload) - 1))
    {
        u_close(fd);
        u_write(1, bad, sizeof(bad) - 1);
        u_exit(1);
    }
    n = u_recv(fd, buf, sizeof(buf) - 1, 0);
    if (n < (long)sizeof(prefix) - 1 ||
        !same(buf, prefix, sizeof(prefix) - 1))
    {
        u_close(fd);
        u_write(1, bad, sizeof(bad) - 1);
        u_exit(1);
    }
    u_close(fd);
    u_write(1, ok, sizeof(ok) - 1);
    u_exit(0);
}
