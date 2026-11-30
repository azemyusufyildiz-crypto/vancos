#ifndef VANCOS_X64_KEYBOARD_H
#define VANCOS_X64_KEYBOARD_H

/* PS/2 klavye (scancode set 1) + TR-Q yaklaşık harita. Çıktı UTF-8 baytlarıdır. */

#define KBD_RING_SIZE 128U

void keyboard_init(void);
void keyboard_irq(void);
unsigned long keyboard_read(char *buf, unsigned long len);
int keyboard_selftest(void);     /* 0 = OK */

#endif
