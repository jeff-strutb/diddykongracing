#!/bin/sh
# builder/build.sh: build Diddy Kong Racing Builder for macOS, Windows and Linux, on a Mac.
#
#   builder/build.sh [macos] [windows] [linux]      (none named: all three)
#
#   build/builder/dist/
#     DiddyKongRacingBuilder-VERSION-macOS.zip              Diddy Kong Racing Builder.app, universal:
#                                                           builds the game for the Mac, for iPhone
#                                                           and iPad, or for Android
#     DiddyKongRacingBuilder-VERSION-Windows.zip            a folder with DiddyKongRacingBuilder.exe
#                                                           and payload\, x64: Windows or Android
#     DiddyKongRacingBuilder-VERSION-Linux-x86_64.AppImage  the GTK builder with the payload in it, for a
#     DiddyKongRacingBuilder-VERSION-Linux-arm64.AppImage   PC and for a computer with an ARM processor:
#                                                           each builds for Linux on either, or Android
# Every one of them builds for Android on ARM and on x86-64.
#
# The payload is the game as native/package_*.sh make it, without its data (ROMDATA=file), and the
# converter: the game built without a window, which makes the data from the player's two ROMs.
# check_payload.py proves that none of it holds either cartridge's data before anything is packaged.
# All of it, the builder too, is built from a commit laid out in build/builder/tree, never from the
# files being worked on: what is released is what is committed.
#
#   env: REV        the commit (default HEAD)
#        VERSION    default: the commit's builder/VERSION
#        CLEAN=1    compile everything again, not only what changed since the last run
#        DKR_ROM    the ROM (default orig/us/dkr.z64): to lay out the data for native/link.sh's own
#                   check, and for check_payload.py
#        DKR_DSROM  the ROM of Diddy Kong Racing DS (default orig/ds/dkrds.nds), for the same: the builder needs
#                   both, so the data its own is compared with is made from both
#        PYTHON, DKR_TOOLCHAINS, DKR_ARM_SYSROOT, ANDROID_HOME, ANDROID_NDK_HOME   as native/link.sh,
#                   tools/linuxcc.sh and package_android.sh
#        ARM_RUNTIME   the AppImage runtime for ARM (default: ../remotecodec/app/third_party/appimage/runtime-aarch64)
#
# Needs what those builds need: Xcode with the iOS SDK, the Android SDK and NDK with a JDK for its
# few classes and its signer, mingw-w64 and SDL 3 for Windows; for Linux the sysroot, SDL 3 and the AppImage runtime of
# the toolchains' folder (its linux/setup.sh), the sysroot and runtime for ARM, cmake, ninja, lld and squashfs.
set -e
DO_MAC=1 DO_WIN=1 DO_LINUX=1
if [ $# -gt 0 ]; then
    DO_MAC= DO_WIN= DO_LINUX=
    for a in "$@"; do
        case $a in macos) DO_MAC=1;; windows) DO_WIN=1;; linux) DO_LINUX=1;;
                   *) echo "build.sh: macos, windows or linux (got $a)" >&2; exit 2;; esac
    done
