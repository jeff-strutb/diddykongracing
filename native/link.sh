#!/bin/sh
# link.sh: build Diddy Kong Racing: the game (build.sh), the platform layer, one host and one
# renderer, and the game's data made from your cartridge's ROM.
#
#   HOST=macos RENDER=metal native/link.sh      build/native/macos-metal/diddykongracing
#   HOST=windows RENDER=d3d native/link.sh      .../windows-d3d/diddykongracing.exe
#   HOST=linux RENDER=vulkan native/link.sh     .../linux-vulkan/diddykongracing
#   HOST=ios RENDER=metal native/link.sh        .../ios-metal/diddykongracing (package_ios.sh)
#   HOST=android RENDER=vulkan native/link.sh   .../android-vulkan/libdiddykongracing.so (package_android.sh)
#
#   env: HOST     null (default: no window, no sound) | macos | linux | windows | ios | android
#        RENDER   null (default) | metal (macos, ios, null) | vulkan (linux, android) | d3d (windows: Direct3D 12,
#                 else 11)
#        DKR_ARCH the processor, of a Linux or Android build made on another system: x86_64 (Linux's default) |
#                 arm64 (Android's)
#        OUT      the build's folder (default build/native/HOST-RENDER, with DKR_ARCH in the middle where that is
#                 not the default)
#        DKR_ROM  your ROM of Diddy Kong Racing (USA) (default orig/us/dkr.z64, setup.sh's)
#        DKR_DSROM  your ROM of Diddy Kong Racing DS (USA), for the tracks taken from it (default
#                 orig/ds/dkrds.nds; without one the game is made without them)
#        ROMDATA  embed (default): the game's data is inside the program | file: it is beside
#                 it, dkrdata.bin | ask: a release: it has none, and makes it from the player's ROMs the
#                 first time it is started (setup/). Your ROMs are used all the same, to learn where the
#                 data's pointers are and its MD5 (tools/sites.py)
#        DKR_TOOLCHAINS  where linux/ (sysroot, SDL 3) and windows/ (SDL 3) are (default Boss
#                 Rally's tools/toolchains, beside this repository)
#        IOS_SDK, ANDROID_NDK_HOME  tools/ioscc.sh, tools/androidcc.sh
#        DKR_DATA_MADE=1  null-null (below) is built already, from these sources: several systems can then be
#                 built at the same time (../release/build.sh)
#        CC, JOBS, GFLAG, PYTHON  as build.sh; DKR_LDFLAGS  more for the linker
#
# The data (the pack, platform/os/pack.c) is made by the game itself: it is linked, run with
# --convert, and linked again with the result inside. A build for a system that cannot run
# here (Windows, Linux or a phone's, built on a Mac) does not need to: the pack's bytes depend on the
# layout of the game's objects and records and on nothing else of the system. All of them
# have fields of fixed sizes, so every 64-bit little-endian system lays them out alike.
# That is checked, not taken for granted: tools/globals.py writes each layout out, field by
# field, for the target it is run for (gen/layout.txt), its hash is in the program and in
# the pack, and a pack is used only where the two are the same. For such a build the game is
# first built for this machine from the same sources (null-null), which makes the pack.
set -e
cd "$(dirname "$0")/.."
HOST=${HOST:-null}
RENDER=${RENDER:-null}
case "$HOST-$DKR_ARCH" in linux-arm64|android-x86_64) NAMED=$HOST-$DKR_ARCH;; *) NAMED=$HOST;; esac
OUT=${OUT:-build/native/$NAMED-$RENDER}
ROMDATA=${ROMDATA:-embed}
case "$OUT" in build/*) ;; *) echo "link: OUT must be under build/ (got $OUT)" >&2; exit 2;; esac
case "$ROMDATA" in embed|file) ;; ask) [ "$HOST" != null ] || { echo "link: ROMDATA=ask needs a HOST with screens" >&2; exit 2; };;
  *) echo "link: ROMDATA is embed, file or ask" >&2; exit 2;; esac
S=native
P=$S/platform
TOOLS=${DKR_TOOLCHAINS:-$(cd .. && pwd)/brally/tools/toolchains}
DKR_TOOLCHAINS=$TOOLS
THIS=$(uname -s)
case "$THIS" in MINGW*|MSYS*|CYGWIN*) THIS=Windows;; esac
if [ -z "$CC" ]; then
  case "$HOST-$THIS" in
    windows-*) CC=$S/tools/wincc.sh;;
    linux-Linux) CC=clang;;
    linux-*) CC=$S/tools/linuxcc.sh;;
    ios-*) CC=$S/tools/ioscc.sh;;
    android-*) CC=$S/tools/androidcc.sh;;
    *) CC=clang;;
  esac
fi
export OUT CC DKR_TOOLCHAINS
DKR_TARGET=$("$CC" -dumpmachine)
export DKR_TARGET
case "$DKR_TARGET" in
  *mingw*|*windows*) TOS=Windows; EXE=.exe;;
  *android*) TOS=Android; EXE=;;
  *linux*) TOS=Linux; EXE=;;
  *apple*-ios*) TOS=iOS; EXE=;;
  *apple*|*darwin*) TOS=Darwin; EXE=
    export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-12.0}";;   # (package_app.sh says the same)
  *) echo "link: $DKR_TARGET is no system the game is built for" >&2; exit 2;;
esac
case "$HOST-$TOS" in
  null-*|macos-Darwin|linux-Linux|windows-Windows|ios-iOS|android-Android) ;;
  *) echo "link: HOST=$HOST cannot be built by $CC ($DKR_TARGET)" >&2; exit 2;;
esac
case "$RENDER-$HOST" in
  null-*|metal-macos|metal-ios|vulkan-linux|vulkan-android|d3d-windows) ;;
  metal-null) [ $TOS = Darwin ] || { echo "link: RENDER=metal is macOS's" >&2; exit 2; };;
  *) echo "link: no RENDER=$RENDER with HOST=$HOST" >&2; exit 2;;
esac
HARCH=$(uname -m); case "$HARCH" in aarch64) HARCH=arm64;; amd64) HARCH=x86_64;; esac
TARCH=${DKR_TARGET%%-*}; case "$TARCH" in aarch64|arm64*) TARCH=arm64;; amd64) TARCH=x86_64;; esac
RUNS=
if [ "$TOS" = "$THIS" ] && [ "$TARCH" = "$HARCH" ]; then RUNS=1; fi

$S/build.sh

# ---- the platform: its files, and the system's libraries
TL=$TOOLS/linux
TW=$TOOLS/windows
OSINC="-I$P/host -I$P/render"           # the system's side: the system's headers, few of the game's
LIBS=
LD=$CC
case $TOS in
  Windows) OSSRC="$P/host/win32/*.c"; LD=${LD_WINDOWS:-x86_64-w64-mingw32-gcc}; OSLIBS="-static -lws2_32 -liphlpapi -lwinmm";;
  Linux)   OSSRC="$P/host/posix/*.c"; OSLIBS="-static-libgcc -lpthread -ldl -lm -lrt";;
  Android) OSSRC="$P/host/posix/*.c"; OSLIBS="-ldl -lm";;
  Darwin|iOS) OSSRC="$P/host/posix/*.c"; OSLIBS=;;
esac
MAC="-framework Foundation -framework Metal -framework QuartzCore"
case $HOST in
  null)  OSSRC="$OSSRC $P/host/null/*.c $P/host/desktop/*.c"; [ $RENDER = metal ] && LIBS=$MAC;;
  macos) OSSRC="$OSSRC $P/host/macos/*.m $P/host/apple/*.m $P/host/desktop/*.c"; OSINC="$OSINC -I$P/host/apple"
         [ "$RENDER" = metal ] && OSINC="$OSINC -DDKR_MAC_CRT"
         LIBS="$MAC -framework Cocoa -framework AudioToolbox -framework CoreAudio -framework GameController -framework CoreHaptics -framework AVFoundation";;
  ios)   OSSRC="$OSSRC $P/host/ios/*.m $P/host/apple/*.m $P/host/near/*.c"; OSINC="$OSINC -I$P/host/apple"
         LIBS="$MAC -framework UIKit -framework Network -framework CoreBluetooth -framework CoreGraphics -framework AudioToolbox -framework GameController -framework CoreHaptics -framework AVFoundation";;
  android) OSSRC="$OSSRC $P/host/android/*.c $P/host/near/*.c"
         NDKGLUE=$("$CC" --glue)
         OSINC="$OSINC -I$NDKGLUE -Wno-unused-parameter"
         LIBS="-landroid -llog -laaudio -shared -Wl,-soname,libdiddykongracing.so -Wl,-z,max-page-size=16384 -Wl,--no-undefined -Wl,-u,ANativeActivity_onCreate";;
  linux) OSSRC="$OSSRC $P/host/linux/*.c $P/host/sdl/*.c $P/host/desktop/*.c"
         [ $RENDER = vulkan ] && OSINC="$OSINC -DHOST_LINUX_VULKAN"
         if [ "$TARCH" = arm64 ] && [ "$THIS" != Linux ]; then
           $S/tools/linux_sdl.sh
           OSINC="$OSINC -I$P/host/sdl -Ibuild/native/linux-arm64-sdl3/include"; LIBS=build/native/linux-arm64-sdl3/lib/libSDL3.a
         elif [ "$TARCH" = x86_64 ] && [ -f "$TL/sdl3/lib/libSDL3.a" ]; then
           OSINC="$OSINC -I$P/host/sdl -I$TL/sdl3/include"; LIBS="$TL/sdl3/lib/libSDL3.a"
         elif [ "$THIS" = Linux ] && pkg-config --exists sdl3; then
           OSINC="$OSINC -I$P/host/sdl $(pkg-config --cflags sdl3)"; LIBS=$(pkg-config --libs sdl3)
         else
           echo "link: no SDL 3 at $TL/sdl3 (DKR_TOOLCHAINS; its linux/setup.sh makes it)" >&2; exit 2
         fi;;
  windows) OSSRC="$OSSRC $P/host/windows/*.c $P/host/sdl/*.c $P/host/desktop/*.c"
         [ -f "$TW/sdl3/lib/libSDL3.a" ] || { echo "link: no SDL 3 at $TW/sdl3 (DKR_TOOLCHAINS; its windows/setup.sh makes it)" >&2; exit 2; }
         OSINC="$OSINC -I$P/host/sdl -I$TW/sdl3/include"
         LIBS="$TW/sdl3/lib/libSDL3.a -lmfplat -lmfreadwrite -lmfuuid -lgdi32 -luser32 -lshell32 -lole32 -loleaut32 -luuid
               -lwinmm -limm32 -lversion -ladvapi32 -lsetupapi -ldinput8 -lkernel32 -mwindows";;
esac
# a release's first launch: its work, and the host's screens for it; else those are left out
SETUP=
if [ "$ROMDATA" = ask ]; then
  SETUP="$S/setup/*.c"
  case $HOST in linux)
    if [ "$THIS" = Linux ] && pkg-config --exists gtk+-3.0; then GTK=$(pkg-config --cflags gtk+-3.0)
    else                                  # (its headers are the same for either processor)
      SR=$TL/sysroot
      GTK=$(PKG_CONFIG_SYSROOT_DIR=$SR PKG_CONFIG_LIBDIR=$SR/usr/lib/x86_64-linux-gnu/pkgconfig:$SR/usr/share/pkgconfig \
            pkg-config --cflags gtk+-3.0 | sed "s|-I$SR/usr/include ||")
    fi;;
  esac
  case $HOST in windows) LIBS="$LIBS -lcomctl32";; esac
  case $HOST in ios) LIBS="$LIBS -framework UniformTypeIdentifiers";; esac
fi
RSRC=
case $RENDER in
  null)   RSRC="$P/render/null/*.c";;
  metal)  RSRC="$P/render/metal/*.m";;
  vulkan) RSRC="$P/render/vulkan/*.c" LIBS="$LIBS -lvulkan";;
  d3d)    RSRC="$P/render/d3d/*.c"; LIBS="$LIBS -ld3d11 -ldxgi -luuid";;    # (d3d12.dll is loaded at start-up)
esac
# what is compiled with which of the game's headers in sight: the system's side with none
line() { printf '%s' "$1"; shift; for f in "$@"; do printf '\t%s' "$f"; done; printf '\n'; }
{
  for f in $P/os/*.c $P/gfx/*.c $P/audio/*.c $P/render/*.c; do
    X=; case "$TOS $f" in "iOS "*/os/main.c|"Android "*/os/main.c) X=-Dmain=dkr_main;; esac   # (the host has the system's main)
    [ "$ROMDATA" = ask ] && case "$f" in */os/main.c|*/os/pack.c|*/os/packos.c) X="$X -DDKR_FIRST_LAUNCH";; esac
    [ -f "$f" ] && line "$f" -I$P/host -I$P/render -I$P/gfx -I$P/audio -Wno-error=format $X
  done
  for f in $OSSRC $RSRC; do
    X=; case "$f" in *.m) X=-fobjc-arc;; esac
    case "$f" in $P/host/macos/*) X=;; esac       # (the window's side counts its references itself)
    case "$f" in */setup_*) [ "$ROMDATA" = ask ] || continue
      X="-I$S/setup"; case "$f" in *.m) X="$X -fobjc-arc";; */linux/*) X="$X $GTK -DG_DISABLE_CAST_CHECKS";; */windows/*) X="$X -DUNICODE -D_UNICODE";; esac;; esac
    [ -f "$f" ] && line "$f" $OSINC -Wno-error=format $X
  done
  for f in $SETUP; do line "$f" -I$S/setup -DDKR_FIRST_LAUNCH -Wno-error=format; done
} > "$OUT/platform.txt"
python3 $S/tools/compile.py "$OUT/plat" < "$OUT/platform.txt"
objects() { cut -f1 "$2" | sed "s#/#__#g; s#^#$1/#; s#\$#.o#"; }
OBJS="$(objects "$OUT/obj" "$OUT/game.txt") $(objects "$OUT/plat" "$OUT/platform.txt")"
if [ $TOS = Windows ]; then             # its name, version and manifest
  sh $P/host/windows/game_rc.sh "Diddy Kong Racing" "diddykongracing.exe" "$OUT/plat/game.res.o"
  OBJS="$OBJS $OUT/plat/game.res.o"
fi
GAME=$OUT/diddykongracing$EXE
[ $TOS = Android ] && GAME=$OUT/libdiddykongracing.so    # (the system loads it into a process of its own)
PACK=$OUT/dkrdata.bin

# ---- the data
if [ -n "$RUNS" ] && [ "$ROMDATA" != ask ]; then
  $LD $DKR_LDFLAGS -o "$OUT/convert$EXE" $OBJS $LIBS $OSLIBS
  python3 $S/tools/assets.py "$OUT/assets"
  rm -f "$PACK"
  DS=${DKR_DSROM:-orig/ds/dkrds.nds}
  if [ -n "$DKR_DSROM" ] || [ -f "$DS" ]; then
    python3 $S/tools/assets.py --ds "$DS"
    case "$DS" in /*|[A-Za-z]:*) ;; *) DS="$(pwd)/$DS";; esac
  else
    DS=
  fi
  DKR_DSROM="$DS" DKR_ROMDATA="$(pwd)/$OUT/assets/romdata.bin" "$OUT/convert$EXE" --convert "$PACK"
else
  N=build/native/null-null
  echo "link: the data for $DKR_TARGET is made by this machine's build, $N"
  [ -n "$DKR_DATA_MADE" ] ||
    env -u DKR_TARGET CC="${NATIVE_CC:-clang}" HOST=null RENDER=null OUT=$N ROMDATA=file DKR_LDFLAGS= $S/link.sh
  if ! cmp -s "$N/gen/layout.hash" "$OUT/gen/layout.hash"; then
    echo "link: $DKR_TARGET lays the game's data out differently from this machine:" >&2
    diff "$N/gen/layout.txt" "$OUT/gen/layout.txt" | head -20 >&2
    echo "link: make its pack there: diddykongracing --convert (DKR_ROMDATA names romdata.bin)" >&2
    exit 1
  fi
  rm -f "$PACK"
  cp -c "$N/dkrdata.bin" "$PACK" 2>/dev/null || cp "$N/dkrdata.bin" "$PACK"     # (-c: a Mac's disk keeps it once)
fi
# the pack is of this layout: its hash follows its first 8 bytes, low byte first
H=$(od -An -v -tx1 -j8 -N8 "$PACK" | awk '{for (i = NF; i > 0; i--) printf "%s", $i}')
[ "$H" = "$(cat "$OUT/gen/layout.hash")" ] || { echo "link: $PACK is of another layout ($H)" >&2; exit 1; }

# ---- the game
if [ "$ROMDATA" = embed ]; then
  cat > "$OUT/plat/dkrdata.S" <<EOF
/* the game's data, built in (link.sh) */
#ifdef __APPLE__
#define SYM(x) _##x
    .section __DATA,__const
