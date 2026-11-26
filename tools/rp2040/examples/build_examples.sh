#!/bin/sh
# Configures and builds pico-examples for the Raspberry Pi Pico (RP2040) without picotool.
#   PICO_SDK_PATH=.../pico-sdk PICO_EXAMPLES=.../pico-examples PICO_EXAMPLES_BUILD=<out dir> \
#   [PICO_TOOLCHAIN_PATH=<dir with bin/arm-none-eabi-gcc>] build_examples.sh [make target ...]
set -e
: "${PICO_SDK_PATH:?set PICO_SDK_PATH}" "${PICO_EXAMPLES:?set PICO_EXAMPLES}" "${PICO_EXAMPLES_BUILD:?set PICO_EXAMPLES_BUILD}"
mkdir -p "$PICO_EXAMPLES_BUILD"
cd "$PICO_EXAMPLES_BUILD"
# picotool_FOUND=0 keeps the SDK from fetching picotool (not needed for RP2040 ELFs)
cmake -G "Unix Makefiles" "$PICO_EXAMPLES" -DPICO_SDK_PATH="$PICO_SDK_PATH" -DPICO_BOARD=pico -Dpicotool_FOUND=0 \
    ${PICO_TOOLCHAIN_PATH:+-DPICO_TOOLCHAIN_PATH="$PICO_TOOLCHAIN_PATH"} > cmake.log
make -k -j"$(nproc)" "$@" > make.log 2>&1 || true
echo "$(find . -name '*.elf' -not -path './pico-sdk/*' | wc -l) example ELFs in $PICO_EXAMPLES_BUILD"
