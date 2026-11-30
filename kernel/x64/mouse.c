/* PS/2 fare sürücüsü. 3 baytlık paketleri çözer, VGA text ızgarasında
   ters video imleç çizer. Konum karakter hücresi birimindedir. */

#include "mouse.h"
#include "i8042.h"
#include "screen.h"

static unsigned char pkt[3];
static unsigned int pkt_i;

static unsigned int mx, my, mbuttons;
static int mvalid;

static void decode(unsigned char b0, signed char dx, signed char dy)
{
    int nx = (int)mx + (int)dx;
    int ny = (int)my - (int)dy;

    mbuttons = (unsigned char)(b0 & 0x07U);
    if (nx < 0)
    {
        nx = 0;
    }
    if (nx >= (int)SCREEN_COLS)
    {
        nx = (int)SCREEN_COLS - 1;
    }
    if (ny < 0)
    {
        ny = 0;
    }
    if (ny >= (int)SCREEN_ROWS)
    {
        ny = (int)SCREEN_ROWS - 1;
    }
    mx = (unsigned int)nx;
    my = (unsigned int)ny;
    mvalid = 1;
    screen_cursor(mx, my);
}

void mouse_init(void)
{
    pkt_i = 0;
    mx = SCREEN_COLS / 2U;
    my = SCREEN_ROWS / 2U;
    mbuttons = 0;
    mvalid = 1;
    /* 0xF4: stream mode. ACK/artık baytlar init sırasında atılır. */
    i8042_cmd(0xD4);
    i8042_data(0xF4);
    i8042_flush();
    screen_cursor(mx, my);
}

void mouse_irq(void)
{
    pkt[pkt_i++] = i8042_read();
    if (pkt_i < 3U)
    {
        return;
    }
    pkt_i = 0;
    if (pkt[0] == 0xFAU)          /* gecikmiş ACK ise paket sayılmaz */
    {
        return;
    }
    decode(pkt[0], (signed char)pkt[1], (signed char)pkt[2]);
}

void mouse_read(unsigned char out[4])
{
    out[0] = mbuttons;
    out[1] = (unsigned char)mx;
    out[2] = (unsigned char)my;
    out[3] = (unsigned char)(mvalid ? 1U : 0U);
}

int mouse_selftest(void)
{
    unsigned int ox = mx, oy = my;
    unsigned char ob = mbuttons;
    int ov = mvalid;

    mx = 0;
    my = 0;
    decode(0x09U, 10, -10);       /* sol tuş, sağa 10, yukarı 10 */
    if (!(mbuttons & 0x01U) || mx != 10U || my != 10U)
    {
        return -1;
    }
    mx = ox;
    my = oy;
    mbuttons = ob;
    mvalid = ov;
    screen_cursor(mx, my);
    return 0;
}
