/* RL78 core tests, assembly: the reset vector, the CALLT table at 0x80, the BRK vector at 0x7E, code at 0x1000,
 * far data at 0x20000. */
MEMORY {
    VEC (r) : ORIGIN = 0, LENGTH = 2
    BRK (r) : ORIGIN = 0x7e, LENGTH = 2
    CALLT (r) : ORIGIN = 0x80, LENGTH = 0x40
    ROM (rx) : ORIGIN = 0x1000, LENGTH = 0xe000
    FAR (r) : ORIGIN = 0x20000, LENGTH = 0x10000
}
SECTIONS {
    .vec : { KEEP(*(.vec)) } > VEC
    .brkvec : { KEEP(*(.brkvec)) } > BRK
    .callt0 : { KEEP(*(.callt0)) } > CALLT
    .text : { *(.text*) } > ROM
    .frodata : { KEEP(*(.frodata*)) } > FAR
}