fi
cd "$(dirname "$0")/.."
ROOT=$PWD
B=$ROOT/build/builder
DIST=$B/dist
TREE=$B/tree
REV=$(git rev-parse "${REV:-HEAD}^{commit}")
DKR_ROM=${DKR_ROM:-$ROOT/orig/us/dkr.z64}
[ -f "$DKR_ROM" ] || { echo "build.sh: no ROM at $DKR_ROM (DKR_ROM)" >&2; exit 1; }
DKR_ROM=$(cd "$(dirname "$DKR_ROM")" && pwd)/$(basename "$DKR_ROM")
DKR_DSROM=${DKR_DSROM:-$ROOT/orig/ds/dkrds.nds}
[ -f "$DKR_DSROM" ] || { echo "build.sh: no ROM of Diddy Kong Racing DS at $DKR_DSROM (DKR_DSROM)" >&2; exit 1; }
DKR_DSROM=$(cd "$(dirname "$DKR_DSROM")" && pwd)/$(basename "$DKR_DSROM")
DKR_TOOLCHAINS=${DKR_TOOLCHAINS:-$(cd .. && pwd)/brally/tools/toolchains}
ARM_RUNTIME=${ARM_RUNTIME:-$(cd .. && pwd)/remotecodec/app/third_party/appimage/runtime-aarch64}
[ -z "$DO_LINUX" ] || [ -f "$ARM_RUNTIME" ] || { echo "build.sh: no AppImage runtime for ARM at $ARM_RUNTIME (ARM_RUNTIME)" >&2; exit 1; }
if [ -z "$PYTHON" ]; then
    for PYTHON in "$(cd .. && pwd)/brally/.venv/bin/python" "$ROOT/.venv/bin/python" "$(command -v python3)"; do
        "$PYTHON" -c 'import clang.cindex' 2>/dev/null && break
    done
fi
export DKR_ROM DKR_DSROM DKR_TOOLCHAINS PYTHON

