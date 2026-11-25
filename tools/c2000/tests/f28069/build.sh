#!/bin/sh
# Build the F28069 peripheral tests with TI cl2000 and the C2000Ware device headers.
#   C2000_CGT=<cgt> C2000WARE=<C2000Ware> ./build.sh
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
CGT=${C2000_CGT:?set C2000_CGT}
W=${C2000WARE:?set C2000WARE}/device_support/f2806x
OUT=$HERE/out
mkdir -p "$OUT"
# EABI zero-fills uninitialized sections at start-up: the register "variables" of the device
# headers must be NOINIT, or c_int00 writes 0 to every peripheral register (WDCR -> reset).
sed -E 's/(> *[A-Z0-9_]+, *PAGE *= *1)/\1, type=NOINIT/' "$W/headers/cmd/F2806x_Headers_nonBIOS.cmd" > "$OUT/F2806x_Headers_eabi.cmd"
for t in ${*:-$(cd "$HERE" && ls *_test.c | sed 's/\.c$//')}; do
  extra=""
  lextra=""
  cmd="$HERE/ram.cmd"
  if [ "$t" = boot_test ]; then
    cmd="$HERE/flash.cmd"
    extra="$HERE/codestart.asm"
    lextra="--retain=*(codestart)"
  fi
  if [ "$t" = cla_test ]; then
    # CLA C is compiled on its own, then linked with the C28x objects
    "$CGT/bin/cl2000" -v28 --float_support=fpu32 --cla_support=cla0 --cla_signed_compare_workaround=on --abi=eabi -O1 -q -c \
       --obj_directory="$OUT" -I"$CGT/include" -I"$HERE" "$HERE/cla_tasks.cla"
    extra="$OUT/cla_tasks.obj $HERE/cla_pipe.asm"
  fi
  "$CGT/bin/cl2000" -v28 --float_support=fpu32 --vcu_support=vcu0 --cla_support=cla0 --abi=eabi --c99 -O1 -q \
     --obj_directory="$OUT" -I"$CGT/include" -I"$W/headers/include" -I"$HERE" \
     "$HERE/$t.c" "$HERE/common.c" "$W/headers/source/F2806x_GlobalVariableDefs.c" $extra \
     -z $lextra -m"$OUT/$t.map" -o "$OUT/$t.out" -i"$CGT/lib" "$cmd" "$OUT/F2806x_Headers_eabi.cmd" \
     -lrts2800_fpu32_eabi.lib
done
echo "built in $OUT"
