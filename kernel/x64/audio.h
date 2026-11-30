#ifndef VANCOS_X64_AUDIO_H
#define VANCOS_X64_AUDIO_H

/* Sound Blaster 16 (ISA 0x220), 16-bit PCM, DMA5 + IRQ5.
   QEMU: -device sb16,iobase=0x220,irq=5,dma=1,hdma=5,audiodev=a1 */

int audio_init(void);           /* 0 = DSP hazir */
int audio_selftest(void);       /* 0 = DMA PCM caldi ve IRQ geldi */
void audio_irq(void);           /* IRQ5: DSP 16-bit ack */

#endif
