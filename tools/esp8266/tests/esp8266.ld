/* Bare-metal ESP8266 test programs: code in IRAM, data in DRAM (loaded directly as an ELF). */
ENTRY(_start)
MEMORY {
    iram (rx) : ORIGIN = 0x40100000, LENGTH = 0x8000
    dram (rw) : ORIGIN = 0x3FFE8000, LENGTH = 0x14000
}
SECTIONS {
    .vectors : { KEEP(*(.vectors)) } > iram
    .text : { *(.literal .text .literal.* .text.*) } > iram
    .rodata : { *(.rodata .rodata.*) } > dram
    .data : { *(.data .data.* .sdata .sdata.*) } > dram
    .bss (NOLOAD) : { _bss_start = .; *(.bss .bss.* .sbss .sbss.* COMMON); . = ALIGN(4); _bss_end = .; } > dram
    _stack_top = ORIGIN(dram) + LENGTH(dram);
}
