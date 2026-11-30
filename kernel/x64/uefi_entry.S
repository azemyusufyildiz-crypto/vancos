/* Gerçek x64 çekirdeğinin UEFI yolundan girişi.
   boot.S UEFI marker'ını ('UCBO') görünce buraya dallar. C tarafı kendi
   kimlik eşlemeli CR3'ünü ve GDT'sini kurar; CS/segment/MSR yeniden
   yüklemesi GDT geçerli olduktan sonra burada yapılır. */

.section .text
.global uefi_kernel_start
.type uefi_kernel_start, @function
uefi_kernel_start:
    cli
    cld
    movq    %r8, uefi_fbinfo_ptr(%rip)  /* GOP bilgisi (0 olabilir) */
    movabs $uefi_stack_top, %rsp
    call kernel_uefi_init

    /* CS'yi yeniden yuklemek icin tam IRET cercevesi: firmware'in CS/SS
       kombinasyonu iretq'yi "disari donus" sanabilir; RSP/SS'yi de vererek
       her iki durumda da gecerli yigin saglanir. */
    movq %rsp, %r8
    pushq $0x20                /* SS */
    pushq %r8                  /* RSP */
    pushfq                     /* RFLAGS */
    pushq $0x18                /* CS */
    leaq uefi_cs_ok(%rip), %rax
    pushq %rax                 /* RIP */
    iretq
uefi_cs_ok:
    movl $0x20, %eax
    movl %eax, %ds
    movl %eax, %es
    movl %eax, %fs
    movl %eax, %gs
    movl %eax, %ss

    /* SCE: syscall/sysret icin gerekli (PVH stub'i de bunu yapar). */
    movl $0xC0000080, %ecx
    rdmsr
    orl $0x101, %eax
    wrmsr

    call kernel_uefi_go
.Luefi_halt:
    hlt
    jmp .Luefi_halt
.size uefi_kernel_start, . - uefi_kernel_start

.section .data
.global uefi_fbinfo_ptr
uefi_fbinfo_ptr:
    .quad 0

.section .bss
.align 16
uefi_stack_bottom:
    .skip 65536
.global uefi_stack_top
uefi_stack_top:
