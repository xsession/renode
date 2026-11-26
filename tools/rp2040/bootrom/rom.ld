MEMORY { ROM (rx) : ORIGIN = 0x00000000, LENGTH = 64K }
SECTIONS
{
    .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) } > ROM
    .data : { *(.data*) *(.bss*) *(COMMON) } > ROM
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) }
}
