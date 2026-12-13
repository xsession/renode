#!/bin/sh
# Build the C2000 CPU tests: firmware (.out) with TI cl2000 and the host reference.
#   C2000_CGT=<ti-cgt-c2000 dir> ./build.sh
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
CGT=${C2000_CGT:?set C2000_CGT to the TI C2000 code generation tools}
OUT=$HERE/out
mkdir -p "$OUT"
VCU=${C2000WARE:-}/libraries/dsp/VCU/c28
for t in cpu_int cpu_float cpu_vcu cpu_tmu; do
  EXTRA=""
  if [ $t = cpu_vcu ]; then
    [ -d "$VCU" ] || { echo "set C2000WARE for the VCU test"; continue; }
    EXTRA="-I$VCU/include/vcu0 $VCU/source/vcu0/crc/vcu0_crc_8.asm $VCU/source/vcu0/crc/vcu0_crc_16.asm $VCU/source/vcu0/crc/vcu0_crc_32.asm"
  fi
  cc -O1 -I"$HERE" -o "$OUT/${t}_host" "$HERE/$t.c" "$HERE/host_main.c" -lm
  "$OUT/${t}_host" "$OUT/${t}_expect.h"
  "$CGT/bin/cl2000" -v28 --float_support=fpu32 --vcu_support=vcu0 --tmu_support=tmu0 --abi=eabi --c99 -O2 -q \
     --obj_directory="$OUT" -I"$CGT/include" -I"$HERE" --define=EXPECT_HEADER="\"${t}_expect.h\"" -I"$OUT" $EXTRA "$HERE/$t.c" "$HERE/fw_main.c" \
     -z -m"$OUT/$t.map" -o "$OUT/$t.out" -i"$CGT/lib" "$HERE/ram.cmd" -lrts2800_fpu32_eabi.lib
done
echo "built in $OUT"
