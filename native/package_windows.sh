#!/bin/sh
# package_windows.sh: the native game for 64-bit Windows (link.sh, Windows host, Direct3D
# renderer) in a folder with all it needs. The game's data is made from your cartridge's
# ROM while it builds and is part of the executable.
#
#   build/native/windows-d3d/Diddy Kong Racing/
#     diddykongracing.exe     the game, its data inside; Windows' own DLLs are all it uses
#     icon.ico              the window's icon; the exe has it too
#     README.txt            the controls, and where the saves are
#
# Saves (the Controller Paks), keys.cfg and display.cfg are in the folder saves beside it.
#
# Usage: native/package_windows.sh [--rom FILE] [--icon FILE] [--no-build]
#   --rom FILE   the ROM to build from (default: $DKR_ROM, else orig/us/dkr.z64, where
#                setup.sh puts it)
#   --icon FILE  the icon, .ico (default: $DKR_ICON, else native/icon/icon.ico)
#   --no-build   package what link.sh built last
#   VERSION=1.0  the version the exe says it is
#   env: RELEASE=1    a release, without the data: the player's ROMs are asked for on the first launch, and it
#                    is made in build/native/release-... (link.sh, ROMDATA=ask)
set -e
cd "$(dirname "$0")/.."
BUILD=1
ICON=${DKR_ICON:-native/icon/icon.ico}
while [ $# -gt 0 ]; do
    case $1 in
        --rom) DKR_ROM=${2:?package_windows: --rom names no file}; export DKR_ROM; shift 2 ;;
        --icon) ICON=${2:?package_windows: --icon names no file}; shift 2 ;;
        --no-build) BUILD=0; shift ;;
        *) echo "package_windows: unknown argument $1" >&2; exit 2 ;;
    esac
done
[ -z "$ICON" ] || [ -f "$ICON" ] || { echo "package_windows: no icon at $ICON" >&2; exit 1; }

RENDER=d3d
OUT=build/native/windows-$RENDER
ROMDATA=embed
if [ -n "$RELEASE" ]; then ROMDATA=ask OUT=build/native/release-${OUT#build/native/}; fi     # (a release: no data in it, link.sh)
DIR="$OUT/Diddy Kong Racing"
if [ $BUILD = 1 ]; then
    DKR_ICO=$(cd "$(dirname "$ICON")" && pwd)/$(basename "$ICON")      # (the exe's)
    export DKR_ICO
    OUT=$OUT HOST=windows RENDER=$RENDER ROMDATA=$ROMDATA GFLAG=-g0 native/link.sh
fi
EXE=$OUT/diddykongracing.exe
[ -f $EXE ] || { echo "package_windows: no build at $EXE" >&2; exit 1; }
# the compiler's own libraries are to be inside it
BAD=$(x86_64-w64-mingw32-objdump -p $EXE | sed -n 's/.*DLL Name: //p' | grep -iE '^(lib|SDL)' || true)
[ -z "$BAD" ] || { echo "package_windows: the exe needs $BAD" >&2; exit 1; }

if [ $ROMDATA = ask ]; then rm -rf "$DIR"; fi
mkdir -p "$DIR"
find "$DIR" -mindepth 1 -maxdepth 1 ! -name saves -exec rm -rf {} +       # (what was played from here stays)
cp $EXE "$DIR/diddykongracing.exe"
# a game built with ROMDATA=file has its data beside it, not inside
if [ $ROMDATA != ask ] && ! x86_64-w64-mingw32-nm $EXE 2>/dev/null | grep -q ' dkr_pack_blob$'; then
    cp $OUT/dkrdata.bin "$DIR/dkrdata.bin"
fi
[ -z "$ICON" ] || cp "$ICON" "$DIR/icon.ico"
FIRST=
[ $ROMDATA != ask ] || FIRST='the folder data beside this file (or, where that cannot be written, in your own folder)'
sh native/tools/package_readme.sh 'the folder saves beside this file' 'F11 or Alt+Enter' \
  'It needs 64-bit Windows and a graphics card with Direct3D 12 or 11.' "$FIRST" | sed 's/$/\r/' > "$DIR/README.txt"
echo "packaged $DIR"
