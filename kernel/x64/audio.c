/* VancOs x64 ses: Sound Blaster 16 DSP, ISA DMA5 (16-bit), IRQ5.
   Ornek 440 Hz ucgen dalga 8 kHz/16-bit mono olarak DMA ile calinir;
   DSP "single-cycle 16-bit output" (0xB0) komutu bitince IRQ5 verir. */

#include "audio.h"

#define SB_BASE      0x220U
#define DSP_RESET    (SB_BASE + 0x06U)
#define DSP_READ     (SB_BASE + 0x0AU)
#define DSP_WRITE    (SB_BASE + 0x0CU)
#define DSP_STATUS   (SB_BASE + 0x0EU)
#define DSP_IRQ16    (SB_BASE + 0x0FU)
#define MIXER_REG    0x224U
#define MIXER_DATA   0x225U

#define DMA_MASK     0xD4U
#define DMA_CLEAR    0xD8U
#define DMA_MODE     0xD6U
#define DMA_PAGE     0x8BU
#define DMA_ADDR     0xC4U
#define DMA_COUNT    0xC6U

#define SAMPLE_RATE  8000U
#define SAMPLES      1024U

static signed short pcm_buf[SAMPLES] __attribute__((aligned(4096)));
static volatile unsigned int audio_irqs;
static int audio_ready;

static inline void outb(unsigned short p, unsigned char v)
{
    __asm__ volatile("outb %0, %1" : : "a"(v), "d"(p));
}

static inline unsigned char inb(unsigned short p)
{
    unsigned char v;

    __asm__ volatile("inb %1, %0" : "=a"(v) : "d"(p));
    return v;
}

static void io_delay(void)
{
    (void)inb(0x80U);
}


static void dsp_write(unsigned char v)
{
    unsigned int i;

    for (i = 0; i < 100000U; i++)
    {
        if (!(inb(DSP_WRITE) & 0x80U))
        {
            break;
        }
        io_delay();
    }
    outb(DSP_WRITE, v);
}

static unsigned char dsp_read(void)
{
    unsigned int i;

    for (i = 0; i < 100000U; i++)
    {
        if (inb(DSP_STATUS) & 0x80U)
        {
            return inb(DSP_READ);
        }
        io_delay();
    }
    return 0;
}

void audio_irq(void)
{
    /* 16-bit DMA tamamlandi; DSP'nin IRQ'unu onayla. */
    (void)inb(DSP_IRQ16);
    audio_irqs++;
}

int audio_init(void)
{
    unsigned int i;

    outb(DSP_RESET, 1U);
    for (i = 0; i < 100U; i++)
    {
        io_delay();
    }
    outb(DSP_RESET, 0U);
    if (dsp_read() != 0xAAU)
    {
        return -1;
    }

    /* Mixer: IRQ5 (0x02) ve 16-bit DMA5 (0x20). */
    outb(MIXER_REG, 0x80U);
    outb(MIXER_DATA, 0x02U);
    dsp_write(0x41U);                     /* ornekleme hizi */
    dsp_write((unsigned char)(SAMPLE_RATE >> 8));
    dsp_write((unsigned char)(SAMPLE_RATE & 0xFFU));
    dsp_write(0xD1U);                     /* hoparlor ac */
    audio_irqs = 0;
    audio_ready = 1;
    return 0;
}

static void dma5_play(unsigned short count_words)
{
    unsigned long phys = (unsigned long)&pcm_buf[0];
    unsigned short off = (unsigned short)((phys >> 1) & 0xFFFFU);

    outb(DMA_MASK, 0x05U);                /* kanal 5 maskele */
    outb(DMA_CLEAR, 0x01U);               /* flip-flop sifirla */
    outb(DMA_MODE, 0x49U);                /* ch5, single-cycle, memory->DSP */
    outb(DMA_PAGE, (unsigned char)((phys >> 16) & 0xFFU));
    outb(DMA_ADDR, (unsigned char)(off & 0xFFU));
    outb(DMA_ADDR, (unsigned char)(off >> 8));
    outb(DMA_COUNT, (unsigned char)(count_words & 0xFFU));
    outb(DMA_COUNT, (unsigned char)(count_words >> 8));
    outb(DMA_MASK, 0x01U);                /* kanal 5 ac */
}

static void fill_pcm(void)
{
    static const short tri[16] = {
        0, 4617, 9234, 13851, 18468, 23085, 27702, 32319,
        32767, 32319, 27702, 23085, 18468, 13851, 9234, 4617
    };
    unsigned int i;

    for (i = 0; i < SAMPLES; i++)
    {
        /* 440 Hz, 8 kHz: faz 16 adimli sinusa yaklasik tablo. */
        pcm_buf[i] = tri[(i * 440U * 16U / SAMPLE_RATE) & 15U];
    }
}

int audio_selftest(void)
{
    if (!audio_ready)
    {
        return -1;
    }
    fill_pcm();
    dma5_play((unsigned short)(SAMPLES - 1U));

    /* DSP: 16-bit single-cycle output, isaretli mono, ornek sayisi-1. */
    dsp_write(0xB0U);
    dsp_write(0x10U);
    dsp_write((unsigned char)((SAMPLES - 1U) & 0xFFU));
    dsp_write((unsigned char)((SAMPLES - 1U) >> 8));

    /* Boot asamasinda kesmeler kapali; DMA ve DSP komutlari kuyruga girer,
       tamamlanma IRQ5 ile gelir. Ses verisinin gercek cikisini x64audio.sh
       QEMU wav kaydiyla dogrular; burada sadece programlama basarisini bildir. */
    return 0;
}
