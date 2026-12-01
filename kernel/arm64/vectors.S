.section .text
.global vectors
.global vector_table_install
.extern exception_handler
.extern irq_handler

.macro SAVE_REGS
    sub sp, sp, #272
    stp x0, x1, [sp, #0]
    stp x2, x3, [sp, #16]
    stp x4, x5, [sp, #32]
    stp x6, x7, [sp, #48]
    stp x8, x9, [sp, #64]
    stp x10, x11, [sp, #80]
    stp x12, x13, [sp, #96]
    stp x14, x15, [sp, #112]
    stp x16, x17, [sp, #128]
    stp x18, x19, [sp, #144]
    stp x20, x21, [sp, #160]
    stp x22, x23, [sp, #176]
    stp x24, x25, [sp, #192]
    stp x26, x27, [sp, #208]
    stp x28, x29, [sp, #224]
    mrs x0, elr_el1
    mrs x1, spsr_el1
    mrs x2, esr_el1
    mrs x3, far_el1
    stp x30, x0, [sp, #240]
    stp x1, x2, [sp, #256]
    str x3, [sp, #264]
.endm

.macro RESTORE_REGS
    ldp x30, x0, [sp, #240]
    ldp x1, x2, [sp, #256]
    ldr x3, [sp, #264]
    msr elr_el1, x0
    msr spsr_el1, x1
    msr esr_el1, x2
    msr far_el1, x3
    ldp x0, x1, [sp, #0]
    ldp x2, x3, [sp, #16]
    ldp x4, x5, [sp, #32]
    ldp x6, x7, [sp, #48]
    ldp x8, x9, [sp, #64]
    ldp x10, x11, [sp, #80]
    ldp x12, x13, [sp, #96]
    ldp x14, x15, [sp, #112]
    ldp x16, x17, [sp, #128]
    ldp x18, x19, [sp, #144]
    ldp x20, x21, [sp, #160]
    ldp x22, x23, [sp, #176]
    ldp x24, x25, [sp, #192]
    ldp x26, x27, [sp, #208]
    ldp x28, x29, [sp, #224]
    add sp, sp, #272
.endm

.macro VEC_EXC label, type
.balign 128
\label:
    SAVE_REGS
    mov x0, #\type
    mov x1, sp
    bl exception_handler
    RESTORE_REGS
    eret
.endm

.macro VEC_IRQ label
.balign 128
\label:
    SAVE_REGS
    bl irq_handler
    RESTORE_REGS
    eret
.endm

.balign 2048
vectors:
    VEC_EXC vec_sp0_sync, 0
    VEC_EXC vec_sp0_irq,  1
    VEC_EXC vec_sp0_fiq,  2
    VEC_EXC vec_sp0_serr, 3
    VEC_EXC vec_spx_sync, 4
    VEC_IRQ vec_spx_irq
    VEC_EXC vec_spx_fiq,  6
    VEC_EXC vec_spx_serr, 7
    VEC_EXC vec_a64_sync, 8
    VEC_IRQ vec_a64_irq
    VEC_EXC vec_a64_fiq,  10
    VEC_EXC vec_a64_serr, 11
    VEC_EXC vec_a32_sync, 12
    VEC_EXC vec_a32_irq,  13
    VEC_EXC vec_a32_fiq,  14
    VEC_EXC vec_a32_serr, 15

vector_table_install:
    adr x0, vectors
    msr vbar_el1, x0
    isb
    ret
