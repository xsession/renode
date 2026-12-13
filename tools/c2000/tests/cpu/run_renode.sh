#!/bin/sh
# Run the CPU tests in Renode and compare with the host reference (after ./build.sh).
#   RENODE_BIN=... ./run_renode.sh [test ...]   (run from anywhere; needs the Renode env)
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../../.." && pwd)
OUT=$HERE/out
for t in ${*:-cpu_int cpu_float cpu_vcu cpu_tmu}; do
  base=$(awk '$NF == "results" {print $1; exit}' "$OUT/$t.map")
  n=$("$OUT/${t}_host" 2>/dev/null | wc -l)
  cmds="\$prog=@$OUT/$t.out; include @$HERE/cpu_renode.resc"
  i=0
  while [ $i -lt $n ]; do
    cmds="$cmds; sysbus ReadDoubleWord $((2 * 0x$base + 4 * i))"
    i=$((i + 1))
  done
  vals=$(cd "$ROOT" && $RENODE_BIN --disable-xwt --console -e "$cmds; quit" 2>/dev/null | grep -oE '^0x[0-9A-F]{8}' | tr '\n' ' ')
  "$OUT/${t}_host" 2>/dev/null | while read idx name want; do
    got=$(echo $vals | cut -d' ' -f$((idx + 1)) | sed 's/0x//')
    [ "$got" = "$want" ] && echo "PASS renode $t.$name" || echo "FAIL renode $t.$name: got $got want $want"
  done
done
