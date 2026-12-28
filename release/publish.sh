#!/bin/sh
# builder/release.sh: build Diddy Kong Racing Builder for macOS, Windows and Linux and publish it on
# the repository's Releases page as vVERSION (builder/VERSION).
#
# The release is tagged at HEAD as it is when this starts, which must already be on GitHub. Running it
# again at the same version replaces that release's files.
#
# Usage: builder/release.sh [--dry-run] [--no-build]
#   --dry-run   the notes and the files, nothing published
#   --no-build  publish what is in build/builder/dist, which must have been built from HEAD
#               (build.sh writes the commit to dist/REV): for files checked before the release
set -e
cd "$(dirname "$0")/.."
DRY=0 BUILD=1
for a in "$@"; do
    case $a in
        --dry-run) DRY=1 ;;
        --no-build) BUILD=0 ;;
        *) echo "release: unknown argument $a" >&2; exit 2 ;;
    esac
done
VERSION=$(cat builder/VERSION)
TAG=v$VERSION
DIST=build/builder/dist
MAC=$DIST/DiddyKongRacingBuilder-$VERSION-macOS.zip
WIN=$DIST/DiddyKongRacingBuilder-$VERSION-Windows.zip
LINUX=$DIST/DiddyKongRacingBuilder-$VERSION-Linux-x86_64.AppImage
LINUX_ARM=$DIST/DiddyKongRacingBuilder-$VERSION-Linux-arm64.AppImage

if [ $DRY = 0 ] && [ -n "$(git status --porcelain -- builder native)" ]; then
    echo "release: builder/ or native/ has uncommitted changes; commit them first" >&2
    exit 1
fi
REV=$(git rev-parse HEAD)          # the commit checked here is the one tagged, whatever lands meanwhile
if [ $DRY = 0 ]; then
    git fetch -q origin
    git merge-base --is-ancestor "$REV" origin/main || { echo "release: HEAD is not on origin/main; push it first" >&2; exit 1; }
fi
if [ $BUILD = 1 ]; then
    CLEAN=1 REV=$REV VERSION=$VERSION builder/build.sh
elif [ $DRY = 0 ] && { [ "$(cat $DIST/REV 2>/dev/null)" != "$REV" ] || [ ! -f "$MAC" ] || [ ! -f "$WIN" ] || [ ! -f "$LINUX" ] || [ ! -f "$LINUX_ARM" ]; }; then
    echo "release: the files in $DIST are not built from HEAD ($REV); build them first" >&2
    exit 1
fi

NOTES=$(mktemp)
cat > "$NOTES" <<EOF
Diddy Kong Racing Builder makes a native build of **Diddy Kong Racing** (Nintendo 64, 1997) from your own copies of the cartridge and of **Diddy Kong Racing DS** (2007): the whole game as C, compiled for your device, with nothing emulated.

| The builder runs on | and builds the game for |
|---|---|
| macOS | the Mac, iPhone and iPad, Android |
| Windows | Windows, Android |
| Linux, x86-64 or ARM | Linux on either processor (the Steam Deck too), Android |

