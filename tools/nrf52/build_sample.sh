#!/bin/sh
# Build one nrfx sample bare-metal (no Zephyr) for the nRF52840 and print the ELF path.
#   GCC_ARM=<gcc with newlib> NRFX=<nrfx root> CMSIS=<CMSIS/Core/Include> ./build_sample.sh <sample> [out dir]
# e.g. ./build_sample.sh nrfx_saadc/simple_blocking. The nrfx drivers are compiled once into libnrfx.a.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
: "${NRFX:?set NRFX to the nrfx root}"
: "${CMSIS:?set CMSIS to the CMSIS Core Include directory}"
CC=${GCC_ARM:+$GCC_ARM/bin/}arm-none-eabi-gcc
AR=${GCC_ARM:+$GCC_ARM/bin/}arm-none-eabi-ar
sample=$1
base=${2:-${TMPDIR:-/tmp}/nrf52_samples}
out=$base/$(echo "$sample" | tr / _)
mkdir -p "$out" "$base/lib"
FLAGS="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -O1 -g -std=gnu11 \
    -DNRF52840_XXAA -DNRF52_SERIES -DNRFX_PRS_ENABLED=0 -ffunction-sections -fdata-sections -Wno-unused \
    -I$HERE/glue -I$NRFX -I$NRFX/mdk -I$NRFX/hal -I$NRFX/haly -I$NRFX/drivers -I$NRFX/drivers/include \
    -I$NRFX/helpers -I$NRFX/soc -I$NRFX/templates -I$NRFX/samples/common -I$CMSIS"
lib=$base/lib/libnrfx.a
if [ ! -f "$lib" ] || [ "$HERE/glue/nrfx_config.h" -nt "$lib" ] || [ "$HERE/glue/nrfx_glue.h" -nt "$lib" ]; then
    rm -f "$base"/lib/*.o "$lib"
    for f in "$NRFX"/drivers/src/nrfx_*.c "$NRFX"/helpers/nrfx_flag32_allocator.c "$NRFX"/helpers/nrfx_gppi_ppi.c \
             "$NRFX"/mdk/system_nrf52840.c; do
        $CC $FLAGS -c "$f" -o "$base/lib/$(basename "$f" .c).o"
    done
    $AR rcs "$lib" "$base"/lib/*.o
fi
src=$NRFX/samples/src/$sample
parent=$(dirname "$src")
extra=""; inc=""
if [ -d "$parent/common" ]; then extra=$(ls "$parent"/common/*.c 2>/dev/null || true); inc="-I$parent/common"; fi
# the UARTE samples use UARTE1 themselves: their log goes to UARTE0
logdef=""
case "$sample" in nrfx_uarte*) logdef="-DLOG_UARTE=NRF_UARTE0" ;; esac
$CC $FLAGS $inc $logdef "$src"/*.c $extra "$HERE"/glue/startup_nrf52840.c "$HERE"/glue/sample_support.c \
    -T"$HERE/glue/nrf52840.ld" -nostartfiles -Wl,--gc-sections "$lib" \
    --specs=nano.specs -lc -lm -lgcc -o "$out/sample.elf"
[ -f "$out/sample.elf" ] && echo "$out/sample.elf"
