/* En küçük statik x86_64 ELF: QEMU user-mode ile ARM64 üzerinde çalışır. */
.section .rodata
msg:
    .ascii "hello from x64 (QEMU uyumluluk katmani)\n"
.set msglen, . - msg

.section .text
.global _start
.type _start, @function
_start:
    mov $1, %rax          /* write */
    mov $1, %rdi          /* stdout */
    lea msg(%rip), %rsi
    mov $msglen, %rdx
    syscall

    mov $60, %rax         /* exit */
    xor %rdi, %rdi
    syscall
.size _start, . - _start
