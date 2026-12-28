#!/bin/sh
# package_android.sh: build DiddyKongRacing.apk: the native game (link.sh, Android host, Vulkan
# renderer), for Android 8 and later on 64-bit ARM, or on x86-64. The game's data is made from your cartridge's ROM
# while it builds and is part of the library, so the app needs no ROM. Its few
# classes (platform/host/android/java: nearby play) need a JDK's javac.
#
#   build/native/android-vulkan/DiddyKongRacing.apk
#
# Saves (the Controller Paks), keys.cfg and display.cfg are in the app's own files.
#
# Usage: native/package_android.sh [--arch arm64|x86_64] [--rom FILE] [--icon FILE] [--no-build]
#   --arch       the processor: arm64 (default; nearly every phone and tablet) or x86_64, which is made in
#                build/native/android-x86_64-vulkan/
#   --rom FILE   the ROM to build from (default: $DKR_ROM, else orig/us/dkr.z64)
#   --icon FILE  the app's icon, a square .png (default: $DKR_ICON, else native/icon/icon.png)
#   --no-build   package what link.sh built last
#   env: RELEASE=1      a release, without the data: the player's ROMs are asked for on the first launch, and it
#                      is made in build/native/release-... (link.sh, ROMDATA=ask)
#        VERSION=1.0  VERSION_CODE=1    the version the app says it is
#        ANDROID_HOME      the SDK: build-tools and a platform, 35 or later
#        ANDROID_NDK_HOME  the NDK (tools/androidcc.sh)
#        ANDROID_KEYSTORE, ANDROID_KEY_ALIAS, ANDROID_KEY_PASS   the key that signs it (default: one made
#                          here for this folder; an app is updated only by one with the same key)
# Onto the device that is connected: adb install -r build/native/android-vulkan/DiddyKongRacing.apk
set -e
cd "$(dirname "$0")/.."
BUILD=1
ARCH=arm64
ICON=${DKR_ICON:-native/icon/icon.png}
while [ $# -gt 0 ]; do
    case $1 in
        --arch) ARCH=${2:?package_android: --arch names no processor}; shift 2 ;;
        --rom) DKR_ROM=${2:?package_android: --rom names no file}; export DKR_ROM; shift 2 ;;
        --icon) ICON=${2:?package_android: --icon names no file}; shift 2 ;;
        --no-build) BUILD=0; shift ;;
        *) echo "package_android: unknown argument $1" >&2; exit 2 ;;
    esac
done
[ -z "$ICON" ] || [ -f "$ICON" ] || { echo "package_android: no icon at $ICON" >&2; exit 1; }
SDK=
for d in "$ANDROID_HOME" "$HOME/Library/Android/sdk" "$HOME/Android/Sdk" /opt/homebrew/share/android-commandlinetools; do
    [ -n "$d" ] || continue
    TOOLS=$(ls -d "$d"/build-tools/3[5-9]* 2>/dev/null | sort -V | tail -1)
    JAR=$(ls "$d"/platforms/android-3[5-9]*/android.jar 2>/dev/null | sort -V | tail -1)
    [ -x "$TOOLS/aapt2" ] && [ -f "$JAR" ] && SDK=$d && break
done
[ -n "$SDK" ] || { echo "package_android: no Android SDK with build-tools and a platform, 35 or later (ANDROID_HOME)" >&2; exit 1; }

case $ARCH in
    arm64) OUT=build/native/android-vulkan ABI=arm64-v8a ;;
    x86_64) OUT=build/native/android-x86_64-vulkan ABI=x86_64 ;;
    *) echo "package_android: --arch is arm64 or x86_64 (got $ARCH)" >&2; exit 2 ;;
