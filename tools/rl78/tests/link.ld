/* RL78 core tests: vectors at 0, code and constants from 0x1000 (the mirror reaches them at 0xF1000), far constants at 0x20000 (reached through ES), RAM like the
 * R5F100xE (0xFEF00-0xFFEDF below the register banks). */
MEMORY {
    VEC (r) : ORIGIN = 0, LENGTH = 4
    ROM (rx) : ORIGIN = 0x1000, LENGTH = 0xe000
    FAR (r) : ORIGIN = 0x20000, LENGTH = 0x10000
    RAM (rw) : ORIGIN = 0xfef00, LENGTH = 0xf00
}
SECTIONS {
    .vec : { KEEP(*(.vec)) } > VEC
    .text : { *(.text*) *(.rodata*) *(.lowtext) } > ROM
    .frodata : { *(.frodata*) } > FAR
    .data : { __data_start = .; *(.data*) . = ALIGN(2); __data_end = .; } > RAM AT > ROM
    __data_load = LOADADDR(.data);
    .bss : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(2); __bss_end = .; } > RAM
    __rl78_abs__ = 0;
}
