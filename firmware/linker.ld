/* The watch system. Three parts are copied into RAM; .bss is only reserved. */
SECTIONS
{
    . = 0x20000400;
    .data1 : { data_start = .; *(.rodata*) *(.data*) *(.cold*) . = ALIGN(4); data_end = .; }
    .bss (NOLOAD) : { bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); bss_end = .; }
    ASSERT(. < 0x20028C00, "data and variables too big")

    . = 0x20028C00;
    .text : { code_start = .; KEEP(*(.start)) *(.text*) . = ALIGN(4); code_end = .; }
    ASSERT(. <= 0x20035600, "code too big")

    . = 0x20038B00;
    .far1 : { far_start = .; KEEP(*(.vec)) *(.far*) . = ALIGN(4); far_end = .; }
    ASSERT(. < 0x2003DD00, "far too big")

    /DISCARD/ : { *(.ARM.*) *(.comment) }
}
