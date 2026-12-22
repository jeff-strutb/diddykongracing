#!/bin/sh
# ioscc.sh: Xcode's clang aimed at iOS and iPadOS 15 and later, arm64. link.sh uses it for HOST=ios.
#   env: IOS_SDK  iphonesimulator (default) | iphoneos
SDK=${IOS_SDK:-iphonesimulator}
case "$SDK" in
  iphonesimulator) T=arm64-apple-ios15.0-simulator;;
  iphoneos)        T=arm64-apple-ios15.0;;
  *) echo "ioscc.sh: IOS_SDK is iphonesimulator or iphoneos" >&2; exit 2;;
esac
unset MACOSX_DEPLOYMENT_TARGET
exec xcrun -sdk "$SDK" clang -target "$T" -fno-math-errno "$@"
