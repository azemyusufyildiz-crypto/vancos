#ifndef VANCOS_X64_I8042_H
#define VANCOS_X64_I8042_H

/* PS/2 klavye + fare için paylaşılan 8042 denetleyicisi. */

void i8042_init(void);            /* aygıtları ve IRQ bitlerini kurar */
void i8042_cmd(unsigned char c);  /* 0x64 komut portu */
void i8042_data(unsigned char c); /* 0x60 veri portu */
unsigned char i8042_read(void);   /* 0x60'tan veri (timeout -> 0) */
void i8042_flush(void);           /* biriken çıktı baytlarını atar */
void i8042_unmask_irqs(void);     /* master IRQ1 + slave IRQ12 */

#endif
