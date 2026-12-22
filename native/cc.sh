#!/bin/sh
# cc.sh: the compiler as the game's own C is built (src, convert) and the platform with
# it: what is passed goes after the flags. CC chooses the compiler (tools/wincc.sh,
# tools/linuxcc.sh).
# A call without a prototype, a pointer kept in a number, a pointer to the wrong kind of
# thing and a number printed as another size are errors: a 64-bit machine does not
# forgive them.
# -mno-ms-bitfields: Windows lays bit-fields out as the other systems do; they share the pack.
# The game's folders are for its own "..." includes alone: a system's <...> never finds a header there.
P=$(cd "$(dirname "$0")" && pwd)
exec ${CC:-clang} -std=gnu17 -O2 ${GFLAG:--g} -fwrapv -ffp-contract=off -fno-strict-aliasing -funsigned-char -mno-ms-bitfields \
  -fno-common -Wall -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-function -Wno-missing-braces \
  -Wno-unknown-warning-option -Wno-parentheses -Wno-pointer-sign \
  -Werror=implicit-function-declaration -Werror=implicit-int -Werror=int-conversion \
  -Werror=incompatible-pointer-types -Werror=incompatible-function-pointer-types \
  -Werror=pointer-to-int-cast -Werror=int-to-pointer-cast -Werror=strict-prototypes \
  -Werror=return-type -Werror=uninitialized -Werror=array-bounds -Werror=format \
  -iquote "$P/include" -iquote "$P/convert" -iquote "$P/platform/include" -iquote "$P/platform/os" "$@"
