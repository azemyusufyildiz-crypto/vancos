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
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define MAX_PAYLOAD 65536U
#define MAX_VPROCS  16U
#define MAX_SHM     8U
#define MAX_MSG     16U
#define IPC_MSG_MAX 256U
#define MAX_BFDS    32U

/* Kopru tarafindaki "sanal surec" tablosu. Gercek fork()/execve() degil;
   A<->B protokolunde fork/exec/wait zincirini dogrulanabilir kilar. */
struct vproc
{
    int used;
    long long pid;
    long long parent;
    long long exit_code;
    int exited;
    char name[64];
};

struct shmseg
{
    int used;
    void *ptr;
    size_t size;
};

struct ipcmsg
{
    int used;
    long long from, to;
    unsigned int len;
    unsigned char data[IPC_MSG_MAX];
};

struct bfd
{
    int used;
    int host_fd;
    long long owner;
};

static struct vproc vprocs[MAX_VPROCS];
static struct shmseg shms[MAX_SHM];
static struct ipcmsg ipcq[MAX_MSG];
static struct bfd bfds[MAX_BFDS];
static long long next_pid = 1000;
static int last_child = -1;
static long long cur_pid = 1;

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

static int bfd_alloc(int host_fd)
{
    unsigned int i;

    for (i = 0; i < MAX_BFDS; i++)
    {
        if (!bfds[i].used)
        {
            bfds[i].used = 1;
            bfds[i].host_fd = host_fd;
            bfds[i].owner = cur_pid;
            return (int)(i + 3U); /* 0/1/2 stdin/out/err icin ayrik */
        }
    }
    return -1;
}

static struct bfd *bfd_get(int fd)
{
    unsigned int i;

    if (fd < 3)
    {
        return NULL;
    }
    i = (unsigned int)(fd - 3);
    if (i >= MAX_BFDS || !bfds[i].used)
    {
        return NULL;
    }
    return &bfds[i];
}

static int bfd_close(int fd)
{
    struct bfd *b = bfd_get(fd);

    if (b == NULL)
    {
        return -1;
    }
    if (b->host_fd > 2)
    {
        close(b->host_fd);
    }
    memset(b, 0, sizeof(*b));
    return 0;
}

