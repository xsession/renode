#!/bin/sh
# Build the native AVR runner and check the interpreter against the host with tests/isa_c.c
# (atmega328p, atmega2560 and atmega4809 at -Os and -O2). Needs avr-gcc (AVR_GCC_BIN) and a host gcc.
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
for mcu in atmega328p atmega2560 atmega4809; do
    for opt in -Os -O2; do
        "$bin/avr-gcc" -mmcu=$mcu $opt -o "$out/isa.elf" "$here/tests/isa_c.c"
        "$bin/avr-objcopy" -O ihex "$out/isa.elf" "$out/isa.hex"
        if "$out/avr_run" -d $mcu "$out/isa.hex" > "$out/got.txt" 2> "$out/stats.txt" && cmp -s "$out/expected.txt" "$out/got.txt"; then
            echo "PASS $mcu $opt $(cat "$out/stats.txt")"
        else
            echo "FAIL $mcu $opt"; diff "$out/expected.txt" "$out/got.txt" || true; fail=1
        fi
    done
done
exit $fail
