/* PVH direct-boot stub: QEMU 32-bit korumalı modda girer.
   GDT -> 32-bit CS -> kimlik eşlemesi -> PAE + LME + SCE + PG -> 64-bit CS.
   Sayfa tabloları: 0-2MB kernel (supervisor), 2-4MB kernel, 4-8MB user. */

.code32
.section .text
.global pvh32_start
.type pvh32_start, @function
pvh32_start:
    cld
    mov $pvh_stack_top, %esp

    /* 1) GDT'yi yükle ve CS'yi 32-bit kod seçicisiyle yeniden yükle. */
    lgdt gdtr
    ljmp $0x08, $pvh32_cs
pvh32_cs:
    mov $0x10, %eax
    mov %eax, %ds
    mov %eax, %es
    mov %eax, %fs
    mov %eax, %gs
    mov %eax, %ss

    mov $0x3F8, %edx
    mov $'1', %al
    out %al, %dx

    /* 2) Ust seviyeler user erisimine acik (U/S=1); alt seviyeler karar verir.
          PML4 -> PDPT -> PD -> PT(0..3). 4-8MB araligi user (U/S=1). */
    mov $pml4, %eax
    mov $(pdpt + 7), %ecx
    mov %ecx, (%eax)
    mov $pdpt, %eax
    mov $(pd + 7), %ecx
    mov %ecx, (%eax)

    mov $pd, %eax
    mov $(pt0 + 3), %ecx
    mov %ecx, (%eax)
    mov $(pt1 + 3), %ecx
    mov %ecx, 8(%eax)
    mov $(pt2 + 7), %ecx
    mov %ecx, 16(%eax)
    mov $(pt3 + 7), %ecx
    mov %ecx, 24(%eax)
    mov $(pt4 + 3), %ecx
    mov %ecx, 32(%eax)
    mov $(pt5 + 3), %ecx
    mov %ecx, 40(%eax)

    mov $pt0, %edi
    xor %ecx, %ecx
    mov $512, %esi
1:
    mov %ecx, %eax
    or $3, %eax              /* kernel: present + RW */
    mov %eax, (%edi)
    movl $0, 4(%edi)
    add $0x1000, %ecx
    add $8, %edi
    dec %esi
    jnz 1b

    mov $pt1, %edi
    mov $0x200000, %ecx
    mov $512, %esi
2:
    mov %ecx, %eax
    or $3, %eax
    mov %eax, (%edi)
    movl $0, 4(%edi)
    add $0x1000, %ecx
    add $8, %edi
    dec %esi
    jnz 2b

    mov $pt2, %edi
    mov $0x400000, %ecx
    mov $512, %esi
3:
    mov %ecx, %eax
    or $7, %eax              /* user: present + RW + U/S */
    mov %eax, (%edi)
    movl $0, 4(%edi)
    add $0x1000, %ecx
    add $8, %edi
    dec %esi
    jnz 3b

    mov $pt3, %edi
    mov $0x600000, %ecx
    mov $512, %esi
4:
    mov %ecx, %eax
    or $7, %eax
    mov %eax, (%edi)
    movl $0, 4(%edi)
    add $0x1000, %ecx
    add $8, %edi
    dec %esi
    jnz 4b

    /* 8-12MB supervisor: fork/exec sirasinda fiziksel kopyalama penceresi. */
    mov $pt4, %edi
    mov $0x800000, %ecx
    mov $512, %esi
5:
    mov %ecx, %eax
    or $3, %eax
    mov %eax, (%edi)
    movl $0, 4(%edi)
    add $0x1000, %ecx
    add $8, %edi
    dec %esi
    jnz 5b

    mov $pt5, %edi
    mov $0xA00000, %ecx
    mov $512, %esi
6:
    mov %ecx, %eax
    or $3, %eax
    mov %eax, (%edi)
    movl $0, 4(%edi)
    add $0x1000, %ecx
    add $8, %edi
    dec %esi
    jnz 6b

    mov $pml4, %eax
    mov %eax, %cr3

    /* 3) PAE + LME(bit 8) + SCE(bit 0) + PG.
          SCE: syscall/sysret icin gerekli. */
    mov %cr4, %eax
    or $0x20, %eax
    mov %eax, %cr4
    mov $0xC0000080, %ecx
    rdmsr
    or $0x101, %eax
    xor %edx, %edx
    wrmsr
    mov %cr0, %eax
    or $0x80000000, %eax
    mov %eax, %cr0

    /* 4) 64-bit kod seçicisine far jump. */
    ljmp $0x18, $pvh_long

.code64
pvh_long:
    mov $0x3F8, %edx
    mov $'3', %al
    out %al, %dx
    mov $0x20, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    mov $pvh_stack_top, %rsp
    call kernel_main
pvh_hlt:
    hlt
    jmp pvh_hlt
.size pvh32_start, . - pvh32_start

.section .data
.align 16
.global gdt
gdt:
    .quad 0                          /* 0x00 null */
    .quad 0x00CF9A000000FFFF         /* 0x08 32-bit kernel code */
    .quad 0x00CF92000000FFFF         /* 0x10 32-bit kernel data */
    .quad 0x00AF9A000000FFFF         /* 0x18 64-bit kernel code (L=1) */
    .quad 0x00CF92000000FFFF         /* 0x20 64-bit kernel data */
    .quad 0x00CFF2000000FFFF         /* 0x28 user data (DPL=3) */
    .quad 0x00AFFA000000FFFF         /* 0x30 user code (DPL=3, L=1) */
    /* 0x38: BSP TSS, 0x48: AP TSS (ikisi de 2 qword). C doldurur. */
    .quad 0
    .quad 0
    .quad 0
    .quad 0
gdtr:
    .short gdt_end - gdt - 1
    .long gdt
gdt_end:

.section .bss
.align 4096
.global pml4
pml4:
    .skip 4096
.global pdpt
pdpt:
    .skip 4096
.global pd
pd:
    .skip 4096
.global pt0
pt0:
    .skip 4096
.global pt1
pt1:
    .skip 4096
.global pt2
pt2:
    .skip 4096
.global pt3
pt3:
    .skip 4096
.global pt4
pt4:
    .skip 4096
.global pt5
pt5:
    .skip 4096
.align 65536
pvh_stack_bottom:
    .skip 65536
pvh_stack_top:
