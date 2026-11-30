/* IDT stub'lari: istisnalar ve PIT IRQ0 (0x20).
   Hata kodu olmayanlar icin 0, olanlar icin CPU'nun bastigi kod kullanilir.
   Ortak cerceve: [0..1] hizalama, [2..16] GPR, [17] vektor,
   [18] hata kodu, [19] RIP, [20] CS, [21] RFLAGS. */

.code64
.section .text

.macro isr_noerr vec
isr_\vec:
    pushq $0
    pushq $\vec
    jmp isr_common
.endm

.macro isr_err vec
isr_\vec:
    pushq $\vec
    jmp isr_common
.endm

.global isr_0, isr_6, isr_13, isr_14, isr_0x20, isr_0x21, isr_0x25, isr_0x2c
isr_noerr 0
isr_noerr 6
isr_err 13
isr_err 14
isr_noerr 0x20
isr_noerr 0x21                    /* IRQ1: PS/2 klavye */
isr_noerr 0x2c                    /* IRQ12: PS/2 fare (slave IRQ4) */
isr_noerr 0x25                    /* IRQ5: SB16 16-bit DMA tamamlandi */

.global isr_common
.type isr_common, @function
isr_common:
    pushq $0                    /* 16-byte hizalama */
    pushq $0                    /* yer tutucu */
    pushq %rax
    pushq %rbx
    pushq %rcx
    pushq %rdx
    pushq %rsi
    pushq %rdi
    pushq %rbp
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    movq %rsp, %rdi
    call isr_dispatch           /* sched_iret ile baska cerceveye gecer */
    hlt                         /* buraya gelinmez */
.size isr_common, . - isr_common
