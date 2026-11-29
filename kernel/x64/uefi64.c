/* UEFI x64 için uzantısız ELF yük denemesi: bootx64.efi bu ELF'i ESP'den
   okur, PT_LOAD segmentlerini kopyalar, ExitBootServices sonrası entry'a
   dallar. Payload COM1'e yazar ve hlt döngüsüne girer; UEFI çağrısı kullanmaz.
   -fPIE ile derlenir: yükleyici ET_EXEC'u rastgele pool'a taşır, bu yüzden
   veri erişimi RIP-relative olmalıdır. */

typedef unsigned char u8;
typedef unsigned short u16;

static void outb(u16 port, u8 value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "d"(port));
}

void _start(void)
{
    static const char msg[] = "VancOs x64 UEFI ELF payload OK\r\n";
    unsigned long i;

    for (i = 0; msg[i] != '\0'; i++)
    {
        outb((u16)0x3F8U, (u8)msg[i]);
    }
    for (;;)
    {
        __asm__ volatile("hlt");
    }
}
