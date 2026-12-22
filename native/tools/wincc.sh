#!/bin/sh
# wincc.sh: clang aimed at 64-bit Windows, with mingw-w64's headers and libraries
# (Homebrew's mingw-w64, or any x86_64-w64-mingw32-gcc on PATH). link.sh uses it for
# HOST=windows.
SR=$(x86_64-w64-mingw32-gcc -print-sysroot 2>/dev/null)/x86_64-w64-mingw32
[ -d "$SR/include" ] || { echo "wincc.sh: no x86_64-w64-mingw32 toolchain found" >&2; exit 1; }
# -march=x86-64-v2 (SSE4.2, any x64 PC since 2009) and -fno-math-errno let floorf, lrint
# and sqrtf compile to one instruction each, as they do on arm64; the results are the
# same either way.
exec clang --target=x86_64-w64-mingw32 --sysroot="$SR" -isystem "$SR/include" -march=x86-64-v2 -fno-math-errno "$@"
