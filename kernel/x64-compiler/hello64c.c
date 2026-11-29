/* ARM64 host üzerinde derlenen, x86_64 ELF çıktılı C örneği (libc yok). */

static void sys_write(const char *s, unsigned long n)
{
    __asm__ volatile("syscall"
                     :
                     : "a"(1UL), "D"(1UL), "S"(s), "d"(n)
                     : "rcx", "r11", "memory");
}

static void sys_exit(void)
{
    __asm__ volatile("syscall"
                     :
                     : "a"(60UL), "D"(0UL)
                     : "rcx", "r11", "memory");
}

void _start(void)
{
    static const char msg[] = "x64 C, ARM uzerinde derlendi (qemu-x86_64)\n";
    sys_write(msg, sizeof(msg) - 1);
    sys_exit();
    __builtin_unreachable();
}
