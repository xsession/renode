/* Bare-metal RP2040 layout for crt0.S: boot2 (256 bytes) and the program in the 2 MiB XIP flash, data in SRAM */
MEMORY
{
    FLASH (rx) : ORIGIN = 0x10000000, LENGTH = 2048K
    RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 256K
    SCRATCH (rwx) : ORIGIN = 0x20040000, LENGTH = 8K
}
ENTRY(reset_handler)
SECTIONS
{
    .boot2 : { KEEP(*(.boot2)) } > FLASH
    .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) . = ALIGN(4); } > FLASH
    .ARM.exidx : { *(.ARM.exidx*) } > FLASH
    .data : { __data_start = .; *(.data*) . = ALIGN(4); __data_end = .; } > RAM AT > FLASH
    __data_load = LOADADDR(.data);
    .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss_end = .; } > RAM
    __stack_top = ORIGIN(SCRATCH) + LENGTH(SCRATCH);
}
