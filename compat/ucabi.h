#ifndef VANCOS_UCABI_H
#define VANCOS_UCABI_H

/* VancOs paylasilan syscall ABI / A<->B kopru protokolu.
   A (ARM64 native) ve B (x64 cekirdek) ayni numa ve ayni 48/24 baytlik
   frame duzenini kullanir. Butun alanlar little-endian.

   Syscall numa:
     1  write(fd, len)        + payload
     3  getpid()
     4  gettick()             -> monotonic ms
     5  brk(delta)            -> onceki break
     6  fork()                -> kopru tarafinda desteklenmez (-1)
     7  exec(name,len)        -> desteklenmez (-1)
     8  wait(pid)             -> desteklenmez (-1)
     9  open(name,len,flags)  + payload -> host fd
     10 read(fd,len)          -> cevap frame'ini takip eden payload
     11 close(fd)
     12 lseek(fd,off)
     13 create(name,len)      -> yeni FAT16 dosyasi (x64 B tarafi)
     14 screen_write(buf,len) -> VGA text moduna yazar (x64 B)
     15 screen_clear()        -> ekrani temizler
     16 screen_color(attr)    -> VGA renk özniteligi (örn. 0x1F)
     17 beep(freq,ms)         -> PC speaker
     18 mouse_read(buf[4])    -> buttons,x,y,valid (x64 B)
     23 shm_create(size)      -> paylasilan bellek tanitici
     24 shm_write(h,off,len)  + payload -> yazilan bayt
     25 shm_read(h,off,len)   -> cevap payload'i
     26 shm_destroy(h)
     27 ipc_send(to,len)      + payload -> 0
     28 ipc_recv(from,len)    -> cevap payload'i
     29 socket(domain,type,protocol) -> fd (x64 B: AF_INET/SOCK_STREAM)
     30 connect(fd,sockaddr,len)     -> 0 (x64 B: TCP istemcisi)
     31 send(fd,buf,len,flags)       -> yazilan bayt (x64 B)
     32 recv(fd,buf,len,flags)       -> okunan bayt (x64 B)
     60 exit(code)            -> bekleyen cocugun cikis kodunu kaydeder

   Kopru uzerinde fork/exec/wait "sanal surec" olarak modellenir:
   fork() sanal pid dondurur, exec(name,len,pid) o pid'ye ad yazar,
   exit(code,pid) cikis kodunu kaydeder, wait(pid) kodu alir ve temizler.
   Eski uyum icin exec/exit pid verilmezse son cocuk hedeflenir.
   Bu gercek POSIX sureci/context switch degildir; host shim modelidir.
     240 ping(token)          -> token ^ 0xA5A5A5A5

   Kopru, istek frame'ini stdin'den; cevap frame'ini stdout'a yazar.
   Tanilamalar stderr'e gider, boylece binary akis bozulmaz. */

#define UCABI_MAGIC      0x55434142U   /* 'UCAB' */
#define UCABI_VERSION    2U

#define UC_SYS_WRITE     1U
#define UC_SYS_GETPID    3U
#define UC_SYS_GETTICK   4U
#define UC_SYS_BRK       5U
#define UC_SYS_FORK      6U
#define UC_SYS_EXEC      7U
#define UC_SYS_WAIT      8U
#define UC_SYS_OPEN      9U
#define UC_SYS_READ      10U
#define UC_SYS_CLOSE     11U
#define UC_SYS_LSEEK     12U
#define UC_SYS_CREATE    13U
#define UC_SYS_SCREEN_WRITE 14U
#define UC_SYS_SCREEN_CLEAR 15U
#define UC_SYS_SCREEN_COLOR 16U
#define UC_SYS_BEEP      17U
#define UC_SYS_MOUSE_READ 18U
#define UC_SYS_MKDIR     19U
#define UC_SYS_UNLINK    20U
#define UC_SYS_RMDIR     21U
#define UC_SYS_DEFRAG    22U
#define UC_SYS_SHM_CREATE 23U
#define UC_SYS_SHM_WRITE 24U
#define UC_SYS_SHM_READ  25U
#define UC_SYS_SHM_DESTROY 26U
#define UC_SYS_IPC_SEND  27U
#define UC_SYS_IPC_RECV  28U
#define UC_SYS_SOCKET    29U
#define UC_SYS_CONNECT   30U
#define UC_SYS_SEND      31U
#define UC_SYS_RECV      32U
#define UC_SYS_EXIT      60U
#define UC_SYS_PING      240U

#define UCABI_REQ_SIZE   48U
#define UCABI_RESP_SIZE  24U

struct ucabi_req
{
    unsigned int magic;           /* 0  */
    unsigned short version;       /* 4  */
    unsigned short nr;            /* 6  */
    unsigned long long a1;        /* 8  */
    unsigned long long a2;        /* 16 */
    unsigned long long a3;        /* 24 */
    unsigned long long a4;        /* 32 */
    unsigned int seq;             /* 40 */
    unsigned int crc;             /* 44: ilk 44 baytin CRC32'si */
} __attribute__((packed));

struct ucabi_resp
{
    unsigned int magic;           /* 0  */
    unsigned short version;       /* 4  */
    unsigned short nr;            /* 6  */
    unsigned long long ret;       /* 8  */
    unsigned int seq;             /* 16 */
    unsigned int crc;             /* 20: ilk 20 baytin CRC32'si */
} __attribute__((packed));

_Static_assert(sizeof(struct ucabi_req) == UCABI_REQ_SIZE,
               "ucabi_req wire boyutu 48 olmali");
_Static_assert(sizeof(struct ucabi_resp) == UCABI_RESP_SIZE,
               "ucabi_resp wire boyutu 24 olmali");

unsigned int ucabi_crc32(const void *data, unsigned long len);
void ucabi_req_encode(unsigned char *buf, const struct ucabi_req *r);
int ucabi_req_decode(const unsigned char *buf, struct ucabi_req *r);
void ucabi_resp_encode(unsigned char *buf, const struct ucabi_resp *r);
int ucabi_resp_decode(const unsigned char *buf, struct ucabi_resp *r);

#endif
