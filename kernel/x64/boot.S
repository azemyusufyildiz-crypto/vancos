/* x86_64 Multiboot2 giriş kodu (QEMU -kernel ile boot edilir). */

/* PVH ELF notu: QEMU 64-bit ELF'i -kernel ile yuklerken bunu arar.
   Multiboot2 basligi da duruyor; ikisi birlikte çift boot yolu saglar. */
.section .note.Xen, "a", @note
.balign 4
.long 4                  /* namesz: "Xen\0" */
.long 4                  /* descsz: 32-bit fiziksel giris */
.long 18                 /* XEN_ELFNOTE_PHYS32_ENTRY */
.ascii "Xen\0"
.long pvh32_start        /* PVH giris adresi (32-bit stub) */

.section .multiboot, "a"
.align 8
multiboot_start:
    .long 0xE85250D6          /* Multiboot2 magic */
    .long 0                   /* i386 / uyumlu mod */
    .long multiboot_end - multiboot_start
    .long -(0xE85250D6 + 0 + (multiboot_end - multiboot_start))
    /* end tag */
    .short 0
    .short 0
    .long 8
multiboot_end:

.section .text
.global _start
.type _start, @function
_start:
    cmpl $0xE85250D6, %eax      /* Multiboot2 (QEMU -kernel) */
    je .Lmb_ok
    cmpl $0x5543424F, %eax      /* 'UCBO' (UEFI -> ELF jump) */
    jne hang
    jmp uefi_kernel_start       /* kendi CR3/GDT/stack'ini kurar */
.Lmb_ok:
    mov $stack_top, %rsp
    call kernel_main
hang:
    hlt
    jmp hang
.size _start, . - _start

.section .bss
.align 16
.global stack_top
stack_bottom:
    .skip 16384
stack_top:
