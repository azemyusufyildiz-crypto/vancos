#ifndef VANCOS_X64_SCREEN_H
#define VANCOS_X64_SCREEN_H

/* VGA text modu (80x25) sürücüsü: imleç, kaydırma, renk ve hücre erişimi. */

#define SCREEN_COLS 80U
#define SCREEN_ROWS 25U

/* UEFI GOP 32-bpp framebuffer. PVH/VGA text yolunda fb_active=0 kalır. */
void screen_fb_init(unsigned long base, unsigned long pitch,
                    unsigned int width, unsigned int height,
                    unsigned int bpp);
int screen_fb_active(void);
void screen_fb_rect(unsigned int x, unsigned int y, unsigned int w,
                    unsigned int h, unsigned int color);

void screen_init(void);
void screen_clear(void);
void screen_set_attr(unsigned char attr);
void screen_putc(char c);
void screen_write(const char *s);
void screen_write_n(const char *s, unsigned long n);
unsigned short screen_cell(unsigned int x, unsigned int y);
void screen_set_cell(unsigned int x, unsigned int y, unsigned short cell);
void screen_cursor(unsigned int x, unsigned int y);
int screen_selftest(void);       /* 0 = OK */

#endif
