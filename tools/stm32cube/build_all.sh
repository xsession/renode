#!/bin/sh
# Build every example/application of a board: GCC_ARM=... ./build_all.sh <Cube root> <board> <out dir>
here=$(cd "$(dirname "$0")" && pwd); cube=$1; board=$2; out=$3
cd "$cube/Projects/$board" || exit 1
for ex in $(find Examples Examples_LL Examples_MIX Applications Demonstrations -mindepth 0 -maxdepth 2 -type d 2>/dev/null | sort); do
    [ -d "$ex/SW4STM32" ] || [ -d "$ex/STM32CubeIDE" ] || continue
    if python3 "$here/build_example.py" "$cube" "$board" "$ex" "$out" >"$out/.log.$$" 2>&1; then echo "OK   $ex"; else echo "FAIL $ex"; tail -4 "$out/.log.$$" | sed 's/^/     /'; fi
done
rm -f "$out/.log.$$"
