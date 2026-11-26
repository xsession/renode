MEMORY
{
    FLASH (rx) : ORIGIN = 0x00200030, LENGTH = 0x7FFD0
    RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 0x8000
}
SECTIONS
{
    .entry : { KEEP(*(.entry)) } > FLASH
    .vectors : ALIGN(0x200) { KEEP(*(.vectors)) } > FLASH
    .text : { *(.text*) *(.rodata*) } > FLASH
    .bss (NOLOAD) : { *(.bss*) *(COMMON) } > RAM
    .data : { *(.data*) } > RAM
}
