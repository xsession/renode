#!/bin/sh
# Builds Arduino sketches for the ESP32 platforms with arduino-cli (Arduino-ESP32 core, esp32:esp32:<board>).
#   ESP32_WORK=<output dir> ARDUINO_ENV=<arduino env.sh> LILYGO=<LilyGo-LoRa-Series checkout> \
#       build_examples.sh [list]        (default list: examples.txt next to this script)
# Each spec line names a sketch directory (relative to $LILYGO/examples, or an absolute path, or one under
# tools/esp32/examples/sketches, or lib:LIBRARY/EXAMPLE for an installed library's example; a suffix @VARIANT makes a
# separate build of the same sketch, e.g. with other defines) and its board options:
# "sketch | seconds | checks | fqbn | defines".
# The merged flash image ends up in $ESP32_WORK/<name>/<name>.ino.merged.bin. JOBS builds in parallel.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
LIST=${1:-$HERE/examples.txt}
: "${ESP32_WORK:?set ESP32_WORK}" "${ARDUINO_ENV:?set ARDUINO_ENV}"
. "$ARDUINO_ENV"
JOBS=${JOBS:-3}
mkdir -p "$ESP32_WORK"
build() {
    sketch=$1; fqbn=$2; defines=$3
    src=${sketch%@*}
    case "$src" in
        /*) dir=$src ;;
        sketches/*) dir=$HERE/$src ;;
        lib:*) lib=${src#lib:}
               dir=$(arduino-cli config get directories.user)/libraries/${lib%%/*}/examples/${lib#*/} ;;
        *) dir=$LILYGO/examples/$src ;;
    esac
    name=$(echo "$sketch" | tr '/:@' '___')
    out=$ESP32_WORK/$name
    # LilyGO's board support code predates ESP-IDF 6: map the renamed RTC calibration type
    flags="-Drtc_cal_sel_t=soc_clk_freq_calculation_src_t"
    for d in $defines; do flags="$flags -D$d"; done
    if arduino-cli compile -b "$fqbn" --build-path "$out" ${LILYGO:+--libraries "$LILYGO/lib"} \
        --build-property "compiler.cpp.extra_flags=$flags" --build-property "compiler.c.extra_flags=$flags" \
        "$dir" > "$out.log" 2>&1; then
        # name the image after the sketch directory
        img=$(ls "$out"/*.ino.merged.bin 2>/dev/null | head -1)
        [ -n "$img" ] && [ "$img" != "$out/$name.ino.merged.bin" ] && cp "$img" "$out/$name.ino.merged.bin"
        elf=$(ls "$out"/*.ino.elf | head -1)
        [ "$elf" != "$out/$name.ino.elf" ] && cp "$elf" "$out/$name.ino.elf"
        echo "ok   $sketch"
    else
        echo "FAIL $sketch (see $out.log)"
    fi
}
grep -v '^\s*#' "$LIST" | grep -v '^\s*$' | while IFS='|' read -r sketch seconds checks fqbn defines; do
    sketch=$(echo $sketch); fqbn=$(echo ${fqbn:-esp32:esp32:t-beam}); defines=$(echo $defines)
    mkdir -p "$ESP32_WORK/$(echo "$sketch" | tr '/:@' '___')"
    echo "$sketch|$fqbn|$defines"
done | sort -u | {
    n=0
    while IFS='|' read -r sketch fqbn defines; do
        build "$sketch" "$fqbn" "$defines" &
        n=$((n + 1))
        [ $((n % JOBS)) -eq 0 ] && wait
    done
    wait
}
