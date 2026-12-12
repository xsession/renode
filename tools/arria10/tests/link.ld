/* Bare-metal programs for the Arria 10 HPS: everything in the 256 KB on-chip RAM. */
ENTRY(_start)
MEMORY { ocram (rwx) : ORIGIN = 0xFFE00000, LENGTH = 256K }
SECTIONS
{
    .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) } > ocram
    .data : { *(.data*) } > ocram
    .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss_end = .; } > ocram
    . = ALIGN(8);
    . += 0x1000; __irq_stack_top = .;
    . += 0x4000; __svc_stack_top = .;
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes) *(.comment) }
}
