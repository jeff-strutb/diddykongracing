#!/bin/sh
# androidcc.sh: the Android NDK's clang aimed at 64-bit ARM (arm64-v8a), Android 8 (API 26) and
# later. link.sh uses it for HOST=android.
#   env: ANDROID_NDK_HOME  the NDK (default: Homebrew's, else the newest of the SDK's)
#   androidcc.sh --ndk | --glue    where the NDK is, and its native_app_glue
N=${ANDROID_NDK_HOME:-}
if [ -z "$N" ]; then
  for d in /opt/homebrew/share/android-ndk /usr/local/share/android-ndk \
           "${ANDROID_HOME:-$HOME/Library/Android/sdk}"/ndk/* "$HOME"/Android/Sdk/ndk/*; do
    [ -d "$d/toolchains/llvm/prebuilt" ] && N=$d && case "$d" in */share/*) break;; esac
  done
fi
[ -d "$N/toolchains/llvm/prebuilt" ] || { echo "androidcc.sh: no Android NDK (set ANDROID_NDK_HOME)" >&2; exit 1; }
case "$1" in
  --ndk) echo "$N"; exit;;
  --glue) echo "$N/sources/android/native_app_glue"; exit;;
esac
for C in "$N"/toolchains/llvm/prebuilt/*/bin/clang; do :; done
exec "$C" --target=aarch64-linux-android26 -fPIC -fno-math-errno "$@"