#elif defined(_WIN32)
#define SYM(x) x
    .section .rdata,"dr"
#else
#define SYM(x) x
    .section .rodata
#endif
    .globl SYM(dkr_pack_blob)
    .globl SYM(dkr_pack_blob_end)
    .p2align 4
SYM(dkr_pack_blob):
    .incbin "$(pwd)/$PACK"
SYM(dkr_pack_blob_end):
#ifdef __ELF__
    .section .note.GNU-stack,"",@progbits
#endif
EOF
  $CC -c "$OUT/plat/dkrdata.S" -o "$OUT/plat/dkrdata.o"
  $S/cc.sh -I$P/host -DDKR_PACK_EMBED -c $P/os/pack.c -o "$OUT/plat/pack_embed.o"
  PLAIN=$OUT/plat/$(echo "$P/os/pack.c" | sed 's#/#__#g').o
  OBJS="$(for o in $OBJS; do [ "$o" = "$PLAIN" ] || echo "$o"; done) $OUT/plat/pack_embed.o $OUT/plat/dkrdata.o"
fi
if [ "$ROMDATA" = ask ]; then           # what it knows of the data, and nothing of the data itself
  python3 $S/tools/sites.py "$PACK" "$OUT/plat/sites.S"
  $CC -c "$OUT/plat/sites.S" -o "$OUT/plat/sites.o"
  OBJS="$OBJS $OUT/plat/sites.o"
fi
$LD $DKR_LDFLAGS -o "$GAME" $OBJS $LIBS $OSLIBS
echo "linked $GAME (host $HOST, renderer $RENDER, data $ROMDATA)"
