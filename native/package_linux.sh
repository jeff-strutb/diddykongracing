#!/bin/sh
# package_linux.sh: the native game for 64-bit Linux and the Steam Deck (link.sh, Linux
# host, Vulkan renderer) in a folder with all it needs. The game's data is made from your
# cartridge's ROM while it builds and is part of the executable.
#
#   build/native/linux-vulkan/Diddy Kong Racing/
#     diddykongracing             the game, its data and SDL 3 inside
#     diddykongracing.desktop   a desktop entry; install.sh puts it in the menu
#     install.sh                writes the entry for where the folder is
#     icon.png                  the icon
#     README.txt                the controls, and where the saves are
#
# Saves (the Controller Paks), keys.cfg and display.cfg are in the folder saves beside it.
#
# Usage: native/package_linux.sh [--arch x86_64|arm64] [--rom FILE] [--icon FILE] [--no-build]
#   --arch       the processor (default: x86_64, or this machine's when it is Linux); arm64 is made in
#                build/native/linux-arm64-vulkan/
#   --rom FILE   the ROM to build from (default: $DKR_ROM, else orig/us/dkr.z64, where
#                setup.sh puts it)
#   --icon FILE  the icon, .png (default: $DKR_ICON, else native/icon/icon.png)
#   --no-build   package what link.sh built last
#   env: RELEASE=1    a release, without the data: the player's ROMs are asked for on the first launch, and it
#                    is made in build/native/release-... (link.sh, ROMDATA=ask)
set -e
cd "$(dirname "$0")/.."
BUILD=1
ARCH=x86_64
if [ "$(uname -s)" = Linux ]; then case $(uname -m) in aarch64|arm64) ARCH=arm64;; esac; fi
ICON=${DKR_ICON:-native/icon/icon.png}
while [ $# -gt 0 ]; do
    case $1 in
        --arch) ARCH=${2:?package_linux: --arch names no processor}; shift 2 ;;
        --rom) DKR_ROM=${2:?package_linux: --rom names no file}; export DKR_ROM; shift 2 ;;
        --icon) ICON=${2:?package_linux: --icon names no file}; shift 2 ;;
        --no-build) BUILD=0; shift ;;
        *) echo "package_linux: unknown argument $1" >&2; exit 2 ;;
    esac
done
[ -z "$ICON" ] || [ -f "$ICON" ] || { echo "package_linux: no icon at $ICON" >&2; exit 1; }

case $ARCH in
    x86_64) OUT=build/native/linux-vulkan ;;
    arm64) OUT=build/native/linux-arm64-vulkan ;;
    *) echo "package_linux: --arch is x86_64 or arm64 (got $ARCH)" >&2; exit 2 ;;
esac
ROMDATA=embed
if [ -n "$RELEASE" ]; then ROMDATA=ask OUT=build/native/release-${OUT#build/native/}; fi     # (a release: no data in it, link.sh)
DIR="$OUT/Diddy Kong Racing"
if [ $BUILD = 1 ]; then
    DKR_ARCH=$ARCH OUT=$OUT HOST=linux RENDER=vulkan ROMDATA=$ROMDATA GFLAG=-g0 native/link.sh
fi
[ -f $OUT/diddykongracing ] || { echo "package_linux: no build at $OUT/diddykongracing" >&2; exit 1; }

if [ $ROMDATA = ask ]; then rm -rf "$DIR"; fi
mkdir -p "$DIR"
find "$DIR" -mindepth 1 -maxdepth 1 ! -name saves -exec rm -rf {} +       # (what was played from here stays)
cp $OUT/diddykongracing "$DIR/diddykongracing"
chmod 755 "$DIR/diddykongracing"
# a game built with ROMDATA=file has its data beside it, not inside
if [ $ROMDATA != ask ] && ! nm $OUT/diddykongracing 2>/dev/null | grep -q ' dkr_pack_blob$'; then
    cp $OUT/dkrdata.bin "$DIR/dkrdata.bin"
fi
[ -z "$ICON" ] || cp "$ICON" "$DIR/icon.png"
if [ $ROMDATA != ask ]; then           # (a release puts itself in the menu: host/linux/setup_linux.c)
cat > "$DIR/diddykongracing.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=Diddy Kong Racing
Exec=diddykongracing
Icon=applications-games
Categories=Game;ArcadeGame;
StartupWMClass=diddykongracing
Terminal=false
EOF
cat > "$DIR/install.sh" <<'EOF'
#!/bin/sh
# Puts Diddy Kong Racing in the desktop's menu, run from where this folder is now.
set -e
D=$(cd "$(dirname "$0")" && pwd)
A=${XDG_DATA_HOME:-$HOME/.local/share}/applications
mkdir -p "$A"
I=applications-games
[ ! -f "$D/icon.png" ] || I=$D/icon.png
while IFS= read -r line; do
    case $line in
        Exec=*) printf 'Exec="%s"\n' "$D/diddykongracing" ;;
        Icon=*) printf 'Icon=%s\n' "$I" ;;
        *) printf '%s\n' "$line" ;;
    esac
done < "$D/diddykongracing.desktop" > "$A/diddykongracing.desktop"
echo "installed $A/diddykongracing.desktop"
EOF
chmod 755 "$DIR/install.sh"
fi
FIRST=
[ $ROMDATA != ask ] || FIRST='the folder data beside this file (or, where that cannot be written, in your own folder)'
sh native/tools/package_readme.sh 'the folder saves beside this file' 'F11 or Alt+Enter' \
  'It needs a graphics driver with Vulkan (on a Steam Deck and most systems it is there).' "$FIRST" > "$DIR/README.txt"
echo "packaged $DIR"
