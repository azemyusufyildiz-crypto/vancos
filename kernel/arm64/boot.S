.section .text.boot, "ax"
.global _start
.extern kernel_main
.extern __bss_start
.extern __bss_end
.extern __stack_top

_start:
    /* Preserve the boot DTB pointer (x0) before BSS is cleared. */
    ldr x2, =boot_dtb_ptr
    str x0, [x2]

    /* Only run on CPU0; others park */
    mrs x1, mpidr_el1
    and x1, x1, #0xFF
    cbnz x1, .Lpark

    /* Kernel runs at EL1h (SP_EL1). Enable FP/SIMD so clang-generated code
     * (e.g. variadic kprintf) can use q registers without trapping. */
    msr spsel, #1
    mov x0, #(3 << 20)      /* CPACR_EL1.FPEN = 0b11 */
    msr cpacr_el1, x0
    isb
    ldr x0, =__stack_top
    mov sp, x0
    msr sp_el0, x0

    /* Zero BSS */
    ldr x0, =__bss_start
    ldr x1, =__bss_end
.Lbss:
    cmp x0, x1
    b.hs .Lbss_done
    str xzr, [x0], #8
    b .Lbss
.Lbss_done:
    bl vector_table_install
    bl kernel_main

.Lhalt:
    wfe
    b .Lhalt

.Lpark:
    wfe
    b .Lpark

/* Entry passed to PSCI CPU_ON. Only woken after BSS is initialized. */
.global secondary_entry
.extern secondary_main
secondary_entry:
    mrs x1, mpidr_el1
    and x1, x1, #0xFF
    cbz x1, .Lpark          /* CPU0 never comes through here */
    cmp x1, #4
    b.ge .Lpark             /* only 4 stacks reserved */
    ldr x0, =secondary_stacks
    mov x2, #8192
    mul x2, x1, x2
    add x0, x0, x2
    add x0, x0, #8192
    mov x2, #(3 << 20)
    msr cpacr_el1, x2
    isb
    msr spsel, #1
    mov sp, x0
    bl vector_table_install
    bl secondary_main
    b .

.section .data
.balign 8
.global boot_dtb_ptr
boot_dtb_ptr:
    .quad 0

.section .bss
.balign 4096
.global secondary_stacks
secondary_stacks:
    .space 4*8192
