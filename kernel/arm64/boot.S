.section .text.boot, "ax"
.global _start
.extern kernel_main
.extern __bss_start
.extern __bss_end
.extern __stack_top

_start:
    /* Only run on CPU0; others park */
    mrs x1, mpidr_el1
    and x1, x1, #0xFF
    cbnz x1, .Lpark

    /* Kernel runs at EL1h (SP_EL1). EL0 tasks use SP_EL0; the vector entry
     * points decide which stack/context an exception came from. */
    msr spsel, #1
    ldr x0, =__stack_top
    mov sp, x0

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
    msr spsel, #1
    mov sp, x0
    bl vector_table_install
    bl secondary_main
    b .

.section .bss
.balign 4096
.global secondary_stacks
secondary_stacks:
    .space 4*8192
