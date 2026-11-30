/* PC speaker: PIT kanal 2'yi kare dalga üreteci olarak kullanır.
   0x61 bit0 = kanal 2 gate, bit1 = hoparlör veri yolu. */

#include "speaker.h"

static void outb(unsigned short port, unsigned char v)
{
    __asm__ volatile("outb %0, %1" : : "a"(v), "d"(port));
}

static unsigned char inb(unsigned short port)
{
    unsigned char v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "d"(port));
    return v;
}

static void delay_ms(unsigned int ms)
{
    volatile unsigned long i;
    unsigned long n = (unsigned long)ms * 1200UL;

    for (i = 0; i < n; i++)
    {
        (void)inb(0x80);
    }
}

void speaker_init(void)
{
    outb(0x61, (unsigned char)(inb(0x61) & 0xFCU));
}

void speaker_beep(unsigned int freq_hz, unsigned int ms)
{
    unsigned long div;
    unsigned char portb;

    if (freq_hz == 0U || ms == 0U)
    {
        return;
    }
    div = 1193182UL / freq_hz;
    if (div == 0UL)
    {
        div = 1UL;
    }
    if (div > 65535UL)
    {
        div = 65535UL;
    }
    outb(0x43, 0xB6U);            /* kanal 2, LOB/HIB, mode 3 */
    outb(0x42, (unsigned char)(div & 0xFFU));
    outb(0x42, (unsigned char)((div >> 8) & 0xFFU));

    portb = inb(0x61);
    outb(0x61, (unsigned char)((portb & 0xFCU) | 0x03U));
    delay_ms(ms);
    outb(0x61, (unsigned char)(inb(0x61) & 0xFCU));
}

int speaker_selftest(void)
{
    speaker_beep(440U, 10U);
    if ((inb(0x61) & 0x03U) != 0U)
    {
        return -1;                /* hoparlör kapanmadı */
    }
    return 0;
}
