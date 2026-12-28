#!/bin/sh
# release/build.sh: build the downloads: the finished game for each system, with none of the cartridges' data in it. The
# player's ROMs are asked for on the first launch (native/setup). Runs on a Mac.
#
#   release/build.sh [macos] [windows] [linux] [ios] [android]      (none named: all)
#
#   build/release/dist/
#     DiddyKongRacing-VERSION-macOS.zip             Diddy Kong Racing.app, universal, signed and notarized
#     DiddyKongRacing-VERSION-Windows.zip           a folder with diddykongracing.exe, x64
#     DiddyKongRacing-VERSION-Linux-x86_64.tar.gz   a folder with diddykongracing
#     DiddyKongRacing-VERSION-Linux-arm64.tar.gz
#     DiddyKongRacing-VERSION-iOS.ipa               for iPhone and iPad, unsigned: the player signs it
#     DiddyKongRacing-VERSION-Android-arm64.apk     signed with the key given
#     DiddyKongRacing-VERSION-Android-x86_64.apk
#     REV                                           the commit they are all from (empty: not all, or not from one)
#     NOT-READY                                     why they are not to be published; not there when they are
#
# It is built from a commit laid out in build/release/tree, never from the files being worked on: what is released is
# what is committed. Every program is looked through before it is packaged: check_payload.py finds none of either
# cartridge's data in it, and check_starts.py nothing that starts another program.
#
#   env: REV        the commit (default HEAD); "work": the files being worked on, to try them
#        VERSION    default: the commit's release/VERSION
#        CLEAN=1    compile everything again, not only what changed since the last run
#        DKR_ROM, DKR_DSROM   your ROMs (default orig/us/dkr.z64, orig/ds/dkrds.nds): to learn the data's MD5 and
#                   where its pointers are, and for check_payload.py
#        MAC_IDENTITY     what signs the Mac's app (default: the Developer ID Application certificate, by its
#                         fingerprint); "-": nothing but the machine's own mark
#        NOTARIZE=1       the Mac's app is notarized, sent to Apple with the account Xcode is signed in to (Xcode, Settings,
#                         Accounts); without it it is not, and macOS stops the player
#        ANDROID_KEYSTORE, ANDROID_KEY_ALIAS, ANDROID_KEY_PASS   the key of the Android releases. Always the same one: an
#                         app is updated only by one with the same key. Default: the one release/android_key.sh made, its
#                         password from the keychain; without that a test key is used
#        AT_ONCE    systems built at the same time (default 3)
#        PYTHON, DKR_TOOLCHAINS, DKR_ARM_SYSROOT, ANDROID_HOME, ANDROID_NDK_HOME   as native/link.sh,
#                   tools/linuxcc.sh and package_android.sh
#
# Needs what those builds need: Xcode with the iOS SDK, the Android SDK and NDK with a JDK, mingw-w64 and SDL 3 for
# Windows; for Linux the sysroot and SDL 3 of the toolchains' folder (its linux/setup.sh) and the sysroot for ARM.
set -e
WANT=" $* "
[ $# -gt 0 ] || WANT=" macos windows linux ios android "
for a in "$@"; do
    case $a in macos|windows|linux|ios|android) ;; *) echo "build.sh: macos, windows, linux, ios or android (got $a)" >&2; exit 2;; esac
done
want() { case $WANT in *" $1 "*) return 0;; *) return 1;; esac; }
cd "$(dirname "$0")/.."
ROOT=$PWD
B=$ROOT/build/release
DIST=$B/dist
TREE=$B/tree
LOG=$B/log
MAC_IDENTITY=${MAC_IDENTITY:-E9985B2397FCF7554ACB8A8EC73B3F4F292C92B1}      # Developer ID Application: Strut B, LLC
file() { [ -f "$1" ] || { echo "build.sh: no file at $1 ($2)" >&2; exit 1; }; echo "$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"; }
DKR_ROM=$(file "${DKR_ROM:-orig/us/dkr.z64}" DKR_ROM)
DKR_DSROM=$(file "${DKR_DSROM:-orig/ds/dkrds.nds}" DKR_DSROM)
[ -n "$ANDROID_KEYSTORE" ] || [ ! -f "$HOME/dkr-android.keystore" ] || ANDROID_KEYSTORE=$HOME/dkr-android.keystore
if [ -n "$ANDROID_KEYSTORE" ]; then
    ANDROID_KEYSTORE=$(file "$ANDROID_KEYSTORE" ANDROID_KEYSTORE)
    ANDROID_KEY_ALIAS=${ANDROID_KEY_ALIAS:-release}
    ANDROID_KEY_PASS=${ANDROID_KEY_PASS:-$(security find-generic-password -a release -s "${ANDROID_KEY_ITEM:-dkr-android-key}" -w)}
    export ANDROID_KEYSTORE ANDROID_KEY_ALIAS ANDROID_KEY_PASS
