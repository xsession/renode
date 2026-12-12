#!/bin/sh
# Build the native AVR runner and check the interpreter against the host with tests/isa_c.c:
# ATmega328P, ATmega2560, ATmega4809, ATtiny85 and ATtiny1614 at -Os and -O2 (avr-gcc from AVR_GCC_BIN), and the
# reduced core (ATtiny40, AVRrc) in three parts at -O1 when XC8_AVR_BIN (MPLAB XC8's avr/bin, the only avr-gcc
# with avrtiny libraries) and ATTINY_DFP (Microchip's ATtiny device pack, unpacked) are set. Needs a host gcc.
set -e
here=$(cd "$(dirname "$0")" && pwd)
core=$here/../../src/Infrastructure/src/Emulator/Cores/tlib/arch/avr
# avr-gcc: AVR_GCC_BIN, or the newest one arduino-cli installed
bin=${AVR_GCC_BIN:-$(ls -d "$(arduino-cli config get directories.data)"/packages/arduino/tools/avr-gcc/*/bin | sort | tail -1)}
out=${TMPDIR:-/tmp}/avr-isa
mkdir -p "$out"
gcc -O2 -I"$core" -o "$out/avr_run" "$here/native/avr_run.c" "$core/avr_core.c"
gcc -O1 -DHOST -o "$out/isa_host" "$here/tests/isa_c.c"
"$out/isa_host" > "$out/expected.txt"
fail=0
check() {   # check <name> <expected file> <device> <console or ""> <elf>
    "$bin/avr-objcopy" -O ihex "$5" "$out/isa.hex"
    if "$out/avr_run" -d "$3" ${4:+-c $4} "$out/isa.hex" > "$out/got.txt" 2> "$out/stats.txt" && cmp -s "$2" "$out/got.txt"; then
        echo "PASS $1 $(cat "$out/stats.txt")"
    else
        echo "FAIL $1"; diff "$2" "$out/got.txt" || true; fail=1
    fi
}
for mcu in atmega328p atmega2560 atmega4809 attiny85 attiny1614; do
    console=""; flags=""
    if [ $mcu = attiny85 ]; then console=0x33; flags="-DCONSOLE=0x33"; fi    # GPIOR2: no UART
    for opt in -Os -O2; do
        "$bin/avr-gcc" -mmcu=$mcu $opt $flags -o "$out/isa.elf" "$here/tests/isa_c.c"
        check "$mcu $opt" "$out/expected.txt" $mcu "$console" "$out/isa.elf"
    done
done
if [ -n "$XC8_AVR_BIN" ] && [ -n "$ATTINY_DFP" ]; then
    for part in 1 2 3; do
        gcc -O1 -DHOST -DISA_PART=$part -o "$out/isa_host_$part" "$here/tests/isa_c.c"
        "$out/isa_host_$part" > "$out/expected_$part.txt"
        "$XC8_AVR_BIN/avr-gcc" -mmcu=attiny40 -B "$ATTINY_DFP/gcc/dev/attiny40" -I "$ATTINY_DFP/include" -O1 \
            -DCONSOLE=0x33 -DISA_PART=$part -o "$out/isa.elf" "$here/tests/isa_c.c" 2> "$out/xc8.txt" \
            || { cat "$out/xc8.txt"; fail=1; continue; }
        check "attiny40 (AVRrc) part $part -O1" "$out/expected_$part.txt" attiny40 0x33 "$out/isa.elf"
    done
else
    echo "skip attiny40 (AVRrc): set XC8_AVR_BIN and ATTINY_DFP"
fi
exit $fail
