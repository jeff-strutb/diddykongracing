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
# Saves (the Controller Paks), keys.cfg and display.cfg are in ~/.local/share/Diddy Kong Racing
# ($XDG_DATA_HOME).
#
# Usage: native/package_linux.sh [--rom FILE] [--icon FILE] [--no-build]
#   --rom FILE   the ROM to build from (default: $DKR_ROM, else orig/us/dkr.z64, where
#                setup.sh puts it)
#   --icon FILE  the icon, .png (default: $DKR_ICON, else native/icon/icon.png)
#   --no-build   package what link.sh built last
set -e
cd "$(dirname "$0")/.."
BUILD=1
ICON=${DKR_ICON:-native/icon/icon.png}
while [ $# -gt 0 ]; do
    case $1 in
        --rom) DKR_ROM=${2:?package_linux: --rom names no file}; export DKR_ROM; shift 2 ;;
        --icon) ICON=${2:?package_linux: --icon names no file}; shift 2 ;;
        --no-build) BUILD=0; shift ;;
        *) echo "package_linux: unknown argument $1" >&2; exit 2 ;;
    esac
done
[ -z "$ICON" ] || [ -f "$ICON" ] || { echo "package_linux: no icon at $ICON" >&2; exit 1; }

OUT=build/native/linux-vulkan
DIR="$OUT/Diddy Kong Racing"
if [ $BUILD = 1 ]; then
    OUT=$OUT HOST=linux RENDER=vulkan ROMDATA=embed GFLAG=-g0 native/link.sh
fi
[ -f $OUT/diddykongracing ] || { echo "package_linux: no build at $OUT/diddykongracing" >&2; exit 1; }

rm -rf "$DIR"
mkdir -p "$DIR"
cp $OUT/diddykongracing "$DIR/diddykongracing"
chmod 755 "$DIR/diddykongracing"
# a game built with ROMDATA=file has its data beside it, not inside
if ! nm $OUT/diddykongracing 2>/dev/null | grep -q ' dkr_pack_blob$'; then
    cp $OUT/dkrdata.bin "$DIR/dkrdata.bin"
fi
[ -z "$ICON" ] || cp "$ICON" "$DIR/icon.png"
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
sh native/tools/package_readme.sh '~/.local/share/Diddy Kong Racing' 'F11 or Alt+Enter' \
  'It needs a graphics driver with Vulkan (on a Steam Deck and most systems it is there).' > "$DIR/README.txt"
echo "packaged $DIR"
