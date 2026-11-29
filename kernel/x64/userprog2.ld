OUTPUT_FORMAT(elf64-x86-64)
ENTRY(_start)

SECTIONS
{
    /* Surec 1, surec 0 ile ayni sanal adreste; ayri CR3 ile izole edilir. */
    . = 0;                 /* PIE: taban adresi yukleyici secer */

    .text : { *(.text .text.*) }
    .rodata : { *(.rodata .rodata.*) }
    .data : { *(.data .data.*) }
    .bss : { *(.bss .bss.*) }

    /DISCARD/ : { *(.note.gnu.property) *(.note.GNU-stack) *(.eh_frame) *(.comment) }
}
