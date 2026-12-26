#!/bin/sh
# linuxcc.sh: clang aimed at 64-bit Linux, linking with LLVM's ld.lld. link.sh uses it for
# HOST=linux when it runs on another system. DKR_ARCH is the processor:
#   x86_64 (default)  against the Steam Runtime 3 ("sniper", Debian 11, glibc 2.31) sysroot of the
#                     toolchains' folder (DKR_TOOLCHAINS, else Boss Rally's, beside this repository).
#                     What it builds runs on the Steam Deck and on any x86-64 Linux with glibc 2.31 or later.
#   arm64             against Ubuntu 22.04's for ARM (DKR_ARM_SYSROOT, else ~/jammy-sysroot-arm64): 64-bit
#                     ARM Linux with glibc 2.35 or later.
D=$(cd "$(dirname "$0")/../.." && pwd)
case "${DKR_ARCH:-x86_64}" in
  # (-march=x86-64-v2 and -fno-math-errno as wincc.sh)
  x86_64) SR=${LINUX_SYSROOT:-${DKR_TOOLCHAINS:-$D/../brally/tools/toolchains}/linux/sysroot}
          HINT="DKR_TOOLCHAINS; its linux/setup.sh makes it"; set -- --target=x86_64-linux-gnu -march=x86-64-v2 "$@";;
  arm64)  SR=${DKR_ARM_SYSROOT:-$HOME/jammy-sysroot-arm64}
          HINT=DKR_ARM_SYSROOT; set -- --target=aarch64-linux-gnu "$@";;
  *) echo "linuxcc.sh: DKR_ARCH is x86_64 or arm64 (got $DKR_ARCH)" >&2; exit 2;;
esac
[ -d "$SR/usr/include" ] || { echo "linuxcc.sh: no sysroot at $SR (set $HINT)" >&2; exit 1; }
LLD=${LD_LLD:-$(command -v ld.lld || echo /opt/homebrew/opt/lld/bin/ld.lld)}
[ -x "$LLD" ] || { echo "linuxcc.sh: no ld.lld (brew install lld)" >&2; exit 1; }
exec clang --sysroot="$SR" --ld-path="$LLD" -fno-math-errno -Wno-unused-command-line-argument "$@"
