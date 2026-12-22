#!/bin/sh
# build.sh: the game's own C, src and convert, compiled for one build, and before it the
# game's data (tools/globals.py). link.sh runs it; by itself it says whether all of the
# game compiles and its declarations agree.
#   env: OUT     the build's folder, under build/ (default build/native/null-null)
#        CC      the compiler (default clang; tools/wincc.sh, tools/linuxcc.sh)
#        JOBS    files compiled at a time (default one for each processor)
#        GFLAG   -g (default) or -g0
#        PYTHON  a Python that has libclang (default: Boss Rally's, beside this repository)
# Only what changed is compiled again.
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/native/null-null}
case "$OUT" in build/*) ;; *) echo "build: OUT must be under build/ (got $OUT)" >&2; exit 2;; esac
CC=${CC:-clang}
export OUT CC
S=native
PY=${PYTHON:-}
if [ -z "$PY" ]; then
  for PY in ../brally/.venv/bin/python .venv/bin/python python3; do
    "$PY" -c 'import clang.cindex' 2>/dev/null && break
  done
fi
mkdir -p "$OUT/gen" "$OUT/obj"
DKR_TARGET=${DKR_TARGET:-$("$CC" -dumpmachine)}
export DKR_TARGET
"$PY" $S/tools/globals.py --strict "$OUT" || {
  echo "build: the game's declarations do not agree: $OUT/globals.txt" >&2; exit 1; }
{ find $S/src $S/convert -name '*.c' | sort | xargs python3 $S/tools/outside.py
  printf '%s\t%s\n' "$OUT/gen/dkr_syms.c" "-Wno-builtin-requires-header"
  echo "$OUT/gen/objects.S"
} > "$OUT/game.txt"
python3 $S/tools/compile.py "$OUT/obj" < "$OUT/game.txt"
