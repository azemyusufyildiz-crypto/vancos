/* VancOs x64 çekirdek heap'i. libc yok; sabit .bss alanı üzerinde
   boundary-tag ayırıcı. kmalloc/kfree serbest listeyi gerçekten kullanır
   (test: aynı boyutlu blok free sonrası aynı adresi geri alır). */

#include "kmalloc.h"

#define HEAP_SIZE       (64UL * 1024UL)
#define BLK_ALIGN       16UL
#define HDR_SIZE        sizeof(struct kblock)

struct kblock
{
    unsigned long size;          /* header + payload, BLK_ALIGN katı */
    unsigned long used;          /* 1 = ayrılmış, 0 = boş */
};

static unsigned char heap[HEAP_SIZE] __attribute__((aligned(4096)));

static void heap_init(void)
{
    struct kblock *b = (struct kblock *)heap;

    b->size = HEAP_SIZE - HDR_SIZE;
    b->used = 0;
}

/* Serial mesaj kernel.c'de basılır; burada yalnızca sonuç döner. */
int kmalloc_test(void)
{
    void *a, *b, *c, *d;
    int ok;

    heap_init();
    a = kmalloc(32);
    b = kmalloc(32);
    c = kmalloc(32);
    if (a == 0 || b == 0 || c == 0 || a == b || b == c)
    {
        return -1;
    }
    kfree(b);
    d = kmalloc(32);
    ok = (d == b) ? 0 : -1;
    kfree(a);
    kfree(c);
    kfree(d);
    return ok;
}

void *kmalloc(unsigned long size)
{
    unsigned long need, off;

    if (size == 0)
    {
        return 0;
    }
    need = (size + BLK_ALIGN - 1UL) & ~(BLK_ALIGN - 1UL);
    need += HDR_SIZE;

    for (off = 0; off < HEAP_SIZE;)
    {
        struct kblock *b = (struct kblock *)(heap + off);

        if (b->size == 0 || b->size > HEAP_SIZE - off)
        {
            return 0;             /* bozulmuş heap */
        }
        if (!b->used && b->size >= need)
        {
            unsigned long rest = b->size - need;

            if (rest >= HDR_SIZE + BLK_ALIGN)
            {
                struct kblock *nb = (struct kblock *)((unsigned char *)b + need);

                nb->size = rest;
                nb->used = 0;
                b->size = need;
            }
            b->used = 1;
            return (unsigned char *)b + HDR_SIZE;
        }
        off += b->size;
    }
    return 0;                     /* yer yok */
}

void kfree(void *ptr)
{
    struct kblock *b, *prev, *next;
    unsigned long off;

    if (ptr == 0)
    {
        return;
    }
    b = (struct kblock *)((unsigned char *)ptr - HDR_SIZE);
    if (b->used != 1 || (unsigned char *)b < heap ||
        (unsigned char *)b >= heap + HEAP_SIZE)
    {
        return;
    }
    b->used = 0;

    /* Sonraki boş blokları yut. */
    for (;;)
    {
        off = (unsigned long)((unsigned char *)b - heap);
        if (b->size > HEAP_SIZE - off)
        {
            return;
        }
        next = (struct kblock *)((unsigned char *)b + b->size);
        if ((unsigned char *)next + HDR_SIZE > heap + HEAP_SIZE ||
            next->used || next->size < HDR_SIZE)
        {
            break;                    /* son blok / bitiş işareti */
        }
        b->size += next->size;
    }

    /* Önceki boş blok varsa bu blok ona katılır. */
    prev = 0;
    for (off = 0; off < HEAP_SIZE;)
    {
        struct kblock *cur = (struct kblock *)(heap + off);

        if (cur->size == 0 || cur->size > HEAP_SIZE - off)
        {
            return;
        }
        if (cur == b)
        {
            break;
        }
        if (!cur->used)
        {
            prev = cur;
        }
        off += cur->size;
    }
    if (prev != 0)
    {
        prev->size += b->size;
    }
}
