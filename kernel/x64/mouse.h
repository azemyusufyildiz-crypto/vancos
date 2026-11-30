#ifndef VANCOS_X64_MOUSE_H
#define VANCOS_X64_MOUSE_H

/* PS/2 fare: 3 baytlık paket, karakter hücresi bazlı imleç. */

void mouse_init(void);
void mouse_irq(void);
void mouse_read(unsigned char out[4]); /* buttons, x, y, valid */
int mouse_selftest(void);             /* 0 = OK */

#endif
