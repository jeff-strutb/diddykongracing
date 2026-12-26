#!/bin/sh
# linux_sdl.sh: SDL 3 for Linux on 64-bit ARM, static, every library of the system (X11, Wayland, ALSA,
# PulseAudio, PipeWire, udev, D-Bus) loaded when it runs. link.sh runs it, once: the toolchains' folder has
# SDL 3 built for x86-64 alone. The source is that folder's (linux/sdl3-src), the system's headers are
# linuxcc.sh's sysroot's; ALSA's and udev's, which it lacks and which are the same for every processor, are
# the Steam Runtime's. (Of libdecor's library only the name is taken, to load it by.) tools/wayland_scanner.py does wayland-scanner's part, which a Mac does not have.
#
#   native/tools/linux_sdl.sh      build/native/linux-arm64-sdl3/{include,lib}
#   env: DKR_TOOLCHAINS, DKR_ARM_SYSROOT as linuxcc.sh, JOBS (default 6)
set -e
cd "$(dirname "$0")/../.."
ROOT=$(pwd)
TL=${DKR_TOOLCHAINS:-$(cd .. && pwd)/brally/tools/toolchains}/linux
SR=${DKR_ARM_SYSROOT:-$HOME/jammy-sysroot-arm64}
OUT=$ROOT/build/native/linux-arm64-sdl3
[ ! -f "$OUT/lib/libSDL3.a" ] || exit 0
[ -f "$TL/sdl3-src/CMakeLists.txt" ] || { echo "linux_sdl: no source of SDL 3 at $TL/sdl3-src (DKR_TOOLCHAINS; its linux/setup.sh)" >&2; exit 1; }
for t in cmake ninja pkg-config; do
  command -v $t >/dev/null || { echo "linux_sdl: no $t (brew install cmake ninja pkgconf)" >&2; exit 1; }
done
LLVM=$(ls -d "$(native/tools/androidcc.sh --ndk)"/toolchains/llvm/prebuilt/*/bin | head -1)     # (macOS's ar indexes its own objects only)
W=$ROOT/build/native/linux-arm64-sdl3-build
rm -rf "$W"
mkdir -p "$W/include"
ln -s "$TL/sysroot/usr/include/alsa" "$TL/sysroot/usr/include/libudev.h" "$W/include/"
L=$SR/usr/lib/aarch64-linux-gnu
cat > "$W/toolchain.cmake" <<EOT
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_SYSROOT $SR)
set(CMAKE_C_COMPILER $ROOT/native/tools/linuxcc.sh)
set(CMAKE_CXX_COMPILER $ROOT/native/tools/linuxcc.sh)
set(CMAKE_AR $LLVM/llvm-ar)
set(CMAKE_RANLIB $LLVM/llvm-ranlib)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(ENV{PKG_CONFIG_SYSROOT_DIR} $SR)
set(ENV{PKG_CONFIG_LIBDIR} $L/pkgconfig:$SR/usr/share/pkgconfig)
EOT
DKR_ARCH=arm64
export DKR_ARCH
MAP="-idirafter $W/include -ffile-prefix-map=$TL/sdl3-src=sdl3 -ffile-prefix-map=$W=sdl3 -ffile-prefix-map=$SR="
cmake -S "$TL/sdl3-src" -B "$W" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$W/toolchain.cmake" \
  -DCMAKE_C_FLAGS="$MAP" -DCMAKE_CXX_FLAGS="$MAP" -DWAYLAND_SCANNER="$ROOT/native/tools/wayland_scanner.py" \
  -DALSA_INCLUDE_DIR="$W/include" -DALSA_LIBRARY="$L/libasound.so.2" -DASOUND_LIB="$L/libasound.so.2" -DUDEV_LIB="$L/libudev.so.1" \
  -DDECOR_0_LIB="$TL/sysroot/usr/lib/x86_64-linux-gnu/libdecor-0.so.0" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$OUT" -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
  -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
  -DSDL_DEPS_SHARED=ON -DSDL_WAYLAND_LIBDECOR=ON -DSDL_X11=ON -DSDL_WAYLAND=ON -DSDL_KMSDRM=OFF \
  -DSDL_ALSA=ON -DSDL_PULSEAUDIO=ON -DSDL_PIPEWIRE=ON -DSDL_JACK=OFF -DSDL_SNDIO=OFF \
  -DSDL_VULKAN=ON -DSDL_OPENGL=ON -DSDL_OPENGLES=ON -DSDL_HIDAPI=ON -DSDL_HIDAPI_LIBUSB=OFF \
  -DSDL_LIBUDEV=ON -DSDL_DBUS=ON -DSDL_IBUS=OFF -DSDL_RPATH=OFF > "$W/cmake.log" 2>&1 || { tail -20 "$W/cmake.log" >&2; exit 1; }
for d in WAYLAND WAYLAND_LIBDECOR_SHARED X11 ALSA_SHARED PULSEAUDIO_SHARED PIPEWIRE_SHARED LIBUDEV; do
  grep -Eq "SDL_$d  *\(.*: ON" "$W/cmake.log" || { echo "linux_sdl: SDL 3 has no $d: $W/cmake.log" >&2; exit 1; }
done
ninja -C "$W" -j "${JOBS:-6}" > "$W/build.log" || { tail -20 "$W/build.log" >&2; exit 1; }
cmake --install "$W" > /dev/null
echo "linux_sdl: $OUT"
