#!/bin/sh
# Builds the behavioural ESP32 boot ROM (esp32_bootrom.elf) with the Xtensa ESP32 GCC (ESP-IDF / Arduino-ESP32
# toolchain, esp-x32). Usage: XTENSA_ESP32_BIN=/path/to/esp-x32/bin ./build.sh
set -e
cd "$(dirname "$0")"
BIN=${XTENSA_ESP32_BIN:+$XTENSA_ESP32_BIN/}
CC=${BIN}xtensa-esp32-elf-gcc
LIBGCC=$($CC -print-libgcc-file-name)
CFLAGS="-std=gnu17 -Os -mlongcalls -mtext-section-literals -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -fno-stack-protector -Wall -Wno-builtin-declaration-mismatch"
# objects are built here under fixed names, so no temporary path ends up in the ELF's symbol table
$CC $CFLAGS -c rom.c -o rom.o
$CC $CFLAGS -c rom_start.S -o rom_start.o
$CC $CFLAGS -c rom_data.S -o rom_data.o
python3 gen.py ${BIN}xtensa-esp32-elf-nm rom.o "$LIBGCC" rom_start.o
$CC $CFLAGS -c rom_table.S -o rom_table.o
$CC $CFLAGS -nostdlib -Wl,-T,rom.ld -Wl,--gc-sections -Wl,-Map,rom.map -o esp32_bootrom.elf \
    rom_start.o rom_table.o rom_data.o rom.o "$LIBGCC"
rm -f rom_start.o rom_table.o rom_data.o rom.o
${BIN}xtensa-esp32-elf-size esp32_bootrom.elf
