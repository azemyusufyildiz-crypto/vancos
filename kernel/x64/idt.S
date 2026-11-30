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

/* AP kesmeleri BSP zamanlayicisina dokunmaz: ayni cerceveye doner. */
.global ap_isr_0x06, ap_isr_0x0d, ap_isr_0x0e
.global ap_isr_0x20, ap_isr_0x30, ap_isr_0x31
ap_isr_0x06:
    pushq $0
    pushq $0x06
    jmp ap_isr_common
ap_isr_0x0d:                    /* CPU hata kodu birakir */
    pushq $0x0d
    jmp ap_isr_common
ap_isr_0x0e:                    /* #PF: CPU hata kodu birakir */
    pushq $0x0e
    jmp ap_isr_common
ap_isr_0x20:
    pushq $0
    pushq $0x20
    jmp ap_isr_common
ap_isr_0x30:
    pushq $0
    pushq $0x30
    jmp ap_isr_common
ap_isr_0x31:
    pushq $0
    pushq $0x31
    jmp ap_isr_common

.global ap_isr_common
.type ap_isr_common, @function
ap_isr_common:
    pushq $0
    pushq $0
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
    call ap_isr_dispatch
    hlt
.size ap_isr_common, . - ap_isr_common
