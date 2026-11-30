/* PS/2 (8042) denetleyicisi: klavye ve fare için ortak giriş.
   Donanım yoksa/yanıt gelmezse timeout ile çıkılır; boot asla beklemez. */

#include "i8042.h"

#define KBD_DATA 0x60U
#define KBD_STAT 0x64U
#define KBD_CMD  0x64U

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

static int wait_write(void)
{
    volatile unsigned long i;

    for (i = 0; i < 100000UL; i++)
    {
        if (!(inb(KBD_STAT) & 0x02U))
        {
            return 1;
        }
    }
    return 0;
}

static int wait_read(void)
{
    volatile unsigned long i;

    for (i = 0; i < 100000UL; i++)
    {
        if (inb(KBD_STAT) & 0x01U)
        {
            return 1;
        }
    }
    return 0;
}

void i8042_cmd(unsigned char c)
{
    if (wait_write())
    {
        outb(KBD_CMD, c);
    }
}

void i8042_data(unsigned char c)
{
    if (wait_write())
    {
        outb(KBD_DATA, c);
    }
}

unsigned char i8042_read(void)
{
    if (wait_read())
    {
        return inb(KBD_DATA);
    }
    return 0;
}

void i8042_flush(void)
{
    volatile unsigned long i;

    for (i = 0; i < 64UL && (inb(KBD_STAT) & 0x01U); i++)
    {
        (void)inb(KBD_DATA);
    }
}

void i8042_unmask_irqs(void)
{
    /* master: IRQ0(PIT), IRQ1(KBD), IRQ2(cascade), IRQ5(SB16) açık.
       slave:  IRQ12(mouse) açık. */
    outb(0x21, 0xD8);
    outb(0xA1, 0xEF);
}

void i8042_init(void)
{
    unsigned char cfg;

    i8042_cmd(0xAD);              /* klavyeyi geçici kapat */
    i8042_cmd(0xA8);              /* fareyi geçici kapat */
    i8042_flush();

    i8042_cmd(0x20);              /* config register'ı oku */
    cfg = i8042_read();
    cfg |= 0x03U;                 /* bit0 kbd IRQ, bit1 mouse IRQ */
    cfg &= (unsigned char)~0x10U; /* bit4 = 0 -> klavye etkin */
    i8042_cmd(0x60);
    i8042_data(cfg);

    i8042_cmd(0xAE);              /* klavyeyi aç */
    i8042_cmd(0xA8);              /* fareyi aç */
    i8042_flush();
}
