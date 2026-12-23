/* The start chip writer: runs from RAM while the original firmware is stopped. */
SECTIONS
{
    . = 0x20010000;
    .text : { KEEP(*(.start)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); }
    .bss (NOLOAD) : { *(.bss*) *(COMMON) }
    ASSERT(. < 0x20018000, "installer too big")
    /DISCARD/ : { *(.ARM.*) *(.comment) }
}
