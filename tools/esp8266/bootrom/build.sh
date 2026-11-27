#!/bin/sh
# Builds the behavioural ESP8266 boot ROM (rom.elf) with the xtensa-lx106-elf GCC (ESP8266 toolchain).
# Usage: XTENSA_LX106_BIN=/path/to/xtensa-lx106-elf/bin ./build.sh
set -e
cd "$(dirname "$0")"
BIN=${XTENSA_LX106_BIN:+$XTENSA_LX106_BIN/}
CC=${BIN}xtensa-lx106-elf-gcc
# every ROM entry point gets its own output section at its real address
{
    echo 'MEMORY { rom (rwx) : ORIGIN = 0x40000000, LENGTH = 0x10000 }'
    echo 'ENTRY(rom_software_reboot_entry)'
    echo 'SECTIONS {'
    echo '  .vectors 0x40000000 : { KEEP(*(.rom_vectors)) }'
    echo '  .text 0x40007400 : { *(.literal .text .literal.* .text.*) } > rom'
    for a in $(sed -n 's/^ *ROMFN \(0x[0-9a-f]*\),.*/\1/p' rom_table.S); do
        echo "  .rom_$a $a : { KEEP(*(.rom_$a)) }"
    done
    echo '  .rodata 0x4000e300 : { *(.rodata .rodata.*) } > rom'
    echo '  .data : { *(.data .data.* .sdata .sdata.*) } > rom'
    echo '  .bss : { *(.bss .bss.* .sbss .sbss.* COMMON) } > rom'
    echo '  /DISCARD/ : { *(.comment .xt.* .xtensa.info) }'
    echo '}'
} > rom.ld
CFLAGS="-Os -mlongcalls -mtext-section-literals -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -Wall"
# objects are built here under fixed names, so no temporary path ends up in the ELF's symbol table
for s in rom_start.S rom_table.S rom.c; do
    $CC $CFLAGS -c "$s" -o "${s%.*}.o"
done
$CC $CFLAGS -nostdlib -Wl,-T,rom.ld -Wl,--gc-sections -Wl,-Map,rom.map -o esp8266_bootrom.elf \
    rom_start.o rom_table.o rom.o -lgcc
rm -f rom_start.o rom_table.o rom.o
${BIN}xtensa-lx106-elf-size esp8266_bootrom.elf
