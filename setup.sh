#!/bin/sh
# Take the ROM out of its archive into orig/us/dkr.z64 and check it; check that the compiler is there.
#
#   ./setup.sh [ARCHIVE_OR_ROM]     default: references/Diddy Kong Racing (USA) (En,Fr).zip
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src=${1:-"$here/references/Diddy Kong Racing (USA) (En,Fr).zip"}
want=0cb115d8716dbbc2922fda38e533b9fe63bb9670
out=$here/orig/us/dkr.z64
[ -f "$src" ] || { echo "setup: missing $src" >&2; exit 1; }
mkdir -p "$here/orig/us"
case $src in
*.zip) unzip -p "$src" '*.z64' > "$out.new" ;;
*) cp "$src" "$out.new" ;;
esac
got=$(shasum "$out.new" | cut -d' ' -f1)
if [ "$got" != "$want" ]; then
    rm -f "$out.new"
    echo "setup: $src is not Diddy Kong Racing (USA) (En,Fr): SHA1 $got" >&2
    exit 1
fi
mv "$out.new" "$out"
echo "setup: $out verified"
if [ ! -x "$here/tools/toolchains/ido53/cc" ]; then
    echo "setup: put IDO 5.3 (cc, cfe, uopt, ugen, as0, as1 for this machine) into tools/toolchains/ido53" >&2
    exit 1
fi
python3 "$here/tools/denominator.py" --check
