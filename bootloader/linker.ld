/* The starter: placed near the end of RAM, behind the original firmware. */
SECTIONS
{
    . = 0x2003DF00;
    .text : { KEEP(*(.vars)) KEEP(*(.first)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); }
    ASSERT(. <= 0x2003E600, "starter too big")
    /DISCARD/ : { *(.ARM.*) *(.comment) }
}