The game's data is copyrighted, so the builder does not include it: you provide your two ROMs, the builder checks them by MD5, converts the data in them into the game's own form (the N64 ROM's code is not used), and makes a game that runs on its own. The ROMs are not needed once the build is done. No developer tools are needed for any of them.

### Download
- **macOS** (12 or later, Apple silicon and Intel): \`DiddyKongRacingBuilder-$VERSION-macOS.zip\`. Unzip and open Diddy Kong Racing Builder. It is not notarized: if macOS refuses to open it, allow it in System Settings, Privacy & Security.
- **Windows** (10 or later, 64-bit): \`DiddyKongRacingBuilder-$VERSION-Windows.zip\`. Unzip all of it and run \`DiddyKongRacingBuilder.exe\` from the unzipped folder (the \`payload\` folder beside it holds the game's code). It is not signed: if SmartScreen stops it, choose More info, then Run anyway.
- **Linux** (GTK 3): \`DiddyKongRacingBuilder-$VERSION-Linux-x86_64.AppImage\` for PCs and the Steam Deck (glibc 2.31 or later), \`DiddyKongRacingBuilder-$VERSION-Linux-arm64.AppImage\` for 64-bit ARM (glibc 2.35 or later). Make it executable and run it. Without a desktop it builds from the terminal: \`./DiddyKongRacingBuilder-$VERSION-Linux-x86_64.AppImage --cli --rom YOUR_ROM.z64 --dsrom YOUR_DS_ROM.nds --dest FOLDER\` (with \`--target android-arm64\` or \`android-x86_64\` for the .apk, \`linux-x86_64\` or \`linux-arm64\` for a processor by name). Where the system cannot mount AppImages, add \`--appimage-extract-and-run\` first.

### What it needs
Both of these:

| Your dump | MD5 |
|---|---|
| The No-Intro ROM of Diddy Kong Racing (USA) (En,Fr), \`.z64\` (the same dump as \`.v64\` or \`.n64\` is accepted) | \`4f0e07f0eeac7e5d7ce3a75461888d03\` |
| The ROM of Diddy Kong Racing DS (USA), \`.nds\` (a trimmed one is accepted) | \`46dbee8efb7cb1b1bd7b62c83b5a9e06\` |

Other versions of the cartridges are not supported.

### What it makes
- **Mac** (macOS 12 or later): \`Diddy Kong Racing.app\`.
- **iPhone and iPad** (iOS 15 or later): \`Diddy Kong Racing.ipa\`. When your Mac has Xcode signing (a development certificate with a provisioning profile for it), it is signed with it, ready to install from Xcode (Devices and Simulators) or Apple Configurator. Otherwise the builder says so and the .ipa is unsigned, for you to sign and install with a tool such as AltStore or Sideloadly. On the device it is called DKR.
- **Android** (8 or later, with Vulkan), whatever the builder runs on: \`Diddy Kong Racing.apk\` for 64-bit ARM, which nearly every phone and tablet has, or \`Diddy Kong Racing (x86).apk\` for a 64-bit Intel or AMD processor. Copy it to the phone or tablet and open it there. It is signed with a key of your own, made the first time and kept on your computer, so a later build from the same computer installs over it and keeps your saves. On the device it is called DKR.
- **Windows** (10 or later, 64-bit, Direct3D 12 or 11): a folder, \`Diddy Kong Racing\`, with \`diddykongracing.exe\` in it.
- **Linux** (x86-64 with glibc 2.31 or later, or 64-bit ARM with glibc 2.35 or later; Vulkan): a folder, \`Diddy Kong Racing\`, with \`diddykongracing\` in it. The one for the other processor than the builder's has that in its name. Add to Applications puts it in your desktop's menu, where Steam's Add a Non-Steam Game finds it.

### The game
- Races at a true 60 Hz, pictures at your display's refresh rate and in your window's own pixels, in a window of any shape.
- More from the DS game: Tiny Kong, Dixie Kong, Taj and Wizpig as racers, its four own tracks with their music, its richer shapes of the other tracks, of all boss courses but one and of the island, and its opening film. Each of the four tracks is unlocked by completing a world of the adventure; in network games all characters and tracks are there from the start. How the karts drive, the camera and the menus are the N64 game's.
- One to four players with game controllers, or two with one at the keyboard; the pause menu changes the keys and buttons of each player. On phones and tablets, touch controls.
- Network games for two to four players on one local network, on any mix of the five systems.
- Nearby play: phones and tablets close to each other need no network. They play by direct Wi-Fi, Apple's with each other and Android (10 or later) with each other, and by Bluetooth in any mix.
- In a network or nearby game everybody needs this same version.
- Saves are kept apart from the build, so building again keeps them: \`~/Library/Application Support/Diddy Kong Racing\` on the Mac, \`%APPDATA%\\Diddy Kong Racing\` on Windows, \`~/.local/share/Diddy Kong Racing\` on Linux, and with the app on phones, where deleting the app deletes them.

Source: [builder/](https://github.com/jeff-strutb/diddykongracing/tree/$REV/builder), [native/](https://github.com/jeff-strutb/diddykongracing/tree/$REV/native).
EOF

if [ $DRY = 1 ]; then
    cat "$NOTES"
    ls -la "$MAC" "$WIN" "$LINUX" "$LINUX_ARM"
    rm -f "$NOTES"
    exit 0
fi
if gh release view "$TAG" >/dev/null 2>&1; then
    # the same version again: its tag moves to the source these files are from
    git tag -f "$TAG" "$REV" >/dev/null
    git push -q -f origin "refs/tags/$TAG"
    gh release upload "$TAG" "$MAC" "$WIN" "$LINUX" "$LINUX_ARM" --clobber
    gh release edit "$TAG" --notes-file "$NOTES"
else
    gh release create "$TAG" "$MAC" "$WIN" "$LINUX" "$LINUX_ARM" --target "$REV" --title "Diddy Kong Racing Builder $VERSION" --notes-file "$NOTES"
fi
rm -f "$NOTES"
gh release view "$TAG" --json url -q .url
