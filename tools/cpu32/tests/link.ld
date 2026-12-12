/* platforms/cpus/mc68331.repl: 512 Kbytes ROM at 0, 256 Kbytes RAM at 0x100000 */
MEMORY
{
    rom (rx) : ORIGIN = 0x00000000, LENGTH = 512K
    ram (rwx) : ORIGIN = 0x00100000, LENGTH = 256K
}
ENTRY(_start)
SECTIONS
{
    .vectors : { KEEP(*(.vectors)) } > rom
    .text : { *(.text*) *(.rodata*) } > rom
    .results (NOLOAD) : { *(.results) } > ram
    .data : { __data_start = .; *(.data*) . = ALIGN(4); __data_end = .; } > ram AT > rom
    __data_load = LOADADDR(.data);
    .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss_end = .; } > ram
    __stack_top = ORIGIN(ram) + LENGTH(ram);
    /DISCARD/ : { *(.note*) *(.comment) }
}
