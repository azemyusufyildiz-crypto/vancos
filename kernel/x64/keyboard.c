/* PS/2 klavye sürücüsü. Scancode set 1, TR-Q (Türkçe Q) haritası.
   Türkçe karakterler UTF-8 olarak üretilir; okuma ring buffer'ı IRQ'dan
   dolar, read(fd=0) syscall'i buradan tüketir. Harita yaklaşıktır. */

#include "keyboard.h"
#include "i8042.h"
#include "screen.h"

static volatile unsigned char kbd_ring[KBD_RING_SIZE];
static volatile unsigned int kbd_head;
static volatile unsigned int kbd_tail;
static volatile unsigned int kbd_shift;
static volatile unsigned int kbd_ext;

static void kbd_push_byte(unsigned char b, int echo)
{
    unsigned int next = (kbd_head + 1U) % KBD_RING_SIZE;

    if (next == kbd_tail)
    {
        return;                   /* buffer dolu */
    }
    kbd_ring[kbd_head] = b;
    kbd_head = next;
    if (echo && ((b >= 0x20U && b < 0x7FU) || b >= 0xA0U))
    {
        screen_putc((char)b);
    }
}

static int utf8_encode(unsigned int cp, unsigned char out[2])
{
    if (cp < 0x80U)
    {
        out[0] = (unsigned char)cp;
        return 1;
    }
    out[0] = (unsigned char)(0xC0U | (cp >> 6));
    out[1] = (unsigned char)(0x80U | (cp & 0x3FU));
    return 2;
}

/* TR-Q: fiziksel tuş konumları temel alınmıştır. Shift'li ASCII büyük harfler
   ve Türkçe karşılıkları üretilir; AltGr/ölü tuşlar kapsam dışıdır. */
static int trq_encode(unsigned char sc, unsigned int shift, unsigned char out[2])
{
    unsigned int cp = 0;

    if (sc >= 0x02U && sc <= 0x0BU)          /* 1..0 */
    {
        static const char shifted[] = "!@#$%^&*()";
        cp = shift ? (unsigned char)shifted[sc - 0x02U]
                   : (unsigned char)('0' + ((sc - 0x01U) % 10U));
        return utf8_encode(cp, out);
    }
    switch (sc)
    {
    case 0x29U: cp = shift ? '\'' : '"'; break;  /* ` / ~ tuşu */
    case 0x0CU: cp = shift ? '<' : ','; break;
    case 0x0DU: cp = shift ? '>' : '.'; break;
    case 0x10U: cp = shift ? 'Q' : 'q'; break;
    case 0x11U: cp = shift ? 'W' : 'w'; break;
    case 0x12U: cp = shift ? 'E' : 'e'; break;
    case 0x13U: cp = shift ? 'R' : 'r'; break;
    case 0x14U: cp = shift ? 'T' : 't'; break;
    case 0x15U: cp = shift ? 'Y' : 'y'; break;
    case 0x16U: cp = shift ? 'U' : 'u'; break;
    case 0x17U: cp = shift ? 'I' : 0x0131U; break;  /* ı */
    case 0x18U: cp = shift ? 'O' : 'o'; break;
    case 0x19U: cp = shift ? 'P' : 'p'; break;
    case 0x1AU: cp = shift ? 0x011EU : 0x011FU; break;  /* Ğ ğ */
    case 0x1BU: cp = shift ? 0x00DCU : 0x00FCU; break;  /* Ü ü */
    case 0x1EU: cp = shift ? 'A' : 'a'; break;
    case 0x1FU: cp = shift ? 'S' : 's'; break;
    case 0x20U: cp = shift ? 'D' : 'd'; break;
    case 0x21U: cp = shift ? 'F' : 'f'; break;
    case 0x22U: cp = shift ? 'G' : 'g'; break;
    case 0x23U: cp = shift ? 'H' : 'h'; break;
    case 0x24U: cp = shift ? 'J' : 'j'; break;
    case 0x25U: cp = shift ? 'K' : 'k'; break;
    case 0x26U: cp = shift ? 'L' : 'l'; break;
    case 0x27U: cp = shift ? 0x015EU : 0x015FU; break;  /* Ş ş */
    case 0x28U: cp = shift ? 0x0130U : 'i'; break;  /* İ / i */
    case 0x2CU: cp = shift ? '>' : '<'; break;
    case 0x2DU: cp = shift ? 'Z' : 'z'; break;
    case 0x2EU: cp = shift ? 'X' : 'x'; break;
    case 0x2FU: cp = shift ? 'C' : 'c'; break;
    case 0x30U: cp = shift ? 'V' : 'v'; break;
    case 0x31U: cp = shift ? 'B' : 'b'; break;
    case 0x32U: cp = shift ? 'N' : 'n'; break;
    case 0x33U: cp = shift ? 'M' : 'm'; break;
    case 0x34U: cp = shift ? 0x00D6U : 0x00F6U; break;  /* Ö ö */
    case 0x35U: cp = shift ? 0x00C7U : 0x00E7U; break;  /* Ç ç */
    case 0x39U: cp = ' '; break;
    case 0x1CU: cp = '\n'; break;
    case 0x0EU: cp = '\t'; break;
    case 0x0FU: cp = '\b'; break;
    case 0x01U: cp = 0x1BU; break;
    case 0x2BU: cp = shift ? '?' : ';'; break;
    default: return 0;
    }
    return utf8_encode(cp, out);
}

