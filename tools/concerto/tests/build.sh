#!/bin/sh
# Build the F28M35x tests: GCC_ARM (bin/arm-none-eabi-gcc), C2000_CGT (TI cl2000). Output in $1 (default ./out).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:-$HERE/out}
mkdir -p "$OUT"
for t in ipc periph adc can; do
    "$GCC_ARM/bin/arm-none-eabi-gcc" -mcpu=cortex-m3 -mthumb -O1 -g -nostdlib -ffreestanding -T "$HERE/m3.ld" \
        -o "$OUT/m3_$t.elf" "$HERE/m3_$t.c"
    [ -f "$HERE/c28_$t.c" ] || continue
    "$C2000_CGT/bin/cl2000" -v28 --float_support=fpu32 --abi=eabi -O1 -q -I"$C2000_CGT/include" --obj_directory="$OUT" \
        "$HERE/c28_$t.c" "$HERE/c28_codestart.asm" -z --retain="*(codestart)" -i"$C2000_CGT/lib" --output_file="$OUT/c28_$t.out" \
        --map_file="$OUT/c28_$t.map" "$HERE/c28.cmd" -lrts2800_fpu32_eabi.lib
done
