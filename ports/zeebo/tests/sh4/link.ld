ENTRY(_start)
SECTIONS
{
    . = 0x8c800000;
    .text : { *(.text.start) *(.text .text.*) *(P) *(P.*) }
    .rodata : { *(.rodata .rodata.*) }
    /* data on its own page: a write to a page that holds code makes qemu translate it again each time */
    . = ALIGN(0x1000);
    .data : { *(.data .data.*) }
    . = ALIGN(4);
    __bss_start = .;
    .bss : { *(.bss .bss.*) *(COMMON) }
    . = ALIGN(4);
    __bss_end = .;
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
