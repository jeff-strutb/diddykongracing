#!/bin/sh
# package_app.sh: build "Diddy Kong Racing.app": the native game (link.sh, macOS host, Metal
# renderer). The game's data is made from your cartridge's ROM while it builds and is part
# of the executable, so the app needs no ROM: it can be copied and run on its own.
#
#   build/native/macos-metal/Diddy Kong Racing.app
#     Contents/MacOS/diddykongracing        the game, its data inside
#     Contents/Resources/icon.icns        the icon
#
# Saves (the Controller Paks), keys.cfg and display.cfg are in ~/Library/Application Support/Diddy Kong Racing.
#
# Usage: native/package_app.sh [--rom FILE] [--icon FILE] [--no-build]
#   --rom FILE   the ROM to build from (default: $DKR_ROM, else orig/us/dkr.z64)
#   --icon FILE  the app's icon, .icns or .png (default: $DKR_ICON, else native/icon/icon.icns)
#   --no-build   package what link.sh built last
#   VERSION=1.0  the version the app says it is
#   env: RELEASE=1    a release, without the data: the player's ROMs are asked for on the first launch, and it
#                    is made in build/native/release-... (link.sh, ROMDATA=ask)
set -e
cd "$(dirname "$0")/.."
BUILD=1
ICON=${DKR_ICON:-native/icon/icon.icns}
while [ $# -gt 0 ]; do
    case $1 in
        --rom) DKR_ROM=${2:?package_app: --rom names no file}; export DKR_ROM; shift 2 ;;
        --icon) ICON=${2:?package_app: --icon names no file}; shift 2 ;;
        --no-build) BUILD=0; shift ;;
        *) echo "package_app: unknown argument $1" >&2; exit 2 ;;
    esac
done
[ -z "$ICON" ] || [ -f "$ICON" ] || { echo "package_app: no icon at $ICON" >&2; exit 1; }

OUT=build/native/macos-metal
ROMDATA=embed
if [ -n "$RELEASE" ]; then ROMDATA=ask OUT=build/native/release-${OUT#build/native/}; fi     # (a release: no data in it, link.sh)
APP="$OUT/Diddy Kong Racing.app"
if [ $BUILD = 1 ]; then
    OUT=$OUT HOST=macos RENDER=metal ROMDATA=$ROMDATA GFLAG=-g0 native/link.sh
fi
[ -x $OUT/diddykongracing ] || { echo "package_app: no build at $OUT/diddykongracing" >&2; exit 1; }

rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp $OUT/diddykongracing "$APP/Contents/MacOS/diddykongracing"
# a game built with ROMDATA=file has its data beside it, not inside
if [ $ROMDATA != ask ] && ! nm "$OUT/diddykongracing" 2>/dev/null | grep -q ' _dkr_pack_blob$'; then
    cp $OUT/dkrdata.bin "$APP/Contents/Resources/dkrdata.bin"
fi
ICONKEY=
case "$ICON" in
    '') ;;
    *.icns) cp "$ICON" "$APP/Contents/Resources/icon.icns" ;;
    *) SET=$OUT/icon.iconset
       rm -rf "$SET"
       mkdir -p "$SET"
       for n in 16 32 128 256 512; do
           sips -z $n $n "$ICON" --out "$SET/icon_${n}x$n.png" >/dev/null
           sips -z $((2 * n)) $((2 * n)) "$ICON" --out "$SET/icon_${n}x$n@2x.png" >/dev/null
       done
       iconutil -c icns "$SET" -o "$APP/Contents/Resources/icon.icns"
       rm -rf "$SET" ;;
esac
[ -z "$ICON" ] || ICONKEY="<key>CFBundleIconFile</key><string>icon</string>"
cat > "$APP/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>Diddy Kong Racing</string>
    <key>CFBundleDisplayName</key><string>Diddy Kong Racing</string>
    <key>CFBundleIdentifier</key><string>com.strutb.diddykongracing</string>
    <key>CFBundleExecutable</key><string>diddykongracing</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>${VERSION:-1.0}</string>
    <key>CFBundleVersion</key><string>${VERSION:-1.0}</string>
    <key>LSApplicationCategoryType</key><string>public.app-category.racing-games</string>
    <key>LSMinimumSystemVersion</key><string>12.0</string>
    <key>NSHighResolutionCapable</key><true/>
    <key>NSPrincipalClass</key><string>NSApplication</string>
    <key>NSLocalNetworkUsageDescription</key><string>To find and play games with others on your network.</string>
    <key>GCSupportsControllerUserInteraction</key><true/>
    $ICONKEY
</dict>
</plist>
EOF
plutil -lint "$APP/Contents/Info.plist" >/dev/null
codesign --force --sign - "$APP" 2>/dev/null || { echo "package_app: the app could not be signed" >&2; exit 1; }
echo "packaged $APP"
