#!/bin/sh
# check.sh: whether source files compile, and nothing else (no object is written).
#   native/tools/check.sh FILE.c ...    those files; with none, every file of src and convert
# The flags are cc.sh's, and for platform/ link.sh's too, so what passes here compiles in the build. Files are checked
# several at a time (JOBS, default 6).
cd "$(dirname "$0")/.." || exit 2
if [ "$1" = -one ]; then
  X=
  case "$2" in platform/*) X="-Iplatform/host -Iplatform/render -Iplatform/gfx -Iplatform/audio -Wno-error=format";; esac
  case "$2" in *.m) X="$X -fobjc-arc";; esac
  case "$2" in platform/host/macos/*) X=${X% -fobjc-arc};; esac
  out=$(./cc.sh -fsyntax-only -ferror-limit=${ERRS:-20} $X "$2" 2>&1) || out="$out
FAIL $2"
  [ -n "$out" ] && printf '%s\n' "$out"
  exit 0
fi
if [ $# -eq 0 ]; then set -- $(find src convert -name '*.c' | sort); fi
n=$#
log=$(mktemp) || exit 2
for f in "$@"; do f=${f#"$PWD/"}; echo "${f#native/}"; done | xargs -P "${JOBS:-6}" -n 1 tools/check.sh -one > "$log"
cat "$log"
bad=$(grep -c '^FAIL ' "$log")
rm -f "$log"
echo "check: $n files, $bad that do not compile"
[ "$bad" -eq 0 ]
