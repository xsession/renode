OUTPUT_ARCH(m68k) ENTRY(start)
SECTIONS { .text 0 : { *(.vectors) *(.text*) *(.rodata*) . = ALIGN(4); _etext = .; }
 .data 0x20000000 : AT(_etext) { _data = .; *(.data*) . = ALIGN(4); _edata = .; }
 .bss : { _bss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } }
