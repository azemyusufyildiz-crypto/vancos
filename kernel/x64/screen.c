/* VGA text-mode sürücüsü. 0xB8000'de 80x25 hücre; her hücre
   ASCII bayt + öznitelik (renk). Kaydırma ve fare imleci burada yönetilir. */

#include "screen.h"

static volatile unsigned short *const vga =
    (volatile unsigned short *)0xB8000UL;

static unsigned int scr_row;
static unsigned int scr_col;
static unsigned char scr_attr = 0x07U;   /* açık gri / siyah */

/* Fare imleci çizildiğinde üzerine yazılan orijinal hücre. */
static unsigned int cur_x, cur_y;
static unsigned short cur_saved;
static int cur_visible;

static void screen_scroll(void)
{
    unsigned int i;

    for (i = 0; i < (SCREEN_COLS * (SCREEN_ROWS - 1U)); i++)
    {
        vga[i] = vga[i + SCREEN_COLS];
    }
    for (i = 0; i < SCREEN_COLS; i++)
    {
        vga[i] = (unsigned short)(0x0700U | (unsigned char)' ');
    }
}

void screen_init(void)
{
    scr_row = 0;
    scr_col = 0;
    scr_attr = 0x07U;
    cur_visible = 0;
    screen_clear();
}

void screen_clear(void)
{
    unsigned int i;

    for (i = 0; i < (SCREEN_COLS * SCREEN_ROWS); i++)
    {
        vga[i] = (unsigned short)(((unsigned short)scr_attr << 8) | ' ');
    }
    scr_row = 0;
    scr_col = 0;
    cur_visible = 0;
}

void screen_set_attr(unsigned char attr)
{
    scr_attr = attr;
}

unsigned short screen_cell(unsigned int x, unsigned int y)
{
    if (x >= SCREEN_COLS || y >= SCREEN_ROWS)
    {
        return 0;
    }
    return vga[y * SCREEN_COLS + x];
}

void screen_set_cell(unsigned int x, unsigned int y, unsigned short cell)
{
    if (x >= SCREEN_COLS || y >= SCREEN_ROWS)
    {
        return;
    }
    vga[y * SCREEN_COLS + x] = cell;
}

void screen_cursor(unsigned int x, unsigned int y)
{
    unsigned short cell;
    unsigned char attr;

    if (x >= SCREEN_COLS)
    {
        x = SCREEN_COLS - 1U;
    }
    if (y >= SCREEN_ROWS)
    {
        y = SCREEN_ROWS - 1U;
    }
    if (cur_visible)
    {
        screen_set_cell(cur_x, cur_y, cur_saved);
    }
    cur_x = x;
    cur_y = y;
    cell = screen_cell(x, y);
    cur_saved = cell;
    /* ön/arka planı değiştirerek ters video imleç */
    attr = (unsigned char)((cell >> 8) & 0xFFU);
    attr = (unsigned char)(((attr & 0x0FU) << 4) | ((attr >> 4) & 0x0FU));
    screen_set_cell(x, y,
                    (unsigned short)((cell & 0x00FFU) |
                                     ((unsigned short)attr << 8)));
    cur_visible = 1;
}

void screen_putc(char c)
{
    unsigned char ch = (unsigned char)c;
    unsigned short cell;

    if (ch == '\r')
    {
        scr_col = 0;
        return;
    }
    if (ch == '\n')
    {
        scr_row++;
        scr_col = 0;
        if (scr_row >= SCREEN_ROWS)
        {
            screen_scroll();
            scr_row = SCREEN_ROWS - 1U;
        }
        return;
    }
    if (ch == '\b')
    {
        if (scr_col != 0)
        {
            scr_col--;
        }
        return;
    }
    if (ch < 0x20U)
    {
        return;                   /* diğer kontrol karakterleri */
    }
    if (cur_visible && cur_y == scr_row && cur_x == scr_col)
    {
        screen_set_cell(cur_x, cur_y, cur_saved);
        cur_visible = 0;
    }
    cell = (unsigned short)(((unsigned short)scr_attr << 8) | ch);
    vga[scr_row * SCREEN_COLS + scr_col] = cell;
    scr_col++;
    if (scr_col >= SCREEN_COLS)
    {
        scr_col = 0;
        scr_row++;
        if (scr_row >= SCREEN_ROWS)
        {
            screen_scroll();
            scr_row = SCREEN_ROWS - 1U;
        }
    }
}

void screen_write_n(const char *s, unsigned long n)
{
    unsigned long i;

    for (i = 0; i < n; i++)
    {
        screen_putc(s[i]);
    }
}

void screen_write(const char *s)
{
    unsigned long n = 0;

    while (s[n] != '\0')
    {
        n++;
    }
    screen_write_n(s, n);
}

int screen_selftest(void)
{
    unsigned short cell;

    screen_clear();
    screen_set_attr(0x1FU);       /* beyaz / mavi */
    screen_write("VancOs drivers: SCREEN OK\r\n");
    cell = screen_cell(0, 0);
    screen_set_attr(0x07U);
    if ((unsigned char)cell != 'V' ||
        (unsigned char)((cell >> 8) & 0xFFU) != 0x1FU)
    {
        return -1;
    }
    return 0;
}
