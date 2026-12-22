#!/bin/sh
# linuxcc.sh: clang aimed at 64-bit Linux (x86-64), against the Steam Runtime 3 ("sniper",
# Debian 11, glibc 2.31) sysroot of the toolchains' folder (DKR_TOOLCHAINS, else Boss
# Rally's, beside this repository), linking with LLVM's ld.lld. What it builds runs on the
# Steam Deck and on any x86-64 Linux with glibc 2.31 or later. link.sh uses it for
# HOST=linux when it runs on another system.
D=$(cd "$(dirname "$0")/../.." && pwd)
SR=${LINUX_SYSROOT:-${DKR_TOOLCHAINS:-$D/../brally/tools/toolchains}/linux/sysroot}
[ -d "$SR/usr/include" ] || { echo "linuxcc.sh: no sysroot at $SR (set DKR_TOOLCHAINS; its linux/setup.sh makes it)" >&2; exit 1; }
LLD=${LD_LLD:-$(command -v ld.lld || echo /opt/homebrew/opt/lld/bin/ld.lld)}
[ -x "$LLD" ] || { echo "linuxcc.sh: no ld.lld (brew install lld)" >&2; exit 1; }
# (-march=x86-64-v2 and -fno-math-errno as wincc.sh)
exec clang --target=x86_64-linux-gnu --sysroot="$SR" --ld-path="$LLD" -march=x86-64-v2 -fno-math-errno \
  -Wno-unused-command-line-argument "$@"