static int ext_encode(unsigned char sc, unsigned char out[4])
{
    switch (sc)
    {
    case 0x48U: out[0]=0x1B; out[1]='['; out[2]='A'; return 3;  /* up */
    case 0x50U: out[0]=0x1B; out[1]='['; out[2]='B'; return 3;  /* down */
    case 0x4DU: out[0]=0x1B; out[1]='['; out[2]='C'; return 3;  /* right */
    case 0x4BU: out[0]=0x1B; out[1]='['; out[2]='D'; return 3;  /* left */
    case 0x47U: out[0]=0x1B; out[1]='['; out[2]='H'; return 3;  /* home */
    case 0x4FU: out[0]=0x1B; out[1]='['; out[2]='F'; return 3;  /* end */
    case 0x53U: out[0]=0x1B; out[1]='['; out[2]='3'; out[3]='~'; return 4;
    case 0x1CU: out[0]='\n'; return 1;
    case 0x35U: out[0]='/'; return 1;
    default: return 0;
    }
}

void keyboard_init(void)
{
    kbd_head = 0;
    kbd_tail = 0;
    kbd_shift = 0;
    kbd_ext = 0;
    /* 0xF4: scancode reporting açık (ACK gelirse i8042_flush atar). */
    i8042_data(0xF4);
    i8042_flush();
}

void keyboard_irq(void)
{
    unsigned char sc = i8042_read();
    unsigned char out[4];
    int n = 0, i;

    if (sc == 0xE0U)
    {
        kbd_ext = 1;
        return;
    }
    if (sc == 0xE1U)
    {
        kbd_ext = 2;              /* Pause: sonraki baytları yoksay */
        return;
    }
    if (sc & 0x80U)               /* break */
    {
        unsigned char make = (unsigned char)(sc & 0x7FU);
        if (make == 0x2AU || make == 0x36U)
        {
            kbd_shift &= ~1U;
        }
        if (make == 0xE0U)
        {
            kbd_ext = 0;
        }
        return;
    }
    if (sc == 0x2AU || sc == 0x36U)
    {
        kbd_shift |= 1U;
        return;
    }
    if (kbd_ext == 2)
    {
        kbd_ext = 0;
        return;
    }
    if (kbd_ext == 1)
    {
        n = ext_encode(sc, out);
        kbd_ext = 0;
    }
    else
    {
        n = trq_encode(sc, kbd_shift, out);
    }
    for (i = 0; i < n; i++)
    {
        kbd_push_byte(out[i], out[i] >= 0x20U);
    }
}

unsigned long keyboard_read(char *buf, unsigned long len)
{
    unsigned long n = 0;

    while (n < len && kbd_tail != kbd_head)
    {
        buf[n++] = (char)kbd_ring[kbd_tail];
        kbd_tail = (kbd_tail + 1U) % KBD_RING_SIZE;
    }
    return n;
}

int keyboard_selftest(void)
{
    unsigned char out[2];
    unsigned char save_shift = (unsigned char)kbd_shift;

    kbd_shift = 0;
    if (trq_encode(0x10U, 0, out) != 1 || out[0] != 'q')
    {
        return -1;
    }
    if (trq_encode(0x17U, 0, out) != 2 ||
        out[0] != 0xC4U || out[1] != 0xB1U)   /* ı */
    {
        return -1;
    }
    if (trq_encode(0x1AU, 0, out) != 2 ||
        out[0] != 0xC4U || out[1] != 0x9FU)   /* ğ */
    {
        return -1;
    }
    kbd_shift = save_shift;
    return 0;
}
