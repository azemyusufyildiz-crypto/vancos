/* VancOs A<->B kopru: ucabi.h frame'lerini ARM64 host syscalls'ine cevirir.
   B tarafi (x64 cekirdek veya QEMU user-mode) ayni frame'i uretir; kopru
   stdin/stdout uzerinden calisir. Diagnostik yalnizca stderr'e gider. */

#include "ucabi.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MAX_PAYLOAD 65536U

static int read_full(void *buf, unsigned long len)
{
    unsigned char *p = (unsigned char *)buf;
    unsigned long done = 0;

    while (done < len)
    {
        ssize_t n = read(0, p + done, len - done);
        if (n == 0)
        {
            return -1;
        }
        if (n < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            return -1;
        }
        done += (unsigned long)n;
    }
    return 0;
}

static int write_full(const void *buf, unsigned long len)
{
    const unsigned char *p = (const unsigned char *)buf;
    unsigned long done = 0;

    while (done < len)
    {
        ssize_t n = write(1, p + done, len - done);
        if (n <= 0)
        {
            if (n < 0 && errno == EINTR)
            {
                continue;
            }
            return -1;
        }
        done += (unsigned long)n;
    }
    return 0;
}

static unsigned long long tick_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
    {
        return 0;
    }
    return (unsigned long long)ts.tv_sec * 1000ULL +
           (unsigned long long)ts.tv_nsec / 1000000ULL;
}

static void send_reply(unsigned short nr, unsigned int seq,
                       long long ret, const void *payload, unsigned long n)
{
    struct ucabi_resp r;
    unsigned char wire[UCABI_RESP_SIZE];

    r.magic = UCABI_MAGIC;
    r.version = UCABI_VERSION;
    r.nr = nr;
    r.ret = (unsigned long long)ret;
    r.seq = seq;
    r.crc = 0;
    ucabi_resp_encode(wire, &r);
    (void)write_full(wire, UCABI_RESP_SIZE);
    if (n != 0 && payload != NULL)
    {
        (void)write_full(payload, n);
    }
}

int main(void)
{
    unsigned char wire[UCABI_REQ_SIZE];
    unsigned char payload[MAX_PAYLOAD];
    unsigned int last_seq = 0;
    int have_seq = 0;

    for (;;)
    {
        struct ucabi_req req;
        long long ret = -1;
        unsigned long want = 0;
        unsigned long got = 0;

        if (read_full(wire, UCABI_REQ_SIZE) != 0)
        {
            break;                       /* stdin kapandi: normal cikis */
        }
        if (ucabi_req_decode(wire, &req) != 0)
        {
            unsigned int raw_seq;

            memcpy(&raw_seq, wire + 40, sizeof(raw_seq));
            fprintf(stderr, "ucbridge: CRC hatasi, seq=%u\r\n", raw_seq);
            send_reply(0, raw_seq, -1, NULL, 0);
            continue;
        }
        if (req.magic != UCABI_MAGIC || req.version != UCABI_VERSION)
        {
            fprintf(stderr, "ucbridge: magic/version hatasi\r\n");
            send_reply(req.nr, req.seq, -1, NULL, 0);
            continue;
        }
        /* Cevap eslesmesi icin seq monoton artmali; tekrar/geri seq
           reddedilir, aksi halde eski bir cevap yenibir istek sanilir. */
        if (have_seq && req.seq <= last_seq)
        {
            send_reply(req.nr, req.seq, -1, NULL, 0);
            continue;
        }
        have_seq = 1;
        last_seq = req.seq;

        /* Buffer gerektiren cagrilar istek frame'ini takip eder. */
        if (req.nr == UC_SYS_WRITE)
        {
            want = req.a2;
        }
        else if (req.nr == UC_SYS_OPEN)
        {
            want = req.a1;
        }
        if (want > MAX_PAYLOAD)
        {
            send_reply(req.nr, req.seq, -1, NULL, 0);
            continue;
        }
        if (want != 0 && read_full(payload, want) != 0)
        {
            break;
        }
        got = want;

        switch (req.nr)
        {
        case UC_SYS_WRITE:
        {
            ssize_t n = write((int)req.a1, payload, got);
            ret = (n < 0) ? -1 : (long long)n;
            break;
        }
        case UC_SYS_GETPID:
            ret = (long long)getpid();
            break;
        case UC_SYS_GETTICK:
            ret = (long long)tick_ms();
            break;
        case UC_SYS_BRK:
        {
            void *old = sbrk((intptr_t)req.a1);
            ret = (old == (void *)-1) ? -1 : (long long)(unsigned long long)(size_t)old;
            break;
        }
        case UC_SYS_OPEN:
        {
            int fd;
            if (got == 0)
            {
                ret = -1;
                break;
            }
            payload[got - 1] = '\0';     /* dosya adi NUL ile sonlanir */
            fd = open((const char *)payload,
                      (req.a2 != 0) ? (O_RDWR | O_CREAT) : O_RDONLY, 0644);
            ret = (fd < 0) ? -1 : fd;
            break;
        }
        case UC_SYS_READ:
        {
            ssize_t n = read((int)req.a1, payload, (size_t)req.a2);
            ret = (n < 0) ? -1 : (long long)n;
            send_reply(req.nr, req.seq, ret, payload,
                       ret > 0 ? (unsigned long)ret : 0);
            continue;
        }
        case UC_SYS_CLOSE:
            ret = (close((int)req.a1) == 0) ? 0 : -1;
            break;
        case UC_SYS_LSEEK:
            ret = (lseek((int)req.a1, (off_t)req.a2, SEEK_SET) == (off_t)-1)
                  ? -1 : 0;
            break;
        case UC_SYS_PING:
            ret = (long long)(req.a1 ^ 0xA5A5A5A5ULL);
            break;
        case UC_SYS_FORK:
        case UC_SYS_EXEC:
        case UC_SYS_WAIT:
        case UC_SYS_EXIT:
        default:
            /* Surec yonetonimi kopru uzerinden tasinmaz; B cekirdegi kendi
               yerel uygulamasiyla devam eder. */
            ret = -1;
            break;
        }
        send_reply(req.nr, req.seq, ret, NULL, 0);
    }
    return 0;
}
