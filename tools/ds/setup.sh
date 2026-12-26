#!/bin/sh
# Take the Nintendo DS ROM into orig/ds/dkrds.nds and check it; check that the compiler is there.
#
#   tools/ds/setup.sh [ROM]     default: references/Diddy Kong Racing DS (USA).nds
set -eu
here=$(cd "$(dirname "$0")/../.." && pwd)
src=${1:-"$here/references/Diddy Kong Racing DS (USA).nds"}
want=bc1c8994e2ae67f7e30c28516dc9717eda790df9
[ -f "$src" ] || { echo "setup: missing $src" >&2; exit 1; }
got=$(shasum "$src" | cut -d' ' -f1)
if [ "$got" != "$want" ]; then
    echo "setup: $src is not Diddy Kong Racing DS (USA): SHA1 $got" >&2
    exit 1
fi
mkdir -p "$here/orig/ds"
cp "$src" "$here/orig/ds/dkrds.nds"
echo "setup: orig/ds/dkrds.nds verified"
t=$here/tools/toolchains
if [ ! -x "$t/wibo" ] || [ ! -f "$t/mwccarm/2.0/sp1p5/mwccarm.exe" ] || [ ! -f "$t/mwccarm/1.2/sp4/mwccarm.exe" ]; then
    echo "setup: put the CodeWarrior compiler for Nintendo DS into tools/toolchains/mwccarm (2.0/sp1p5 and 1.2/sp4) and wibo into tools/toolchains/wibo" >&2
    exit 1
fi
python3 "$here/tools/ds/rom.py" map --check
