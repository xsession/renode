#!/bin/sh
# Run an F28069 peripheral test in Renode and print results[0..n-1] (hex).
#   ./run.sh <test> <n> [extra monitor commands run after loading, ';'-separated]
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../../.." && pwd)
t=$1; n=${2:-8}; extra=${3:-}
base=$(awk '$NF == "results" {print $1; exit}' "$HERE/out/$t.map")
done_addr=$(awk '$NF == "done" {print $1; exit}' "$HERE/out/$t.map")
cmds="mach create \"f28069\"; machine LoadPlatformDescription @platforms/cpus/ti/tms320f28069.repl; cpu LoadTIProgram @$HERE/out/$t.out"
[ -n "$extra" ] && cmds="$cmds; $extra"
cmds="$cmds; emulation RunFor \"${RUNFOR:-0.1}\"; sysbus ReadWord $((2 * 0x$done_addr))"
i=0
while [ $i -lt $n ]; do
  cmds="$cmds; sysbus ReadDoubleWord $((2 * 0x$base + 4 * i))"
  i=$((i + 1))
done
cd "$ROOT" && $RENODE_BIN --disable-xwt --console -e "$cmds; quit" 2>&1 | grep -E '^0x|ESTOP|rror|WARN' | tr '\n' ' '
echo
