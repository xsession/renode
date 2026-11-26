#!/bin/sh
# Builds rp2040_bootrom.elf (needs arm-none-eabi-gcc with newlib, e.g. GCC_ARM=.../bin's parent)
set -e
cd "$(dirname "$0")"
CC=${GCC_ARM:+$GCC_ARM/bin/}arm-none-eabi-gcc
$CC -mcpu=cortex-m0plus -mthumb -Os -ffunction-sections -fdata-sections -fno-math-errno -fno-builtin -fno-tree-loop-distribute-patterns -nostartfiles -nostdlib \
    -Wall -T rom.ld -Wl,--gc-sections -o rp2040_bootrom.elf rom_start.S rom.c -lm -lgcc
${GCC_ARM:+$GCC_ARM/bin/}arm-none-eabi-size rp2040_bootrom.elf
