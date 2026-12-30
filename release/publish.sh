#!/bin/sh
# release/publish.sh: build the downloads (build.sh) and publish them on the repository's Releases page as vVERSION
# (release/VERSION).
#
# The release is tagged at HEAD as it is when this starts, which must already be on GitHub. Running it
# again at the same version replaces that release's files.
#
# Usage: release/publish.sh [--dry-run] [--no-build]
#   --dry-run   the notes and the files, nothing published
#   --no-build  publish what is in build/release/dist, which must have been built from HEAD
#               (build.sh writes the commit to dist/REV): for files checked before the release
# It needs the Android key (android_key.sh, once), and Xcode signed in to the team's account, which notarizes the Mac's app.
set -e
cd "$(dirname "$0")/.."
DRY=0 BUILD=1
for a in "$@"; do
    case $a in
        --dry-run) DRY=1 ;;
        --no-build) BUILD=0 ;;
        *) echo "publish: unknown argument $a" >&2; exit 2 ;;
    esac
done
VERSION=$(cat release/VERSION)
TAG=v$VERSION
DIST=build/release/dist
NAME=DiddyKongRacing-$VERSION
set -- "$DIST/$NAME-macOS.zip" "$DIST/$NAME-Windows.zip" "$DIST/$NAME-Linux-x86_64.tar.gz" "$DIST/$NAME-Linux-arm64.tar.gz" \
    "$DIST/$NAME-iOS.ipa" "$DIST/$NAME-Android-arm64.apk" "$DIST/$NAME-Android-x86_64.apk"

if [ $DRY = 0 ] && [ -n "$(git status --porcelain -- release native)" ]; then
    echo "publish: release/ or native/ has uncommitted changes; commit them first" >&2
    exit 1
fi
REV=$(git rev-parse HEAD)          # the commit checked here is the one tagged, whatever lands meanwhile
if [ $DRY = 0 ]; then
    git fetch -q origin
    git merge-base --is-ancestor "$REV" origin/main || { echo "publish: HEAD is not on origin/main; push it first" >&2; exit 1; }
fi
if [ $BUILD = 1 ]; then
    CLEAN=1 NOTARIZE=1 REV=$REV VERSION=$VERSION release/build.sh
fi
if [ $DRY = 0 ]; then
    [ "$(cat $DIST/REV 2>/dev/null)" = "$REV" ] || { echo "publish: the files in $DIST are not built from HEAD ($REV); build them first" >&2; exit 1; }
    [ ! -f $DIST/NOT-READY ] || { echo "publish: not to be published:" >&2; cat $DIST/NOT-READY >&2; exit 1; }
    for f in "$@"; do [ -f "$f" ] || { echo "publish: no $f" >&2; exit 1; }; done
fi

NOTES=$(mktemp)
cat > "$NOTES" <<EOF
A native build of **Diddy Kong Racing** (Nintendo 64, 1997): the whole game as C, compiled for your device, with nothing emulated, and with more from **Diddy Kong Racing DS** (2007).

**New: boosts in the air and from balloons are as strong and as long as on the N64.** At 60 Hz a car's boost in the air stopped a little below the original's speed, and a balloon's boost ended a sixtieth of a second early.

**Since 1.5 your saves are in the game's own folder,** no longer in a folder of the system. The first start copies the saves you have; the old ones stay where they were.

The download is the finished game. The first time you start it, it asks for your own ROMs of both games, checks them by MD5 and makes its data from them in a few seconds. After that you can archive or remove the ROMs, and new versions do not ask for them again. The game's data is copyrighted, so it is not included.

**Updating on Windows and Linux:** unpack this over the folder you have, or start it once before you delete the old folder, so that it can copy your saves and data.