# ---- the source: the commit, as it is ----------------------------------------------------------
[ -z "$CLEAN" ] || rm -rf "${B:?}/tree"
rm -rf "${B:?}/new"
mkdir -p "$B/new" "$TREE" "$DIST"
git archive "$REV" | tar -x -C "$B/new"
rsync -rlp --checksum --delete --exclude /build "$B/new/" "$TREE/"      # (only what differs: the rest is not compiled again)
rm -rf "${B:?}/new"
cd "$TREE"
VERSION=${VERSION:-$(cat builder/VERSION)}
case $VERSION in [0-9]*.[0-9]*) ;; *) echo "build.sh: VERSION is like 1.2 (got $VERSION)" >&2; exit 2;; esac
MAJOR=${VERSION%%.*} FRACTION=${VERSION#*.}
VERSION_CODE=$((MAJOR * 1000 + 1$(printf '%s000' "$FRACTION" | cut -c1-3) - 1000))     # (0.9 is 900, 1.25 is 1250)
export VERSION VERSION_CODE
NAME=DiddyKongRacingBuilder
echo "Diddy Kong Racing Builder $VERSION, from $REV"

# the game for one system: OUT HOST RENDER [CC [ARCH]]
N=build/native
WINCC=native/tools/wincc.sh
LINUXCC=native/tools/linuxcc.sh
game() {
    log=$B/$(basename "$1").log
    if ! env OUT="$1" HOST="$2" RENDER="$3" ${4:+CC="$4"} ${5:+DKR_ARCH="$5"} ROMDATA=file GFLAG=-g0 native/link.sh > "$log" 2>&1; then
        grep -E 'error|link:|build:' "$log" | head -20
        echo "build.sh: the game did not build ($log)" >&2
        exit 1
    fi
    echo "built $(basename "$1")"
}
LLVM=$(ls -d "$(native/tools/androidcc.sh --ndk)"/toolchains/llvm/prebuilt/*/bin | head -1)
thin() { x86_64-w64-mingw32-strip -o "$2" "$1"; }
thin_linux() { "$LLVM/llvm-strip" -o "$2" "$1"; chmod 755 "$2"; }     # (of either processor)
# SDL 3 names a file of the toolchains' folder in a message: the folder's name written over, as long as it was
unname() {
    python3 - "$1" "$DKR_TOOLCHAINS" <<'EOF'
import sys
path, name = sys.argv[1], sys.argv[2].encode()
body = open(path, 'rb').read()
open(path, 'wb').write(body.replace(name, b'.' + b'/' * (len(name) - 1)))
EOF
}
P=$B/payload
rm -rf "${B:?}/payload"
mkdir -p "$P"

# ---- the payload: Android, in all three ----------------------------------------------------------
game $N/android-vulkan android vulkan "" arm64
game $N/android-x86_64-vulkan android vulkan "" x86_64
native/package_android.sh --no-build --arch arm64
native/package_android.sh --no-build --arch x86_64
android() {                             # into a payload's folder (signed again, with the player's key, once they have the data)
    cp $N/android-vulkan/DiddyKongRacing.apk "$1/android-arm64.apk"
    cp $N/android-x86_64-vulkan/DiddyKongRacing.apk "$1/android-x86_64.apk"
}

# ---- the payload: the Mac, universal, and the iPhone ----------------------------------------------
if [ -n "$DO_MAC" ]; then
    X64=$B/clang-x86_64                 # (link.sh takes one program as the compiler)
    printf '#!/bin/sh\nexec clang -arch x86_64 "$@"\n' > "$X64"
    chmod 755 "$X64"
    mkdir -p "$P/macos/mac" "$P/macos/ios" $N/macos-metal
    game $N/macos-arm64 macos metal
    game $N/macos-x86_64 macos metal "$X64"
    game $N/null-macos-x86_64 null null "$X64"
    game $N/null-null null null
    lipo -create $N/macos-arm64/diddykongracing $N/macos-x86_64/diddykongracing -output $N/macos-metal/diddykongracing
    strip -S $N/macos-metal/diddykongracing
    cp $N/macos-arm64/dkrdata.bin $N/macos-metal/dkrdata.bin
    native/package_app.sh --no-build
    ditto "$N/macos-metal/Diddy Kong Racing.app" "$P/macos/mac/Diddy Kong Racing.app"
    rm "${P:?}/macos/mac/Diddy Kong Racing.app/Contents/Resources/dkrdata.bin"
    codesign --force --sign - "$P/macos/mac/Diddy Kong Racing.app"
    lipo -create $N/null-null/diddykongracing $N/null-macos-x86_64/diddykongracing -output "$P/macos/convert"
    strip -S "$P/macos/convert"
    codesign --force --sign - "$P/macos/convert"
    IOS_SDK=iphoneos; export IOS_SDK    # (a device's, not the Simulator's: tools/ioscc.sh)
    game $N/ios-device-metal ios metal
    xcrun vtool -show-build $N/ios-device-metal/diddykongracing | grep -q 'platform IOS$' ||
        { echo "build.sh: the iPhone game is not built for a device" >&2; exit 1; }
    strip -S $N/ios-device-metal/diddykongracing
    env -u IOS_SIGN -u IOS_PROFILE native/package_ios.sh --device --no-build     # (unsigned: the builder signs it)
    ditto "$N/ios-device-metal/Diddy Kong Racing.app" "$P/macos/ios/Diddy Kong Racing.app"
    rm "${P:?}/macos/ios/Diddy Kong Racing.app/dkrdata.bin"
    cp builder/src/mac/ios_sign.sh "$P/macos/ios_sign.sh"
    android "$P/macos"
fi

# ---- the payload: Windows -------------------------------------------------------------------------
if [ -n "$DO_WIN" ]; then
    mkdir -p "$P/windows"
    game $N/windows-d3d windows d3d
    game $N/null-windows null null $WINCC
    native/package_windows.sh --no-build
    cp -R "$N/windows-d3d/Diddy Kong Racing" "$P/windows/windows"
    rm "${P:?}/windows/windows/dkrdata.bin"
    thin $N/windows-d3d/diddykongracing.exe "$P/windows/windows/diddykongracing.exe"
    thin $N/null-windows/diddykongracing.exe "$P/windows/convert.exe"
    android "$P/windows"
fi

# ---- the payload: Linux ---------------------------------------------------------------------------
if [ -n "$DO_LINUX" ]; then
    mkdir -p "$P/linux" "$P/convert"
    for ARCH in x86_64 arm64; do
        case $ARCH in x86_64) V=$N/linux-vulkan;; arm64) V=$N/linux-arm64-vulkan;; esac
        game $V linux vulkan "" $ARCH
        game $N/null-linux-$ARCH null null $LINUXCC $ARCH
        native/package_linux.sh --no-build --arch $ARCH
        cp -R "$V/Diddy Kong Racing" "$P/linux/linux-$ARCH"
        rm "${P:?}/linux/linux-$ARCH/dkrdata.bin"
        thin_linux $V/diddykongracing "$P/linux/linux-$ARCH/diddykongracing"
        thin_linux $N/null-linux-$ARCH/diddykongracing "$P/convert/$ARCH"        # (runs in the builder: of its processor alone)
        unname "$P/linux/linux-$ARCH/diddykongracing"
    done
    android "$P/linux"
fi
python3 builder/check_payload.py "$DKR_ROM" "$DKR_DSROM" $N/null-null/dkrdata.bin "$P"

DATA_MD5=$(md5 -q $N/null-null/dkrdata.bin)          # (the builder checks what it converts against this one)
DEFS="-DRB_DATA_MD5=\"$DATA_MD5\" -DRB_VERSION=\"$VERSION\" -Ibuilder/src/core"
# ---- macOS: Diddy Kong Racing Builder.app -----------------------------------------------------------
if [ -n "$DO_MAC" ]; then
    APP="$B/mac/Diddy Kong Racing Builder.app"
    rm -rf "${B:?}/mac"
    mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
    clang -arch arm64 -arch x86_64 -mmacosx-version-min=12.0 -O2 -Wall -Wextra -fobjc-arc $DEFS \
        builder/src/core/*.c builder/src/mac/main.m -framework Cocoa -o "$APP/Contents/MacOS/$NAME"
    sed "s/@VERSION@/$VERSION/g" builder/src/mac/Info.plist > "$APP/Contents/Info.plist"
    printf 'APPL????' > "$APP/Contents/PkgInfo"
    cp native/icon/icon.icns "$APP/Contents/Resources/AppIcon.icns"
    ditto "$P/macos" "$APP/Contents/Resources/payload"
    codesign --force --sign - "$APP"
    codesign --verify --deep --strict "$APP"
    rm -f "${DIST:?}"/DiddyKongRacingBuilder-*-macOS.zip
    ditto -c -k --keepParent "$APP" "$DIST/$NAME-$VERSION-macOS.zip"
fi

# ---- Windows: DiddyKongRacingBuilder.exe --------------------------------------------------------------
if [ -n "$DO_WIN" ]; then
    W=$B/win
    F="$W/Diddy Kong Racing Builder"
    rm -rf "${B:?}/win"
    mkdir -p "$F"
    cat > "$W/payload.h" <<EOF
#define RB_VER_MAJOR $MAJOR
#define RB_VER_MINOR $(echo "$FRACTION" | sed 's/^0*\([0-9]\)/\1/')
#define RB_VERSION_STR "$VERSION"
EOF
    cp native/icon/icon.ico "$W/builder.ico"
    x86_64-w64-mingw32-windres -I"$W" -Ibuilder/src/win builder/src/win/builder.rc -O coff -o "$W/builder.res.o"
    x86_64-w64-mingw32-gcc -municode -mwindows -static -s -O2 -Wall -Wextra -DUNICODE -D_UNICODE $DEFS \
        builder/src/core/*.c builder/src/win/main.c "$W/builder.res.o" -lcomctl32 -lole32 -lshell32 -luuid -lbcrypt \
        -o "$F/$NAME.exe"
    # the payload beside it as plain files: the builder copies them, it carries no executable inside itself
    cp -R "$P/windows" "$F/payload"
    rm -f "${DIST:?}"/DiddyKongRacingBuilder-*-Windows.zip
    (cd "$W" && zip -qrX "$DIST/$NAME-$VERSION-Windows.zip" "Diddy Kong Racing Builder")
fi

# ---- Linux: the AppImages -------------------------------------------------------------------------------
# the AppImage runtime with a squashfs of the AppDir after it: the builder (GTK 3, the system's), the
# payload in usr/share, its launcher and icon at the top. GTK is the Steam Runtime's for both: its headers
# are the same for either processor, and for ARM its libraries are turned into stubs, the names in them and
# no code, which is all that is linked against
if [ -n "$DO_LINUX" ]; then
    ID=diddy-kong-racing-builder
    rm -rf "${B:?}/linux"
    mkdir -p "$B/linux/stubs"
    SR=$DKR_TOOLCHAINS/linux/sysroot
    SRL=$SR/usr/lib/x86_64-linux-gnu
    GTK=$(PKG_CONFIG_SYSROOT_DIR=$SR PKG_CONFIG_LIBDIR=$SRL/pkgconfig:$SR/usr/share/pkgconfig \
          pkg-config --cflags gtk+-3.0 | sed "s|-I$SR/usr/include ||")          # (the C library's are the sysroot's own)
    GTKLIBS="gtk-3 gdk-3 pango-1.0 gdk_pixbuf-2.0 gio-2.0 gobject-2.0 glib-2.0"
    for l in $GTKLIBS; do
        "$LLVM/llvm-ifs" --input-format=ELF --strip-ifs-target --output-ifs="$B/linux/stubs/lib$l.ifs" "$SRL/lib$l.so"
        "$LLVM/llvm-ifs" --input-format=IFS --arch=AArch64 --bitwidth=64 --endianness=little \
            --output-elf="$B/linux/stubs/lib$l.so" "$B/linux/stubs/lib$l.ifs"
    done
    rm -f "${DIST:?}"/DiddyKongRacingBuilder-*-Linux-*.AppImage
    for ARCH in x86_64 arm64; do
        case $ARCH in
            x86_64) LIBS=$SRL RUNTIME=$DKR_TOOLCHAINS/linux/appimage/runtime-x86_64;;
            arm64) LIBS=$B/linux/stubs RUNTIME=$ARM_RUNTIME;;
        esac
        AD=$B/linux/$ARCH/$NAME.AppDir
        mkdir -p "$AD/usr/bin" "$AD/usr/share"
        DKR_ARCH=$ARCH $LINUXCC -O2 -Wall -Wextra $DEFS $GTK builder/src/core/*.c builder/src/linux/main.c \
            -L"$LIBS" -Wl,--as-needed $(printf ' -l%s' $GTKLIBS) -ldl -lpthread -o "$B/linux/$ARCH/$NAME"
        thin_linux "$B/linux/$ARCH/$NAME" "$AD/usr/bin/$NAME"
        cp -R "$P/linux" "$AD/usr/share/$ID"
        cp "$P/convert/$ARCH" "$AD/usr/share/$ID/convert"
        ln -s usr/bin/$NAME "$AD/AppRun"
        cp native/icon/icon.png "$AD/$ID.png"
        ln -s $ID.png "$AD/.DirIcon"
        cat > "$AD/$ID.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Diddy Kong Racing Builder
Comment=Builds Diddy Kong Racing from your own copy of it
Exec=$NAME
Icon=$ID
Terminal=false
Categories=Game;
X-AppImage-Version=$VERSION
EOF
        mksquashfs "$AD" "$B/linux/$ARCH.squashfs" -root-owned -noappend -no-xattrs -comp zstd -quiet -no-progress
        IMAGE=$DIST/$NAME-$VERSION-Linux-$ARCH.AppImage
        cat "$RUNTIME" "$B/linux/$ARCH.squashfs" > "$IMAGE"
        chmod 755 "$IMAGE"
    done
fi
# the source the files are from (release.sh --no-build): said only when all three were made from it at once
if [ $# = 0 ]; then echo "$REV" > "$DIST/REV"; else : > "$DIST/REV"; fi
ls -la "$DIST"
