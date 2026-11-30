/* VancOs x64 SMP desteği. BSP, LAPIC MMIO sayfasını ayrı bir PD/PT
   zinciriyle eşler, LAPIC'i etkinleştirir ve INIT/SIPI IPI'ları ile AP'yi
   0x70000'daki 16-bit -> 32-bit -> 64-bit trampoline'a yönlendirir.
   AP kendi GDT/TSS/IDT/syscall yoluyla ring3 programi calistirir; BSP'nin
   global zamanlayici durumu AP tarafindan kullanilmaz. */

#include "smp.h"

extern unsigned long pdpt[512];
extern unsigned long pd_apic[512];
extern unsigned long pt_apic[512];
extern unsigned char ap_trampoline_start[];
extern unsigned char ap_trampoline_end[];

volatile int ap_alive;
volatile int ap_user_ready;          /* BSP: AP kullanici cercevesi hazir */
volatile unsigned long ap_ticks;

#define APIC_BASE 0xFEE00000UL

static void ap_puts(const char *s);

static void outb(unsigned short port, unsigned char value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "d"(port));
}

static unsigned char inb(unsigned short port)
{
    unsigned char v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "d"(port));
    return v;
}

static unsigned long long rdmsr64(unsigned int msr)
{
    unsigned int lo, hi;

    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((unsigned long long)hi << 32) | (unsigned long long)lo;
}

static void wrmsr64(unsigned int msr, unsigned long long value)
{
    __asm__ volatile("wrmsr"
                     :
                     : "c"(msr),
                       "a"((unsigned int)value),
                       "d"((unsigned int)(value >> 32)));
}

static unsigned long read_cr3(void)
{
    unsigned long v;

    __asm__ volatile("movq %%cr3, %0" : "=r"(v));
    return v;
}

static void load_cr3(unsigned long v)
{
    __asm__ volatile("movq %0, %%cr3" : : "r"(v) : "memory");
}

static void apic_write(unsigned int off, unsigned int value)
{
    *(volatile unsigned int *)(APIC_BASE + off) = value;
}

static void ap_delay(void)
{
    volatile unsigned long i;

    for (i = 0; i < 200000UL; i++)
    {
        (void)inb(0x80);
    }
}

void smp_init(void)
{
    unsigned long long base;
    unsigned long i, n;
    unsigned char *src, *dst;

    /* AP yalnızca BSP tarafından başlatılır (IA32_APIC_BASE bit 8). */
    base = rdmsr64(0x1B);
    if (!(base & 0x100UL))
    {
        return;
    }

    /* APIC MMIO: pml4[0]->pdpt[3]->pd_apic[0x1F7]->pt_apic[0]
       (0xFEE00000 lineer adresi). */
    pdpt[3] = (unsigned long)pd_apic | 3UL;
    pd_apic[0x1F7UL] = (unsigned long)pt_apic | 3UL;
    pt_apic[0] = APIC_BASE | 3UL;
    load_cr3(read_cr3());

    wrmsr64(0x1B, base | 0x800UL);       /* LAPIC enable (MSR) */
    apic_write(0xF0, 0x1FFU);             /* SPIV: APIC etkin, spurious 0xFF */
    ap_delay();                          /* LAPIC'in etkinleşmesi için */

    /* SIPI vektörü 0x70 => CS=0x7000, gerçek mod tabanı 0x70000. */
    src = (unsigned char *)ap_trampoline_start;
    dst = (unsigned char *)0x70000UL;
    n = (unsigned long)(ap_trampoline_end - ap_trampoline_start);
    for (i = 0; i < n; i++)
    {
        dst[i] = src[i];
    }

    apic_write(0x310, 0U);                       /* ICR high */
    apic_write(0x300, 0x000C4500U);              /* INIT, herkes hariç self */
    ap_delay();
    apic_write(0x300, 0x000C4670U);              /* SIPI, vektör 0x70 */
    ap_delay();
    apic_write(0x300, 0x000C4670U);              /* ikinci SIPI */
}

int smp_wait_ap(void)
{
    volatile unsigned long i;

    for (i = 0; i < 100000UL && !ap_alive; i++)
    {
        (void)inb(0x80);
    }
    return ap_alive;
}

/* AP'nin kendi LAPIC'ini kurar. MMIO eşlemesi AP'nin CR3'ünde de var
   (ortak pdpt -> pd_apic); timer yerine BSP IPI'leri kullaniliyor. */
void ap_lapic_init(void)
{
    wrmsr64(0x1B, APIC_BASE | 0x800UL);   /* LAPIC enable (rdmsr'siz) */
    apic_write(0xF0, 0x1FFU);             /* SPIV: etkin, spurious 0xFF */
    apic_write(0x80, 0U);                 /* TPR: tum vektorler kabul */
}

void ap_lapic_timer_start(unsigned int vector, unsigned int count)
{
    ap_lapic_init();
    apic_write(0xE0, 0x03U);              /* divider 16 */
    apic_write(0x320, 0x10000U | vector); /* once maskele */
    apic_write(0x380, 0U);
    apic_write(0x380, count);
    apic_write(0x320, vector);            /* one-shot: ISR yeniden kurar */
}

void ap_lapic_timer_rearm(unsigned int count)
{
    apic_write(0x380, count);
}

void ap_lapic_eoi(void)
{
    apic_write(0xB0, 0U);
}

/* BSP -> AP IPI: "all excluding self" kisayolu, vektor 0x31.
   AP'nin kesme yolu boylece gercek LAPIC IPI ile dogrulanir. */
void apic_send_ipi(unsigned int vector)
{
    apic_write(0x310, 0U);
    apic_write(0x300, 0x000C4000U | vector);
}

static void ap_puts(const char *s)
{
    while (*s != '\0')
    {
        while (!(inb(0x3FD) & 0x20U))
        {
            __asm__ volatile("pause");
        }
        outb(0x3F8, (unsigned char)*s);
        s++;
    }
}

extern void ap_user_start(void);

void ap_main(void)
{
    volatile unsigned long i;

    ap_alive = 1;
    ap_puts("AP alive\r\n");
    for (i = 0; i < 100000000UL && !ap_user_ready; i++)
    {
        (void)inb(0x80);
    }
    if (ap_user_ready)
    {
        ap_user_start();              /* ring3'e gecer, donmez */
    }
    ap_puts("AP: user frame hazir degil, park\r\n");
    for (;;)
    {
        __asm__ volatile("hlt");
    }
}
