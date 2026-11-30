/* SIPI vektörü 0x70 => AP gerçek modda CS=0x7000, taban 0x70000, IP=0.
   BSP bu blok 0x70000'a kopyalar. Önce 32-bit koda, oradan 64-bit koda
   geçilir. EFER MSR'i rdmsr olmadan doğrudan yazılır (AP'de rdmsr #GP).
   Kopya 0x70000'da çalıştığı için RIP-relative çağrı yerine mutlak dolaylı
   call kullanılır; uzak atlamalar da 0x70000 tabanlı offset kullanır. */

.code16
.section .text
.global ap_trampoline_start
ap_trampoline_start:
    cli
    cld
    movw $0x7000, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw $0xFFF0, %sp
    lgdt (ap_gdtr - ap_trampoline_start)

    /* 1) PE (PG olmadan) -> 32-bit kod seçicisi 0x08. CS tabanı 0 olduğu
       için offset, kopyanın lineer adresi olmalı. */
    movl %cr0, %eax
    orl $1, %eax
    movl %eax, %cr0
    ljmpl $0x08, $(0x70000 + (ap32_entry - ap_trampoline_start))

.align 8
ap_gdtr:
    .short 0x57                       /* 11 GDT girdisi (BSP+AP TSS) */
    .long gdt

.code32
.global ap32_entry
ap32_entry:
    movl $0x10, %eax
    movl %eax, %ds
    movl %eax, %es
    movl %eax, %ss
    movl %eax, %fs
    movl %eax, %gs

    /* 2) PAE + EFER.LME + CR3 (kimlik eşlemesi) + PG. */
    movl %cr4, %eax
    orl $0x20, %eax
    movl %eax, %cr4
    movl $0xC0000080, %ecx
    movl $0x101, %eax                 /* EFER.LME | SCE (syscall) */
    xorl %edx, %edx
    wrmsr
    movl $pml4, %eax
    movl %eax, %cr3
    movl %cr0, %eax
    orl $0x80000000, %eax
    movl %eax, %cr0
    ljmp $0x18, $(0x70000 + (ap_long_entry - ap_trampoline_start))

.code64
.global ap_long_entry
ap_long_entry:
    movl $0x20, %eax                  /* 64-bit kernel data */
    movl %eax, %ds
    movl %eax, %es
    movl %eax, %ss
    movabs $ap_stack_top, %rsp
    movabs $ap_main, %rax             /* RIP-relative call kopyada bozulur */
    call *%rax
ap_halt:
    hlt
    jmp ap_halt

.global ap_trampoline_end
ap_trampoline_end:

.section .bss
.align 4096
ap_stack_bottom:
    .skip 16384
.global ap_stack_top
ap_stack_top:

/* BSP'nin LAPIC MMIO eşlemesi için ayrı sayfa tabloları. */
.align 4096
.global pd_apic
pd_apic:
    .skip 4096
.align 4096
.global pt_apic
pt_apic:
    .skip 4096
