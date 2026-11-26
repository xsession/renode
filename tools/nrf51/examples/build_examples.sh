#!/bin/sh
# Builds the nRF5 SDK 12.3 peripheral examples for the nRF51-DK (PCA10028) with a current arm-none-eabi GCC.
#   NRF5_SDK=<nRF5_SDK_12.3.0 dir> GNU_INSTALL_ROOT=<dir with bin/arm-none-eabi-gcc> build_examples.sh [example ...]
# Two adjustments for GCC 13 / newlib 4: -Wno-error=array-bounds (a new warning in nrf_drv_gpiote.c under -Werror),
# and a libnosys of weak stubs (nosys/nosys.c) found before the toolchain's, so the SDK's retarget _write/_read win.
# Also writes $TMPDIR/nrf51-nosys/sdcard.img, the SD card examples.txt gives the fatfs example.
set -e
: "${NRF5_SDK:?set NRF5_SDK}" "${GNU_INSTALL_ROOT:?set GNU_INSTALL_ROOT}"
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${TMPDIR:-/tmp}/nrf51-nosys
mkdir -p "$OUT"
"$GNU_INSTALL_ROOT/bin/arm-none-eabi-gcc" -mcpu=cortex-m0 -mthumb -O2 -c "$HERE/nosys/nosys.c" -o "$OUT/nosys.o"
rm -f "$OUT/libnosys.a"
"$GNU_INSTALL_ROOT/bin/arm-none-eabi-ar" rcs "$OUT/libnosys.a" "$OUT/nosys.o"
export CFLAGS="-Wno-error=array-bounds" LDFLAGS="-L$OUT"
# a FAT-formatted 32 MiB SD card image for the fatfs example (needs mkfs.fat)
if command -v mkfs.fat > /dev/null 2>&1 || [ -x /usr/sbin/mkfs.fat ]; then
    rm -f "$OUT/sdcard.img"
    dd if=/dev/zero of="$OUT/sdcard.img" bs=1M count=32 2> /dev/null
    PATH="$PATH:/usr/sbin" mkfs.fat -n NRF51 "$OUT/sdcard.img" > /dev/null
fi
cd "$NRF5_SDK/examples/peripheral"
ok=0; fail=0
for mk in $(find . -path "*pca10028*armgcc*" -name Makefile | sort); do
    d=$(dirname "$mk")
    if [ $# -gt 0 ] && ! echo "$@" | grep -qw "$(echo "$d" | cut -d/ -f2)"; then continue; fi
    if (cd "$d" && make --no-print-directory -j"$(nproc)" GNU_INSTALL_ROOT="$GNU_INSTALL_ROOT" > build.log 2>&1); then
        ok=$((ok + 1))
    else
        fail=$((fail + 1)); echo "FAIL $d (see $d/build.log)"
    fi
done
echo "$ok built, $fail failed"
