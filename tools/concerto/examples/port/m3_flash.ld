/* GNU ld version of controlSUITE's F28M35x_generic_M3_FLASH.cmd (tools/concerto/examples): the M-Boot ROM
 * branches to 0x00200030 (.resetisr), the vector table sits at 0x00200200 (.intvecs), code and constants
 * from 0x00200400, data/heap/stack in C2/C3 (0x20004900-0x20007FFF), the IPC buffers in the M3-to-C28
 * (0x2007F800) and C28-to-M3 (0x2007F000) message RAMs, .vtable (IntRegister) and .bss in C0/C1 (TI lets .bss
 * spill across C0-C3; GNU ld cannot split it). */
ENTRY(ResetISR)
MEMORY
{
    RESETISR (rx) : ORIGIN = 0x00200030, LENGTH = 0x8
    INTVECS (rx)  : ORIGIN = 0x00200200, LENGTH = 0x1B0
    FLASH (rx)    : ORIGIN = 0x00200400, LENGTH = 0x7FB00
    C0C1 (rwx)    : ORIGIN = 0x20000000, LENGTH = 0x4000
    C2C3 (rwx)    : ORIGIN = 0x20004900, LENGTH = 0x3700
    S0S7 (rwx)    : ORIGIN = 0x20008000, LENGTH = 0x10000
    CTOMRAM (r)   : ORIGIN = 0x2007F000, LENGTH = 0x800
    MTOCRAM (rwx) : ORIGIN = 0x2007F800, LENGTH = 0x800
}
SECTIONS
{
    .resetisr : { KEEP(*(.resetisr)) KEEP(*(.text.ResetISR)) } > RESETISR
    .intvecs : ALIGN(512) { KEEP(*(.intvecs)) } > INTVECS
    .text : ALIGN(8)
    {
        *(.text*) *(.rodata*) *(.const*)
        . = ALIGN(4);
        __init_array_start = .; KEEP(*(.init_array*)) __init_array_end = .;
        RamfuncsLoadStart = .; RamfuncsRunStart = .; RamfuncsLoadEnd = .; RamfuncsRunEnd = .;
    } > FLASH
    .ARM.exidx : { *(.ARM.exidx*) } > FLASH
    RamfuncsLoadSize = 0; RamfuncsRunSize = 0;
    .vtable (NOLOAD) : ALIGN(1024) { *(.vtable) } > C0C1
    .data : ALIGN(4) { __data_start__ = .; *(.data*) . = ALIGN(4); __data_end__ = .; } > C2C3 AT > FLASH
    __data_load__ = LOADADDR(.data);
    /* TI's crc_table() tables, filled in after linking (build_example.py) */
    .TI.crctab : ALIGN(8) { KEEP(*(.TI.crctab)) } > FLASH
    .bss (NOLOAD) : ALIGN(4) { __bss_start__ = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss_end__ = .; } > C0C1
    .heap (NOLOAD) : ALIGN(8) { end = .; _end = .; . += 0x400; } > C2C3
    .stack (NOLOAD) : ALIGN(8) { . += 0x800; __STACK_END = .; } > C2C3
    /* SHARERAMSn in Sn (8 KB blocks), as TI's F28M35x_generic_wshared_M3_*.cmd */
    .sharerams0 0x20008000 (NOLOAD) : { *(SHARERAMS0) }
    .sharerams1 0x2000A000 (NOLOAD) : { *(SHARERAMS1) }
    .sharerams2 0x2000C000 (NOLOAD) : { *(SHARERAMS2) }
    .sharerams3 0x2000E000 (NOLOAD) : { *(SHARERAMS3) }
    .sharerams4 0x20010000 (NOLOAD) : { *(SHARERAMS4) }
    .sharerams5 0x20012000 (NOLOAD) : { *(SHARERAMS5) }
    .sharerams6 0x20014000 (NOLOAD) : { *(SHARERAMS6) }
    .sharerams7 0x20016000 (NOLOAD) : { *(SHARERAMS7) }
    .shared (NOLOAD) : { *(.shared*) } > S0S7
    .mtoc (NOLOAD) : { *(PUTBUFFER) *(PUTWRITEIDX) *(GETREADIDX) *(MTOCMSGRAM*) } > MTOCRAM
    .ctom (NOLOAD) : { *(GETBUFFER) *(GETWRITEIDX) *(PUTREADIDX) *(CTOMMSGRAM*) } > CTOMRAM
    /DISCARD/ : { *(.z1secvalues) *(.z1_csm_rsvd) *(.z2secvalues) *(.z2_csm_rsvd) }
}
