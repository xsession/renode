#!/bin/sh
# Build the Renode test firmware (tests/renode, tests/periph) with XC16 and convert it
# to sysbus LoadBinary images in <dir>/out. XC16_BIN: the XC16 bin directory.
set -e
XC16_BIN=${XC16_BIN:-/opt/microchip/xc16/v2.10/bin}
HERE=$(cd "$(dirname "$0")" && pwd)
GLD="$XC16_BIN/../support/dsPIC30F/gld/p30F5011.gld"
for src in "$HERE"/renode/*.c "$HERE"/periph/*.c "$HERE"/dspic33f/*.c; do
    dir=$(dirname "$src"); name=$(basename "$src" .c)
    "$XC16_BIN/xc16-gcc" -mcpu=30F5011 -O1 -o "$dir/$name.elf" "$src" "-Wl,--script=$GLD"
    "$XC16_BIN/xc16-bin2hex" "$dir/$name.elf"
    python3 "$HERE/../hex2prog.py" "$dir/$name.hex" "$dir/out" > /dev/null
done