fi
DKR_TOOLCHAINS=${DKR_TOOLCHAINS:-$(cd .. && pwd)/brally/tools/toolchains}
if [ -z "$PYTHON" ]; then
    for PYTHON in "$(cd .. && pwd)/brally/.venv/bin/python" "$ROOT/.venv/bin/python" "$(command -v python3)"; do
        "$PYTHON" -c 'import clang.cindex' 2>/dev/null && break
    done
fi
export DKR_ROM DKR_DSROM DKR_TOOLCHAINS PYTHON

# ---- the source ----------------------------------------------------------------------------------
[ -z "$CLEAN" ] || rm -rf "${B:?}/tree"
rm -rf "${B:?}/new" "${LOG:?}"
mkdir -p "$B/new" "$TREE" "$DIST" "$LOG"
if [ "$REV" = work ]; then
    git ls-files -co --exclude-standard | while IFS= read -r f; do [ ! -f "$f" ] || printf '%s\n' "$f"; done > "$B/files.txt"
    rsync -lp --files-from="$B/files.txt" "$ROOT/" "$B/new/"
else
    REV=$(git rev-parse "${REV:-HEAD}^{commit}")
    git archive "$REV" | tar -x -C "$B/new"
fi
rsync -rlp --checksum --delete --exclude /build "$B/new/" "$TREE/"      # (only what differs: the rest is not compiled again)
rm -rf "${B:?}/new"
cd "$TREE"
VERSION=${VERSION:-$(cat release/VERSION)}
case $VERSION in [0-9]*.[0-9]*) ;; *) echo "build.sh: VERSION is like 1.2 (got $VERSION)" >&2; exit 2;; esac
FRACTION=${VERSION#*.}
VERSION_CODE=$((${VERSION%%.*} * 1000 + 1$(printf '%s000' "$FRACTION" | cut -c1-3) - 1000))     # (0.9 is 900, 1.25 is 1250)
RELEASE=1 BUILD_NUMBER=$VERSION_CODE
export VERSION VERSION_CODE RELEASE BUILD_NUMBER
NAME=DiddyKongRacing-$VERSION
echo "Diddy Kong Racing $VERSION, from $REV"

# ---- the game, for every system --------------------------------------------------------------------
N=build/native
CPUS=$(sysctl -n hw.ncpu)
AT_ONCE=${AT_ONCE:-3}
# game LOG VARIABLE=VALUE...: link.sh, all it says in a file
game() {
    name=$1; shift
    if ! env GFLAG=-g0 "$@" native/link.sh > "$LOG/$name.log" 2>&1; then
        grep -E 'error|link:|build:' "$LOG/$name.log" | head -20 >&2
        echo "build.sh: $name did not build ($LOG/$name.log)" >&2
        return 1
    fi
    echo "built $name"
}
X64=$B/clang-x86_64                     # (link.sh takes one program as the compiler)
printf '#!/bin/sh\nexec clang -arch x86_64 "$@"\n' > "$X64"
chmod 755 "$X64"
game data HOST=null RENDER=null ROMDATA=file OUT=$N/null-null      # the data, once for all of them
LINES=$B/games.txt
{
    if want macos; then
        echo "macos-arm64 HOST=macos RENDER=metal"
        echo "macos-x86_64 HOST=macos RENDER=metal CC=$X64"
    fi
    ! want windows || echo "windows-d3d HOST=windows RENDER=d3d"
    if want linux; then
        echo "linux-vulkan HOST=linux RENDER=vulkan DKR_ARCH=x86_64"
        echo "linux-arm64-vulkan HOST=linux RENDER=vulkan DKR_ARCH=arm64"
    fi
    ! want ios || echo "ios-device-metal HOST=ios RENDER=metal IOS_SDK=iphoneos"
    if want android; then
        echo "android-vulkan HOST=android RENDER=vulkan DKR_ARCH=arm64"
        echo "android-x86_64-vulkan HOST=android RENDER=vulkan DKR_ARCH=x86_64"
    fi
} > "$LINES"
# AT_ONCE of them side by side, each with its share of the processors
rm -f "$B"/failed
i=0
while [ $i -lt "$AT_ONCE" ]; do
    awk -v n="$AT_ONCE" -v i=$i 'NR % n == i' "$LINES" | while read -r name vars; do
        # shellcheck disable=SC2086
        game "$name" $vars OUT=$N/release-$name ROMDATA=ask DKR_DATA_MADE=1 JOBS=$(((CPUS + AT_ONCE - 1) / AT_ONCE)) < /dev/null || echo "$name" >> "$B/failed"
    done &
    i=$((i + 1))
done
wait
[ ! -f "$B/failed" ] || exit 1

# ---- packaged ----------------------------------------------------------------------------------------
LLVM=$(ls -d "$(native/tools/androidcc.sh --ndk)"/toolchains/llvm/prebuilt/*/bin | head -1)
R=$N/release
P=$B/packed                             # what goes into the downloads, in the open: what is looked through
rm -rf "${P:?}"
mkdir -p "$P"
WHY=                                    # why they are not to be published
why() { WHY="$WHY$1
"; echo "build.sh: $1" >&2; }
[ $# = 0 ] && [ "$REV" != work ] || why "not all of them, or not from a commit"

if want macos; then
    mkdir -p $R-macos-metal
    lipo -create $R-macos-arm64/diddykongracing $R-macos-x86_64/diddykongracing -output $R-macos-metal/diddykongracing
    strip -S $R-macos-metal/diddykongracing
    native/package_app.sh --no-build
    APP="$P/macos/Diddy Kong Racing.app"
    ditto "$R-macos-metal/Diddy Kong Racing.app" "$APP"
    if [ "$MAC_IDENTITY" = - ]; then
        why "the Mac's app is not signed (MAC_IDENTITY)"
    else
        codesign --force --sign "$MAC_IDENTITY" --options runtime --timestamp "$APP"
    fi
    codesign --verify --deep --strict "$APP"
fi
if want windows; then
    native/package_windows.sh --no-build
    mkdir -p "$P/windows"
    cp -R "$R-windows-d3d/Diddy Kong Racing" "$P/windows/"
    x86_64-w64-mingw32-strip "$P/windows/Diddy Kong Racing/diddykongracing.exe"
fi
if want linux; then
    for ARCH in x86_64 arm64; do
        case $ARCH in x86_64) V=$R-linux-vulkan;; arm64) V=$R-linux-arm64-vulkan;; esac
        native/package_linux.sh --no-build --arch $ARCH
        mkdir -p "$P/linux-$ARCH"
        cp -R "$V/Diddy Kong Racing" "$P/linux-$ARCH/"
        "$LLVM/llvm-strip" "$P/linux-$ARCH/Diddy Kong Racing/diddykongracing"
        # SDL 3 names a file of the toolchains' folder in a message: the folder's name written over, as long as it was
        python3 - "$P/linux-$ARCH/Diddy Kong Racing/diddykongracing" "$DKR_TOOLCHAINS" "$ROOT" <<'EOF'
import sys
body = open(sys.argv[1], 'rb').read()
for name in sys.argv[2:]:
    body = body.replace(name.encode(), b'.' + b'/' * (len(name.encode()) - 1))
open(sys.argv[1], 'r+b').write(body)
EOF
    done
fi
if want ios; then
    xcrun vtool -show-build $R-ios-device-metal/diddykongracing | grep -q 'platform IOS$' ||
        { echo "build.sh: the iPhone game is not built for a device" >&2; exit 1; }
    strip -S $R-ios-device-metal/diddykongracing
    env -u IOS_SIGN -u IOS_PROFILE native/package_ios.sh --device --no-build
    mkdir -p "$P/ios/Payload"
    ditto "$R-ios-device-metal/Diddy Kong Racing.app" "$P/ios/Payload/Diddy Kong Racing.app"
fi
if want android; then
    [ -n "$ANDROID_KEYSTORE" ] || why "the Android apps are signed with a test key (ANDROID_KEYSTORE)"
    mkdir -p "$P/android"
    for ARCH in arm64 x86_64; do
        case $ARCH in arm64) V=$R-android-vulkan;; x86_64) V=$R-android-x86_64-vulkan;; esac
        native/package_android.sh --no-build --arch $ARCH
        cp $V/DiddyKongRacing.apk "$P/android/$ARCH.apk"
    done
fi

# ---- looked through -------------------------------------------------------------------------------------
rm -f "$B"/failed
for d in "$P"/*; do
    n=$(basename "$d")
    { python3 release/check_payload.py "$DKR_ROM" "$DKR_DSROM" $N/null-null/dkrdata.bin "$d" > "$LOG/check-$n.log" 2>&1 &&
          python3 release/check_starts.py "$LLVM" "$d" >> "$LOG/check-$n.log" 2>&1 || echo "$n" >> "$B/failed"
      sed "s/^/$n: /" "$LOG/check-$n.log"; } &
done
wait
[ ! -f "$B/failed" ] || { echo "build.sh: not packaged" >&2; exit 1; }

# the Mac's app sent to Apple's notary service and fetched back with its ticket, into notary/done: as an archive Xcode
# would make, which it sends with the Apple account it is signed in to, so no password or key is kept for this
notarize() {
    W=$B/notary
    AR="$W/dkr.xcarchive"
    rm -rf "${W:?}"
    mkdir -p "$AR/Products/Applications"
    ditto "$APP" "$AR/Products/Applications/Diddy Kong Racing.app"
    TEAM=$(codesign -dvv "$APP" 2>&1 | sed -n 's/^TeamIdentifier=//p')
    HEAD='<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>'
    cat > "$AR/Info.plist" <<EOF
$HEAD
<key>ApplicationProperties</key><dict>
<key>ApplicationPath</key><string>Applications/Diddy Kong Racing.app</string>
<key>CFBundleIdentifier</key><string>com.strutb.diddykongracing</string>
<key>CFBundleShortVersionString</key><string>$VERSION</string>
<key>CFBundleVersion</key><string>$VERSION</string>
<key>Team</key><string>$TEAM</string>
</dict>
<key>ArchiveVersion</key><integer>2</integer>
<key>CreationDate</key><date>$(date -u +%Y-%m-%dT%H:%M:%SZ)</date>
<key>Name</key><string>Diddy Kong Racing</string>
<key>SchemeName</key><string>Diddy Kong Racing</string>
</dict></plist>
EOF
    cat > "$W/options.plist" <<EOF
$HEAD
<key>method</key><string>developer-id</string>
<key>destination</key><string>upload</string>
<key>teamID</key><string>$TEAM</string>
<key>signingStyle</key><string>manual</string>
<key>signingCertificate</key><string>$MAC_IDENTITY</string>
</dict></plist>
EOF
    xcodebuild -exportArchive -archivePath "$AR" -exportOptionsPlist "$W/options.plist" -exportPath "$W/sent" || return 1
    for n in $(seq 1 60); do            # (usually a minute; it fails until Apple has answered)
        xcodebuild -exportNotarizedApp -archivePath "$AR" -exportPath "$W/done" && return 0
        sleep 10
    done
    return 1
}

# ---- the downloads ----------------------------------------------------------------------------------------
drop() { rm -f "${DIST:?}"/DiddyKongRacing-*-"$1"; }      # (an earlier version's)
if want macos; then
    drop macOS.zip
    Z=$DIST/$NAME-macOS.zip
    ditto -c -k --keepParent "$APP" "$Z"
    if [ -n "$NOTARIZE" ] && [ "$MAC_IDENTITY" != - ]; then
        notarize > "$LOG/notary.log" 2>&1 || { tail -30 "$LOG/notary.log" >&2; echo "build.sh: not notarized ($LOG/notary.log)" >&2; exit 1; }
        APP="$B/notary/done/Diddy Kong Racing.app"
        codesign --verify --deep --strict "$APP"
        xcrun stapler validate -q "$APP"
        rm "$Z"
        ditto -c -k --keepParent "$APP" "$Z"
        echo "notarized"
    else
        why "the Mac's app is not notarized (NOTARIZE=1)"
    fi
fi
if want windows; then
    drop Windows.zip
    (cd "$P/windows" && zip -qrX "$DIST/$NAME-Windows.zip" "Diddy Kong Racing")
fi
if want linux; then
    for ARCH in x86_64 arm64; do
        drop Linux-$ARCH.tar.gz
        COPYFILE_DISABLE=1 tar --no-xattrs --uid 0 --gid 0 --uname root --gname root -czf "$DIST/$NAME-Linux-$ARCH.tar.gz" \
            -C "$P/linux-$ARCH" "Diddy Kong Racing"
    done
fi
if want ios; then
    drop iOS.ipa
    (cd "$P/ios" && zip -qrX "$DIST/$NAME-iOS.ipa" Payload)
fi
if want android; then
    for ARCH in arm64 x86_64; do
        drop Android-$ARCH.apk
        cp "$P/android/$ARCH.apk" "$DIST/$NAME-Android-$ARCH.apk"
    done
fi
if [ $# = 0 ] && [ "$REV" != work ]; then echo "$REV" > "$DIST/REV"; else : > "$DIST/REV"; fi
if [ -n "$WHY" ]; then printf '%s' "$WHY" > "$DIST/NOT-READY"; else rm -f "$DIST/NOT-READY"; fi
ls -la "$DIST"
