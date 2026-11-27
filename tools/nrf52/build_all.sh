#!/bin/sh
# Build every nrfx sample; print "<sample>: ok" or the first errors.
HERE=$(cd "$(dirname "$0")" && pwd)
cd "$NRFX/samples/src"
for d in $(find . -name main.c | sed 's|^\./||; s|/main.c||' | sort); do
    r=$(sh "$HERE/build_sample.sh" "$d" 2>&1 >/dev/null | grep -E "error" | head -2)
    echo "$d: ${r:-ok}"
done
