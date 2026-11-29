#!/bin/sh
# Build the RL78 core tests with rl78-elf-gcc and run them on the core (the host harness, ../host.c): each must
# end with the checksum its "expect:" line gives. Tests whose expect line says so are also compared with GDB's RL78
# simulator, PC by PC (busy-wait loops collapsed).
#   RL78_TOOLS=<prefix with bin/rl78-elf-gcc, bin/rl78-elf-run> HOST=<host harness> [OUT=<dir>] ./run_tests.sh
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
T=${RL78_TOOLS:?set RL78_TOOLS}/bin
HOST=${HOST:?set HOST to the built host harness}
OUT=${OUT:-/tmp/rl78-tests}
mkdir -p "$OUT"
fail=0
for src in "$HERE"/t_*.c "$HERE"/a_*.S; do
  name=$(basename "$src" | sed 's/\.[cS]$//')
  expect=$(sed -n 's#^/\* expect: \([0-9]*\).*#\1#p' "$src")
  compare=$(grep -c "compared with GDB" "$src" || true)
  case $src in *.S) opts="-" ;; *) opts="-O0 -O2 -Os" ;; esac
  for opt in $opts; do
    tag=$name$opt
    [ "$opt" = - ] && tag=$name
    elf=$OUT/$tag.elf
    case $src in
      *.S) "$T/rl78-elf-gcc" -mcpu=g13 -nostdlib -T "$HERE/link_asm.ld" "$src" -o "$elf" ;;
      *) "$T/rl78-elf-gcc" $opt -mcpu=g13 -ffreestanding -nostdlib -I"$HERE" -T "$HERE/link.ld" "$HERE/crt0.S" "$src" \
           -lgcc -o "$elf" ;;
    esac
    "$HOST" run "$elf" 20000000 pcs > "$OUT/$tag.mine"
    got=$(tail -1 "$OUT/$tag.mine" | sed -n 's/.*a=\([0-9]*\).*/\1/p')
    sed -i '$d' "$OUT/$tag.mine"
    steps=$(wc -l < "$OUT/$tag.mine")
    result="ok  "
    detail="$steps instructions, checksum $got"
    if [ "$got" != "$expect" ]; then
      result="FAIL"; detail="checksum $got, expected $expect"
    elif [ "$compare" -gt 0 ]; then
      timeout 120 "$T/rl78-elf-run" -M g13 -d "$elf" 2>/dev/null | head -20000000 \
        | sed -n 's/.*[0-9a-f]\{8\} \([0-9a-f]\{6\}\):.*/\1/p' > "$OUT/$tag.sim" || true
      python3 "$HERE/squash.py" "$OUT/$tag.sim" "$OUT/$tag.mine"
      if cmp -s "$OUT/$tag.sim" "$OUT/$tag.mine"; then
        detail="$detail, same path as the simulator"
      else
        result="FAIL"
        detail="PC differs from the simulator at instruction $(cmp "$OUT/$tag.sim" "$OUT/$tag.mine" 2>&1 | sed -n 's/.*line \([0-9]*\).*/\1/p')"
      fi
    fi
    [ "$result" = "FAIL" ] && fail=1
    echo "$result $tag  $detail"
  done
done
exit $fail
