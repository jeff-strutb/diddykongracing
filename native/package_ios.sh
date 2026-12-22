#!/bin/sh
# package_ios.sh: build "Diddy Kong Racing.app" for iPhone and iPad: the native game (link.sh, iOS host,
# Metal renderer). The game's data is made from your cartridge's ROM while it builds and is part of the
# executable, so the app needs no ROM.
#
#   build/native/ios-metal/Diddy Kong Racing.app            for the Simulator (the default)
#   build/native/ios-device-metal/Diddy Kong Racing.app     for a device (--device)
#
# Saves (the Controller Paks), keys.cfg and display.cfg are in the app's own Library/Application Support.
#
# Usage: native/package_ios.sh [--device] [--rom FILE] [--icon FILE] [--no-build]
#   --device     for a device. It is signed when IOS_SIGN and IOS_PROFILE are given; without them it is
#                left unsigned, for a tool that signs it (Xcode, Sideloadly, AltStore)
#   --rom FILE   the ROM to build from (default: $DKR_ROM, else orig/us/dkr.z64)
#   --icon FILE  the app's icon, a square .png (default: $DKR_ICON, else native/icon/icon.png)
#   --no-build   package what link.sh built last
#   env: VERSION=1.0    the version the app says it is
#        IOS_SIGN       the signing identity (security find-identity -v -p codesigning)
#        IOS_PROFILE    the provisioning profile for the bundle id; its entitlements sign the app
#        IOS_BUNDLE_ID  the bundle id (default com.strutb.diddykongracing)
# Into the Simulator that is booted: xcrun simctl install booted "build/native/ios-metal/Diddy Kong Racing.app"
set -e
cd "$(dirname "$0")/.."
BUILD=1
DEVICE=0
ICON=${DKR_ICON:-native/icon/icon.png}
while [ $# -gt 0 ]; do
    case $1 in
        --device) DEVICE=1; shift ;;
        --rom) DKR_ROM=${2:?package_ios: --rom names no file}; export DKR_ROM; shift 2 ;;
        --icon) ICON=${2:?package_ios: --icon names no file}; shift 2 ;;
        --no-build) BUILD=0; shift ;;
        *) echo "package_ios: unknown argument $1" >&2; exit 2 ;;
    esac
done
[ -z "$ICON" ] || [ -f "$ICON" ] || { echo "package_ios: no icon at $ICON" >&2; exit 1; }
if [ $DEVICE = 1 ]; then
    IOS_SDK=iphoneos; PLAT=iPhoneOS; OUT=build/native/ios-device-metal
else
    IOS_SDK=iphonesimulator; PLAT=iPhoneSimulator; OUT=build/native/ios-metal
fi
export IOS_SDK
ID=${IOS_BUNDLE_ID:-com.strutb.diddykongracing}
APP="$OUT/Diddy Kong Racing.app"
if [ $BUILD = 1 ]; then
    OUT=$OUT HOST=ios RENDER=metal ROMDATA=embed GFLAG=-g0 native/link.sh
fi
[ -x $OUT/diddykongracing ] || { echo "package_ios: no build at $OUT/diddykongracing" >&2; exit 1; }