esac
ROMDATA=embed
if [ -n "$RELEASE" ]; then ROMDATA=ask OUT=build/native/release-${OUT#build/native/}; fi     # (a release: no data in it, link.sh)
APK=$OUT/DiddyKongRacing.apk
if [ $BUILD = 1 ]; then
    DKR_ARCH=$ARCH OUT=$OUT HOST=android RENDER=vulkan ROMDATA=$ROMDATA GFLAG=-g0 native/link.sh
fi
[ -f $OUT/libdiddykongracing.so ] || { echo "package_android: no build at $OUT/libdiddykongracing.so" >&2; exit 1; }

D=$OUT/apk
rm -rf "$D" "$APK"
mkdir -p "$D/lib/$ABI" "$D/res/values" "$D/res/values-v28" "$D/res/values-v30"
STRIP=$(ls "$(native/tools/androidcc.sh --ndk)"/toolchains/llvm/prebuilt/*/bin/llvm-strip | head -1)
"$STRIP" --strip-unneeded -o "$D/lib/$ABI/libdiddykongracing.so" $OUT/libdiddykongracing.so
ICONKEY=
if [ -n "$ICON" ]; then
    # an adaptive icon: the launcher shows the middle 72 of its 108 units, cut to its own shape, and may
    # slide the layers a little: the picture is just over 72, on the colour of its sky
    mkdir -p "$D/res/drawable-nodpi" "$D/res/mipmap-anydpi"
    if command -v sips >/dev/null; then
        sips -s format png -z 432 432 "$ICON" --out "$D/res/drawable-nodpi/picture.png" >/dev/null
    else
        cp "$ICON" "$D/res/drawable-nodpi/picture.png"
    fi
    cat > "$D/res/mipmap-anydpi/icon.xml" <<'EOF'
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background><color android:color="#0050D0"/></background>
    <foreground><inset android:drawable="@drawable/picture" android:inset="16%"/></foreground>
</adaptive-icon>
EOF
    ICONKEY='android:icon="@mipmap/icon"'
fi
# the whole screen, the part beside the camera too (28: at the short sides, 30: at any)
theme() {
    cat > "$D/res/$1/style.xml" <<EOF
<resources>
    <style name="Game" parent="@android:style/Theme.Material.NoActionBar.Fullscreen">
        <item name="android:windowBackground">@android:color/black</item>$2
    </style>
    <style name="Setup" parent="@android:style/Theme.Material.NoActionBar"/>
</resources>
EOF
}
theme values
theme values-v28 '
        <item name="android:windowLayoutInDisplayCutoutMode">shortEdges</item>'
theme values-v30 '
        <item name="android:windowLayoutInDisplayCutoutMode">always</item>'
# a release (link.sh, ROMDATA=ask) begins with a look at its data, and with the setup when there is none
ASK=0
[ $ROMDATA != ask ] || ASK=1
CONFIG="orientation|screenSize|smallestScreenSize|screenLayout|density|keyboard|keyboardHidden|navigation|uiMode|touchscreen|fontScale|layoutDirection|locale"
ICONSTARTS='<intent-filter>
                <action android:name="android.intent.action.MAIN"/>
                <category android:name="android.intent.category.LAUNCHER"/>
            </intent-filter>'
SETUP= GAMESTARTS=$ICONSTARTS GAMEOUT=true
if [ $ASK = 1 ]; then
    GAMESTARTS= GAMEOUT=false
    SETUP="<activity android:name=\".LaunchActivity\" android:exported=\"true\">$ICONSTARTS</activity>
        <activity android:name=\".SetupActivity\" android:exported=\"false\" android:process=\":setup\" android:theme=\"@style/Setup\"
            android:screenOrientation=\"fullUser\" android:resizeableActivity=\"true\" android:configChanges=\"$CONFIG\"/>"
fi
cat > "$D/AndroidManifest.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="com.strutb.diddykongracing"
    android:versionCode="${VERSION_CODE:-1}" android:versionName="${VERSION:-1.0}">
    <uses-sdk android:minSdkVersion="26" android:targetSdkVersion="35"/>
    <uses-feature android:name="android.hardware.vulkan.version" android:version="0x400003" android:required="true"/>
    <uses-feature android:name="android.hardware.touchscreen" android:required="false"/>
    <uses-feature android:name="android.hardware.gamepad" android:required="false"/>
    <uses-permission android:name="android.permission.VIBRATE"/>
    <uses-permission android:name="android.permission.INTERNET"/>
    <uses-permission android:name="android.permission.ACCESS_NETWORK_STATE"/>
    <!-- nearby play: Wi-Fi Direct and Bluetooth. Up to Android 11 a search by Bluetooth counts as asking for the place,
         and up to Android 12 direct Wi-Fi does -->
    <uses-permission android:name="android.permission.BLUETOOTH_SCAN" android:usesPermissionFlags="neverForLocation"/>
    <uses-permission android:name="android.permission.BLUETOOTH_ADVERTISE"/>
    <uses-permission android:name="android.permission.BLUETOOTH_CONNECT"/>
    <uses-permission android:name="android.permission.BLUETOOTH" android:maxSdkVersion="30"/>
    <uses-permission android:name="android.permission.BLUETOOTH_ADMIN" android:maxSdkVersion="30"/>
    <uses-feature android:name="android.hardware.bluetooth" android:required="false"/>
    <uses-feature android:name="android.hardware.bluetooth_le" android:required="false"/>
    <uses-permission android:name="android.permission.ACCESS_WIFI_STATE"/>
    <uses-permission android:name="android.permission.CHANGE_WIFI_STATE"/>
    <uses-permission android:name="android.permission.NEARBY_WIFI_DEVICES" android:usesPermissionFlags="neverForLocation"/>
    <uses-permission android:name="android.permission.ACCESS_FINE_LOCATION" android:maxSdkVersion="32"/>
    <uses-permission android:name="android.permission.ACCESS_COARSE_LOCATION" android:maxSdkVersion="32"/>
    <uses-feature android:name="android.hardware.wifi" android:required="false"/>
    <uses-feature android:name="android.hardware.wifi.direct" android:required="false"/>
    <uses-feature android:name="android.hardware.location" android:required="false"/>
    <uses-feature android:name="android.hardware.location.gps" android:required="false"/>
    <application android:label="DKR" android:hasCode="true" android:appCategory="game" android:isGame="true"
        android:extractNativeLibs="false" android:allowBackup="true" android:theme="@style/Game" $ICONKEY>
        $SETUP
        <activity android:name=".GameActivity" android:exported="$GAMEOUT" android:launchMode="singleTask"
            android:screenOrientation="fullUser" android:resizeableActivity="true" android:windowSoftInputMode="adjustNothing"
            android:configChanges="$CONFIG">
            <meta-data android:name="android.app.lib_name" android:value="diddykongracing"/>
            $GAMESTARTS
        </activity>
    </application>
</manifest>
EOF
"$TOOLS/aapt2" compile --dir "$D/res" -o "$OUT/res.zip"
"$TOOLS/aapt2" link -o "$OUT/unsigned.apk" -I "$JAR" --manifest "$D/AndroidManifest.xml" "$OUT/res.zip"
if [ "$BUILD" = 1 ] && [ $ROMDATA != ask ] && ! nm "$OUT/libdiddykongracing.so" 2>/dev/null | grep -q ' dkr_pack_blob$'; then
    echo "package_android: the library has no data in it (ROMDATA=embed)" >&2; exit 1
fi
mkdir -p "$D/classes"
JAVA=$(find native/platform/host/android/java -name '*.java')
[ $ASK = 1 ] || JAVA=$(echo "$JAVA" | grep -v -e LaunchActivity -e SetupActivity)
javac --release 11 -Xlint:all,-options -Werror -cp "$JAR" -d "$D/classes" $JAVA
find "$D/classes" -name '*.class' -exec "$TOOLS/d8" --release --min-api 26 --lib "$JAR" --output "$D" {} +
(cd "$D" && zip -q -X ../unsigned.apk classes.dex)
(cd "$D" && zip -q -0 -r ../unsigned.apk lib)          # (as it is: the system maps the library from the file)
KEY=${ANDROID_KEYSTORE:-$OUT/debug.keystore}
ALIAS=${ANDROID_KEY_ALIAS:-debug}
KEYPASS=${ANDROID_KEY_PASS:-android}
export KEYPASS
[ -f "$KEY" ] || [ -n "$ANDROID_KEYSTORE" ] || keytool -genkeypair -keystore "$KEY" -storepass:env KEYPASS -keypass:env KEYPASS \
    -alias "$ALIAS" -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=debug" 2>/dev/null
"$TOOLS/zipalign" -f -P 16 4 "$OUT/unsigned.apk" "$APK"
"$TOOLS/apksigner" sign --ks "$KEY" --ks-pass env:KEYPASS --ks-key-alias "$ALIAS" --key-pass env:KEYPASS "$APK"
rm -f "$OUT/unsigned.apk" "$OUT/res.zip" "$APK.idsig"
echo "packaged $APK"