### Download
- **macOS** (12 or later, Apple silicon and Intel): \`$NAME-macOS.zip\`. Unzip it, move Diddy Kong Racing to Applications and open it. It is signed and notarized.
- **Windows** (10 or later, 64-bit, Direct3D 12 or 11): \`$NAME-Windows.zip\`. Unzip all of it and open \`diddykongracing.exe\`. It is not signed: if SmartScreen stops it, choose More info, then Run anyway.
- **Linux** (Vulkan; GTK 3 for the first launch): \`$NAME-Linux-x86_64.tar.gz\` for PCs and the Steam Deck (glibc 2.31 or later), \`$NAME-Linux-arm64.tar.gz\` for 64-bit ARM (glibc 2.35 or later). Unpack it and open \`diddykongracing\`. Add to Applications, at the end of the setup, puts it in your desktop's menu, where Steam's Add a Non-Steam Game finds it.
- **Android** (8 or later, with Vulkan): \`$NAME-Android-arm64.apk\` for nearly every phone and tablet, \`$NAME-Android-x86_64.apk\` for a 64-bit Intel or AMD processor. Copy it and the two ROMs to the device and open it there. It is called DKR.
- **iPhone and iPad** (iOS 15 or later): \`$NAME-iOS.ipa\`. It is unsigned: sign and install it with a tool such as AltStore or Sideloadly and your own Apple ID, and put the two ROMs in Files. It is called DKR. With a free Apple ID it has to be signed again every 7 days, which the tool does; the game's data and your saves stay as long as you use the same Apple ID and do not delete the app.

### If you have a game made by the Builder
- **Mac, Windows, Linux:** your saves are copied into the game's folder. The first launch asks for the ROMs once.
- **Android:** a game from the Builder was signed with a key of your own, so this one cannot be installed over it. Remove the old one first. **That deletes its saves.** Since 1.4, updates install over it and keep them.
- **iPhone and iPad:** signed with the same Apple ID and bundle identifier it installs over the old one and keeps the saves.

### What it needs
Both of these:

| Your dump | MD5 |
|---|---|
| The No-Intro ROM of Diddy Kong Racing (USA) (En,Fr), \`.z64\` (the same dump as \`.v64\` or \`.n64\` is accepted) | \`4f0e07f0eeac7e5d7ce3a75461888d03\` |
| The ROM of Diddy Kong Racing DS (USA), \`.nds\` (a trimmed one is accepted) | \`46dbee8efb7cb1b1bd7b62c83b5a9e06\` |

Other versions of the cartridges are not supported.

### The game
- Races at a true 60 Hz, pictures at your display's refresh rate and in your window's own pixels, in a window of any shape.
- More from the DS game: Tiny Kong, Dixie Kong, Taj and Wizpig as racers, its four own tracks with their music, its richer shapes of the other tracks, of all boss courses but one and of the island, and its opening film. Each of the four tracks is unlocked by completing a world of the adventure; in network games all characters and tracks are there from the start. How the karts drive, the camera and the menus are the N64 game's.
- Karts in the pause menu, at any time: Restored, with the bodywork from the DS game, or Original, as on the N64.
- One to four players with game controllers, or two with one at the keyboard; the pause menu changes the keys and buttons of each player. On phones and tablets, touch controls.
- Network games for two to four players on one local network, on any mix of the five systems.
- Nearby play: phones and tablets close to each other need no network. They play by direct Wi-Fi, Apple's with each other and Android (10 or later) with each other, and by Bluetooth in any mix.
- In a network or nearby game everybody needs this same version.
- Your saves are in the game's own folder: \`saves\` beside the game on Windows and Linux, \`Diddy Kong Racing Data\` beside the app on the Mac, and in the app on phones. Deleting that folder, or the app on a phone, deletes them.

Source: [native/](https://github.com/jeff-strutb/diddykongracing/tree/$REV/native).
EOF

if [ $DRY = 1 ]; then
    cat "$NOTES"
    ls -la "$@" || true
    [ ! -f $DIST/NOT-READY ] || { echo "not to be published yet:"; cat $DIST/NOT-READY; }
    rm -f "$NOTES"
    exit 0
fi
if gh release view "$TAG" >/dev/null 2>&1; then
    # the same version again: its tag moves to the source these files are from
    git tag -f "$TAG" "$REV" >/dev/null
    git push -q -f origin "refs/tags/$TAG"
    gh release upload "$TAG" "$@" --clobber
    gh release edit "$TAG" --notes-file "$NOTES"
else
    gh release create "$TAG" "$@" --target "$REV" --title "Diddy Kong Racing $VERSION" --notes-file "$NOTES"
fi
rm -f "$NOTES"
gh release view "$TAG" --json url -q .url