static void vproc_reap_owner(long long pid)
{
    unsigned int i;

    for (i = 0; i < MAX_BFDS; i++)
    {
        if (bfds[i].used && bfds[i].owner == pid)
        {
            if (bfds[i].host_fd > 2)
            {
                close(bfds[i].host_fd);
            }
            memset(&bfds[i], 0, sizeof(bfds[i]));
        }
    }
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
        else if (req.nr == UC_SYS_EXEC)
        {
            want = req.a1;
        }
        else if (req.nr == UC_SYS_SHM_WRITE || req.nr == UC_SYS_IPC_SEND)
        {
            want = req.a3;
        }
        if (want > MAX_PAYLOAD)
        {
            unsigned long drain = want;
            while (drain > 0)
            {
                unsigned long chunk = drain > MAX_PAYLOAD ? MAX_PAYLOAD : drain;
                if (read_full(payload, chunk) != 0)
                {
                    return 0;
                }
                drain -= chunk;
            }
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
            int fd = (int)req.a1;
            ssize_t n;

            if (fd >= 3)
            {
                struct bfd *b = bfd_get(fd);
                if (b == NULL)
                {
                    ret = -1;
                    break;
                }
                fd = b->host_fd;
            }
            n = write(fd, payload, got);
            ret = (n < 0) ? -1 : (long long)n;
            break;
        }
        case UC_SYS_GETPID:
            ret = cur_pid;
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
            int host_fd;
            int fd;
            if (got == 0)
            {
                ret = -1;
                break;
            }
            payload[got - 1] = '\0';     /* dosya adi NUL ile sonlanir */
            host_fd = open((const char *)payload,
                           (req.a2 != 0) ? (O_RDWR | O_CREAT) : O_RDONLY, 0644);
            if (host_fd < 0)
            {
                ret = -1;
                break;
            }
            fd = bfd_alloc(host_fd);
            if (fd < 0)
            {
                close(host_fd);
                ret = -1;
                break;
            }
            ret = fd;
            break;
        }
        case UC_SYS_READ:
        {
            size_t want_len = (size_t)req.a2;
            int fd = (int)req.a1;
            ssize_t n;
            if (want_len > MAX_PAYLOAD)
            {
                want_len = MAX_PAYLOAD;
            }
            if (fd >= 3)
            {
                struct bfd *b = bfd_get(fd);
                if (b == NULL)
                {
                    ret = -1;
                    send_reply(req.nr, req.seq, ret, NULL, 0);
                    continue;
                }
                fd = b->host_fd;
            }
            n = read(fd, payload, want_len);
            ret = (n < 0) ? -1 : (long long)n;
            send_reply(req.nr, req.seq, ret, payload,
                       ret > 0 ? (unsigned long)ret : 0);
            continue;
        }
        case UC_SYS_CLOSE:
        {
            int fd = (int)req.a1;
            if (fd < 3)
            {
                ret = -1;
            }
            else
            {
                ret = (bfd_close(fd) == 0) ? 0 : -1;
            }
            break;
        }
        case UC_SYS_LSEEK:
        {
            int fd = (int)req.a1;
            if (fd >= 3)
            {
                struct bfd *b = bfd_get(fd);
                if (b == NULL)
                {
                    ret = -1;
                    break;
                }
                fd = b->host_fd;
            }
            ret = (lseek(fd, (off_t)req.a2, SEEK_SET) == (off_t)-1)
                  ? -1 : 0;
            break;
        }
        case UC_SYS_PING:
            ret = (long long)(req.a1 ^ 0xA5A5A5A5ULL);
            break;
        case UC_SYS_FORK:
        {
            unsigned int i;

            for (i = 0; i < MAX_VPROCS; i++)
            {
                if (!vprocs[i].used)
                {
                    break;
                }
            }
            if (i == MAX_VPROCS)
            {
                ret = -1;
                break;
            }
            memset(&vprocs[i], 0, sizeof(vprocs[i]));
            vprocs[i].used = 1;
            vprocs[i].pid = next_pid++;
            vprocs[i].parent = cur_pid;
            last_child = (int)i;
            ret = vprocs[i].pid;
            break;
        }
        case UC_SYS_EXEC:
        {
            unsigned long len = req.a1;
            int slot = -1;
            unsigned int i;

            /* Bilincli sinir: ucbridge host shim'dir, gercek execve yapmaz.
               exec sadece sanal surec kaydina ad yazar. */
            for (i = 0; i < MAX_VPROCS; i++)
            {
                if (vprocs[i].used && vprocs[i].pid == (long long)req.a2)
                {
                    slot = (int)i;
                    break;
                }
            }
            if (slot < 0 && last_child >= 0)
            {
                slot = last_child; /* eski test uyumu: pid verilmezse son child */
            }
            if (slot < 0 || len == 0 || len >= sizeof(vprocs[slot].name))
            {
                ret = -1;
                break;
            }
            memcpy(vprocs[slot].name, payload, len);
            vprocs[slot].name[len] = '\0';
            ret = 0;
            break;
        }
        case UC_SYS_WAIT:
        {
            unsigned int i;
            int slot = -1;

            for (i = 0; i < MAX_VPROCS; i++)
            {
                if (vprocs[i].used && vprocs[i].pid == (long long)req.a1)
                {
                    slot = (int)i;
                    break;
                }
            }
            if (slot < 0 || !vprocs[slot].exited)
            {
                ret = -1;
                break;
            }
            ret = vprocs[slot].exit_code;
            vproc_reap_owner(vprocs[slot].pid);
            memset(&vprocs[slot], 0, sizeof(vprocs[slot]));
            if (last_child == slot)
            {
                last_child = -1;
            }
            break;
        }
        case UC_SYS_EXIT:
        {
            int slot = -1;
            unsigned int i;
            long long pid = (long long)req.a2; /* opsiyonel hedef pid */

            if (pid == 0)
            {
                pid = cur_pid;
            }
            if (pid != cur_pid)
            {
                for (i = 0; i < MAX_VPROCS; i++)
                {
                    if (vprocs[i].used && vprocs[i].pid == pid)
                    {
                        slot = (int)i;
                        break;
                    }
                }
            }
            else if (last_child >= 0)
            {
                slot = last_child;
            }
            if (slot >= 0 && !vprocs[slot].exited)
            {
                vprocs[slot].exit_code = (long long)req.a1;
                vprocs[slot].exited = 1;
            }
            ret = 0;
            break;
        }
        case UC_SYS_SHM_CREATE:
        {
            unsigned int i;
            size_t size = (size_t)req.a1;

            if (size == 0 || size > MAX_PAYLOAD)
            {
                break;
            }
            for (i = 0; i < MAX_SHM; i++)
            {
                if (!shms[i].used)
                {
                    break;
                }
            }
            if (i == MAX_SHM)
            {
                break;
            }
            shms[i].ptr = mmap(NULL, size, PROT_READ | PROT_WRITE,
                               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            if (shms[i].ptr == MAP_FAILED)
            {
                shms[i].ptr = NULL;
                break;
            }
            shms[i].used = 1;
            shms[i].size = size;
            ret = (long long)(i + 1U);
            break;
        }
        case UC_SYS_SHM_WRITE:
        {
            unsigned int h = (unsigned int)req.a1 - 1U;
            size_t off = (size_t)req.a2;

            if (h >= MAX_SHM || !shms[h].used || off > shms[h].size ||
                got > shms[h].size - off)
            {
                break;
            }
            memcpy((unsigned char *)shms[h].ptr + off, payload, got);
            ret = (long long)got;
            break;
        }
        case UC_SYS_SHM_READ:
        {
            unsigned int h = (unsigned int)req.a1 - 1U;
            size_t off = (size_t)req.a2;
            size_t len = (size_t)req.a3;

            if (h < MAX_SHM && shms[h].used && off <= shms[h].size &&
                len <= shms[h].size - off && len <= MAX_PAYLOAD)
            {
                memcpy(payload, (const unsigned char *)shms[h].ptr + off, len);
                ret = (long long)len;
                send_reply(req.nr, req.seq, ret, payload, len);
                continue;
            }
            break;
        }
        case UC_SYS_SHM_DESTROY:
        {
            unsigned int h = (unsigned int)req.a1 - 1U;

            if (h >= MAX_SHM || !shms[h].used)
            {
                break;
            }
            munmap(shms[h].ptr, shms[h].size);
            memset(&shms[h], 0, sizeof(shms[h]));
            ret = 0;
            break;
        }
        case UC_SYS_IPC_SEND:
        {
            unsigned int i;

            if (got > IPC_MSG_MAX)
            {
                ret = -1;
                break;
            }
            for (i = 0; i < MAX_MSG; i++)
            {
                if (!ipcq[i].used)
                {
                    break;
                }
            }
            if (i == MAX_MSG)
            {
                ret = -1;
                break;
            }
            memset(&ipcq[i], 0, sizeof(ipcq[i]));
            ipcq[i].used = 1;
            ipcq[i].from = cur_pid;
            ipcq[i].to = (long long)req.a1;
            ipcq[i].len = (unsigned int)got;
            memcpy(ipcq[i].data, payload, got);
            ret = 0;
            break;
        }
        case UC_SYS_IPC_RECV:
        {
            unsigned int i;
            size_t want_len = (size_t)req.a2;
            long long want_from = (long long)req.a1;

            if (want_len > IPC_MSG_MAX)
            {
                want_len = IPC_MSG_MAX;
            }
            for (i = 0; i < MAX_MSG; i++)
            {
                if (!ipcq[i].used)
                {
                    continue;
                }
                if (want_from != 0 && ipcq[i].from != want_from)
                {
                    continue;
                }
                if (ipcq[i].to != 0 && ipcq[i].to != cur_pid)
                {
                    continue;
                }
                break;
            }
            if (i == MAX_MSG)
            {
                ret = -1;
                break;
            }
            if (want_len > ipcq[i].len)
            {
                want_len = ipcq[i].len;
            }
            memcpy(payload, ipcq[i].data, want_len);
            ret = (long long)want_len;
            memset(&ipcq[i], 0, sizeof(ipcq[i]));
            send_reply(req.nr, req.seq, ret, payload, want_len);
            continue;
        }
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