rm -rf "$APP"
mkdir -p "$APP"
cp $OUT/diddykongracing "$APP/diddykongracing"
nm "$OUT/diddykongracing" 2>/dev/null | grep -q ' _dkr_pack_blob$' || cp $OUT/dkrdata.bin "$APP/dkrdata.bin"
printf 'APPL????' > "$APP/PkgInfo"
TURNS="<string>UIInterfaceOrientationLandscapeRight</string><string>UIInterfaceOrientationLandscapeLeft</string><string>UIInterfaceOrientationPortrait</string>"
cat > "$APP/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>Diddy Kong Racing</string>
    <key>CFBundleDisplayName</key><string>DKR</string>
    <key>CFBundleIdentifier</key><string>$ID</string>
    <key>CFBundleExecutable</key><string>diddykongracing</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>${VERSION:-1.0}</string>
    <key>CFBundleVersion</key><string>${VERSION:-1.0}</string>
    <key>CFBundleSupportedPlatforms</key><array><string>$PLAT</string></array>
    <key>LSApplicationCategoryType</key><string>public.app-category.racing-games</string>
    <key>LSRequiresIPhoneOS</key><true/>
    <key>MinimumOSVersion</key><string>15.0</string>
    <key>UIDeviceFamily</key><array><integer>1</integer><integer>2</integer></array>
    <key>UIRequiredDeviceCapabilities</key><array><string>arm64</string><string>metal</string></array>
    <key>UILaunchScreen</key><dict/>
    <key>UIStatusBarHidden</key><true/>
    <key>UISupportedInterfaceOrientations</key><array>$TURNS</array>
    <key>UISupportedInterfaceOrientations~ipad</key>
    <array>$TURNS<string>UIInterfaceOrientationPortraitUpsideDown</string></array>
    <key>UIApplicationSceneManifest</key>
    <dict><key>UIApplicationSupportsMultipleScenes</key><false/></dict>
    <key>CADisableMinimumFrameDurationOnPhone</key><true/>
    <key>NSLocalNetworkUsageDescription</key><string>To find and play games with others on your network.</string>
    <key>GCSupportsControllerUserInteraction</key><true/>
    <key>GCSupportedGameControllers</key>
    <array><dict><key>ProfileName</key><string>ExtendedGamepad</string></dict></array>
</dict>
</plist>
EOF
if [ -n "$ICON" ]; then
    SET=$OUT/icon.xcassets
    rm -rf "$SET"
    mkdir -p "$SET/AppIcon.appiconset"
    sips -s format png -z 1024 1024 "$ICON" --out "$SET/AppIcon.appiconset/icon.png" >/dev/null
    echo '{ "images": [ { "idiom": "universal", "platform": "ios", "size": "1024x1024", "filename": "icon.png" } ], "info": { "version": 1, "author": "xcode" } }' \
        > "$SET/AppIcon.appiconset/Contents.json"
    # (full paths: actool's work is done by a process that other builds share, in the folder of whichever began it)
    xcrun actool "$PWD/$SET" --compile "$PWD/$APP" --platform $IOS_SDK --minimum-deployment-target 15.0 --app-icon AppIcon \
        --target-device iphone --target-device ipad --output-partial-info-plist "$PWD/$OUT/icon.plist" >/dev/null
    /usr/libexec/PlistBuddy -c "Merge $OUT/icon.plist" "$APP/Info.plist" >/dev/null
    rm -rf "$SET"
fi
plutil -lint "$APP/Info.plist" >/dev/null
if [ $DEVICE = 0 ]; then
    codesign --force --sign - "$APP" 2>/dev/null || { echo "package_ios: the app could not be signed" >&2; exit 1; }
elif [ -n "$IOS_SIGN" ] && [ -f "$IOS_PROFILE" ]; then
    cp "$IOS_PROFILE" "$APP/embedded.mobileprovision"
    security cms -D -i "$IOS_PROFILE" > "$OUT/profile.plist"
    /usr/libexec/PlistBuddy -x -c 'Print :Entitlements' "$OUT/profile.plist" > "$OUT/entitlements.plist"
    # (a wildcard profile's app id is TEAM.*: the signature names this app)
    TEAM=$(/usr/libexec/PlistBuddy -c 'Print :TeamIdentifier:0' "$OUT/profile.plist")
    /usr/libexec/PlistBuddy -c "Set :application-identifier $TEAM.$ID" "$OUT/entitlements.plist"
    codesign --force --sign "$IOS_SIGN" --entitlements "$OUT/entitlements.plist" "$APP"
else
    echo "package_ios: not signed: a device takes it only once it is (IOS_SIGN, IOS_PROFILE)"
fi
echo "packaged $APP"
