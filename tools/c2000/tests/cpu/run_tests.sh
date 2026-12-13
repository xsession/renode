#!/bin/sh
# Run the CPU tests natively (c28run) and compare with the host reference.
#   ./run_tests.sh [test ...]      (after ./build.sh)
HERE=$(cd "$(dirname "$0")" && pwd)
CORE=$HERE/../../../../src/Infrastructure/src/Emulator/Cores/tlib/arch/c2000
OUT=$HERE/out
cc -O2 -I"$CORE" -o "$OUT/c28run" "$HERE/../../run/c28run.c" "$CORE/c28x_decode.c" "$CORE/c28x_core.c" \
   "$CORE/c28x_fpu.c" "$CORE/c28x_vcu.c" -lm || exit 1
fail=0
for t in ${*:-cpu_int cpu_float cpu_vcu cpu_tmu}; do
  n=$("$OUT/${t}_host" 2>/dev/null | wc -l)
  got=$("$OUT/c28run" -d results:$((n * 2)) "$OUT/$t.out" | tail -1 | cut -d: -f2)
  i=0
  "$OUT/${t}_host" 2>/dev/null | while read idx name want; do
    lo=$(echo $got | cut -d' ' -f$((idx * 2 + 1)))
    hi=$(echo $got | cut -d' ' -f$((idx * 2 + 2)))
    if [ "$hi$lo" = "$want" ]; then echo "PASS $t.$name"; else echo "FAIL $t.$name: got $hi$lo want $want"; fi
  done
done | tee "$OUT/results.txt"
! grep -q FAIL "$OUT/results.txt"
