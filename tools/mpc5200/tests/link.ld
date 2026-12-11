ENTRY(_start)
MEMORY
{
    flash (rx)  : ORIGIN = 0xFFF00000, LENGTH = 1M
    sdram (rwx) : ORIGIN = 0x00100000, LENGTH = 15M
}
SECTIONS
{
    .vectors : { KEEP(*(.vectors)) } > flash
    .text : { *(.text*) *(.rodata*) } > flash
    .data : { __data_start = .; *(.data*) *(.sdata*) . = ALIGN(4); __data_end = .; } > sdram AT > flash
    __data_load = LOADADDR(.data);
    .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(.sbss*) *(COMMON) . = ALIGN(4); __bss_end = .; } > sdram
}
