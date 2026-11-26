#!/bin/sh
# Build the Renode test firmware (tests/renode, tests/periph, tests/dspic33f, tests/dspic33e) with XC16 and convert it
# to sysbus LoadBinary images in <dir>/out. XC16_BIN: the XC16 bin directory.
set -e
XC16_BIN=${XC16_BIN:-/opt/microchip/xc16/v2.10/bin}
HERE=$(cd "$(dirname "$0")" && pwd)
GLD="$XC16_BIN/../support/dsPIC30F/gld/p30F5011.gld"
for src in "$HERE"/renode/*.c "$HERE"/periph/*.c "$HERE"/dspic33f/*.c "$HERE"/dspic33e/*.c; do
    dir=$(dirname "$src"); name=$(basename "$src" .c)
    # the dsPIC33F tests are built for their part (periph804: MC804, the others: MC802)
    case "$dir" in
        */dspic33f) dev=33FJ128MC802; [ "$name" = periph804 ] && dev=33FJ128MC804
                    cpu=$dev; gld="$XC16_BIN/../support/dsPIC33F/gld/p$dev.gld" ;;
        */dspic33e) dev=33EP512GP806; [ "$name" = periph604 ] && dev=33EP128GM604
                    cpu=$dev; gld="$XC16_BIN/../support/dsPIC33E/gld/p$dev.gld" ;;
        *) cpu=30F5011; gld=$GLD ;;
    esac
    "$XC16_BIN/xc16-gcc" -mcpu=$cpu -O1 -o "$dir/$name.elf" "$src" "-Wl,--script=$gld"
    "$XC16_BIN/xc16-bin2hex" "$dir/$name.elf"
    python3 "$HERE/../hex2prog.py" "$dir/$name.hex" "$dir/out" > /dev/null
done
