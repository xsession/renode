#!/bin/sh
# Builds ESP8266_RTOS_SDK v3.4 examples out of tree and writes a 4 MiB flash image per example
# (bootloader at 0x0, partition table at 0x8000, application at 0x10000, other images at their offsets).
#   IDF_PATH=<ESP8266_RTOS_SDK> XTENSA_LX106_BIN=<xtensa-lx106-elf/bin> ESP8266_WORK=<dir> \
#   [PYTHON=<python with the SDK requirements>] build_examples.sh [example ...]
# An example is its path under $IDF_PATH/examples (e.g. get-started/hello_world, peripherals/gpio).
# Each build goes to $ESP8266_WORK/<example>/, the image to $ESP8266_WORK/<example>/flash.bin.
# sdkconfig.defaults/<example name> next to this script, if present, is appended to the example's defaults.
set -e
: "${IDF_PATH:?set IDF_PATH}" "${XTENSA_LX106_BIN:?set XTENSA_LX106_BIN}" "${ESP8266_WORK:?set ESP8266_WORK}"
HERE=$(cd "$(dirname "$0")" && pwd)
# the SDK reads its version with git; a checkout owned by another user would make git refuse
export GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=safe.directory GIT_CONFIG_VALUE_0="*"
export PATH="$XTENSA_LX106_BIN:$PATH"
[ -n "$PYTHON" ] && export PATH="$(dirname "$PYTHON"):$PATH"
if [ $# -eq 0 ]; then
    set -- $(sed -n 's/^\([a-z][^ :|]*\).*/\1/p' "$HERE/examples.txt" | sort -u)
fi
ok=0; fail=0
for ex in "$@"; do
    dst="$ESP8266_WORK/$ex"
    mkdir -p "$dst"
    cp -r "$IDF_PATH/examples/$ex/." "$dst/"
    name=$(basename "$ex")
    if [ -f "$HERE/sdkconfig.defaults/$name" ]; then
        cat "$HERE/sdkconfig.defaults/$name" >> "$dst/sdkconfig.defaults"
    fi
    if (cd "$dst" && rm -f sdkconfig && make defconfig > build.log 2>&1 && make -j"$(nproc)" all >> build.log 2>&1); then
        python3 "$HERE/flash_image.py" "$dst" && ok=$((ok + 1))
    else
        fail=$((fail + 1)); echo "FAIL $ex (see $dst/build.log)"
    fi
done
echo "$ok built, $fail failed"
