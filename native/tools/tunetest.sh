#!/bin/sh
# tunetest.sh: does every note of every tune sound? It links a build's own objects with tunetest.c in
# place of the game's start, and runs that. HOST=null native/link.sh first.
#   native/tools/tunetest.sh [SECONDS [FIRST [LAST]]]     of each tune, from tune FIRST to LAST
#   env: OUT     the build's folder (default build/native/null-null, or null-metal when that is not there)
#        CC      the compiler that made it (default clang)
set -e
cd "$(dirname "$0")/../.."
if [ -z "$OUT" ]; then
  OUT=build/native/null-null
  [ -f "$OUT/platform.txt" ] || OUT=build/native/null-metal
fi
[ -f "$OUT/platform.txt" ] || { echo "tunetest: no build at $OUT: HOST=null native/link.sh" >&2; exit 2; }
P=native/platform
native/cc.sh -I$P/host -c native/tools/tunetest.c -o "$OUT/tunetest.o"
native/cc.sh -I$P/host -Dmain=dkr_main -c $P/os/main.c -o "$OUT/tunetest_main.o"
OBJS=$(cut -f1 "$OUT/game.txt" "$OUT/platform.txt" | grep -v -e '/audio/seqplayer\.c$' -e '/audio/mixer\.c$' -e '/os/main\.c$' |
  while read -r f; do
    o=$(echo "$f" | sed 's#/#__#g').o
    if [ -f "$OUT/obj/$o" ]; then echo "$OUT/obj/$o"; else echo "$OUT/plat/$o"; fi
  done)
LIBS=-lm
grep -q '\.m$\|\.m	' "$OUT/platform.txt" && LIBS="-framework Foundation -framework Metal -framework QuartzCore"
${CC:-clang} -o "$OUT/tunetest" "$OUT/tunetest.o" "$OUT/tunetest_main.o" $OBJS $LIBS -lpthread
DKR_DATA=${DKR_DATA:-$OUT/dkrdata.bin} exec "$OUT/tunetest" "$@"
