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
static volatile int heap_lock;

static void heap_lock_acquire(void)
{
    while (__sync_lock_test_and_set(&heap_lock, 1) != 0)
    {
        __asm__ volatile("pause");
    }
}

static void heap_lock_release(void)
{
    __sync_lock_release(&heap_lock);
}

static void heap_init(void)
{
    struct kblock *b = (struct kblock *)heap;

    b->size = HEAP_SIZE - HDR_SIZE;
    b->used = 0;
}

static int heap_walk_ok(void)
{
    unsigned long off;

    for (off = 0; off < HEAP_SIZE - HDR_SIZE;)
    {
        struct kblock *b = (struct kblock *)(heap + off);

        if (b->size < HDR_SIZE || b->size > HEAP_SIZE - off ||
            (b->size & (BLK_ALIGN - 1UL)) != 0UL)
        {
            return -1;
        }
        off += b->size;
    }
    return off == HEAP_SIZE - HDR_SIZE ? 0 : -1;
}

/* Serial mesaj kernel.c'de basılır; burada yalnızca sonuç döner. */
int kmalloc_test(void)
{
    void *a, *b, *c, *d, *p[5];
    int ok, i;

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

    /* Geriye birleştirmede aradaki ayrılmış blok atlanmamalı. */
    heap_init();
    for (i = 0; i < 5; i++)
    {
        p[i] = kmalloc(32);
        if (p[i] == 0)
        {
            return -1;
        }
    }
    kfree(p[1]);
    kfree(p[4]);
    kfree(p[3]);
    if (heap_walk_ok() != 0)
    {
        return -1;
    }
    heap_init();
    return ok;
}

void *kmalloc(unsigned long size)
{
    unsigned long need, off;
    void *result = 0;

    if (size == 0)
    {
        return 0;
    }
    need = (size + BLK_ALIGN - 1UL) & ~(BLK_ALIGN - 1UL);
    need += HDR_SIZE;

    heap_lock_acquire();
    for (off = 0; off < HEAP_SIZE;)
    {
        struct kblock *b = (struct kblock *)(heap + off);

        if (b->size < HDR_SIZE || b->size > HEAP_SIZE - off)
        {
            break;                /* bozulmuş heap */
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
            result = (unsigned char *)b + HDR_SIZE;
            break;
        }
        off += b->size;
    }
    heap_lock_release();
    return result;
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
    heap_lock_acquire();
    if (b->used != 1 || (unsigned char *)b < heap ||
        (unsigned char *)b >= heap + HEAP_SIZE)
    {
        heap_lock_release();
        return;
    }
    b->used = 0;

    /* Sonraki boş blokları yut. */
    for (;;)
    {
        off = (unsigned long)((unsigned char *)b - heap);
        if (b->size < HDR_SIZE || b->size > HEAP_SIZE - off)
        {
            heap_lock_release();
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

    /* Yalnızca hemen önceki boş blok birleştirilebilir. */
    prev = 0;
    for (off = 0; off < HEAP_SIZE;)
    {
        struct kblock *cur = (struct kblock *)(heap + off);

        if (cur->size < HDR_SIZE || cur->size > HEAP_SIZE - off)
        {
            heap_lock_release();
            return;
        }
        if (cur == b)
        {
            break;
        }
        if (!cur->used &&
            (unsigned char *)cur + cur->size == (unsigned char *)b)
        {
            prev = cur;
        }
        off += cur->size;
    }
    if (prev != 0)
    {
        prev->size += b->size;
    }
    heap_lock_release();
}
