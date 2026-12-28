# Diddy Kong Racing Builder

A native app for macOS, Windows and Linux that builds the native game (`native/`) from the player's own
copies of Diddy Kong Racing and Diddy Kong Racing DS. It needs both. Players download it from the repository's Releases page; nothing here ships
game data.

| The builder on | builds for |
|---|---|
| macOS | the Mac (`.app`), iPhone and iPad (`.ipa`), Android (`.apk`) |
| Windows | Windows (a folder), Android |
| Linux, x86-64 or ARM | Linux on either processor (a folder), Android |

Android is for 64-bit ARM or for x86-64, whatever the builder runs on.

1. What to build for.
2. The two ROMs and the folder to build into. The builder shows the MD5 it expects of each and the file's own, and
   builds only when both are right:
   - the No-Intro dump of Diddy Kong Racing (USA) (En,Fr), `.z64` (the same dump as `.v64` or `.n64` is taken too),
     MD5 `4f0e07f0eeac7e5d7ce3a75461888d03`;
   - the dump of Diddy Kong Racing DS (USA), `.nds`, MD5 `46dbee8efb7cb1b1bd7b62c83b5a9e06` (one cut off after its
     last file, or with its secure area as the console sees it, is taken too: the builder compares the rest).
3. The build: the code ships inside the builder; the data comes from the ROMs. It takes seconds.
4. The result, or the reason the build stopped.

## How it works

- **The payload** is the game as `native/package_*.sh` make it, built with `ROMDATA=file` and with
  `dkrdata.bin` left out: the plists, the manifest and the README files have one source.
- **The data** (`dkrdata.bin`) is made by the converter, the game itself built without a window, from the
  part of the N64 ROM that is data and from the DS ROM's files. The data does not depend on the system it is for (`native/link.sh` checks
  that), so the one converter for the builder's own system serves a phone as well. The N64 ROM's code is not
  used, but for the sum of its bytes, which one of the game's screens counts in.
- **Android** needs no SDK and no Java on the player's machine: `apk.c` puts the data into the ready-made
  package (`assets/dkrdata.bin`, stored and aligned, so the game reads it where it lies) and `sign.c` signs
  it (APK Signature Scheme v2, ECDSA P-256). The key is the player's own. It is made the first time and
  kept as `android-signing.key` in the builder's folder: `~/Library/Application Support/Diddy Kong Racing
  Builder`, `%APPDATA%\Diddy Kong Racing Builder` or `~/.local/share/Diddy Kong Racing Builder`. Android
  installs an update over an app only when both have the same key, so losing it means removing the app, and
  its saves, before the next install.
- **iPhone and iPad:** `ios_sign.sh` looks for the player's Xcode signing (a certificate with a profile for
  it) and signs with it. Without one the `.ipa` is unsigned, for a tool that signs it, and the builder says so.
- **The build** is made in a hidden folder beside its destination and moved into place when it is complete.
  An earlier build is replaced only when it has this builder's marker, `.dkr-builder` (`assets/dkr-builder.txt`
  in an `.apk`), and comes back when the new one cannot take its place. Saves are never in the build.

## Layout

| path | what |
|---|---|
| `VERSION` | the version of the builder and of the games it makes |
| `src/core/` | portable C: MD5, files and programs (`util.c`), the build (`build.c`), the Android package (`apk.c`) and its signature (`sign.c`) |
| `src/mac/` | the AppKit front end, its Info.plist, and `ios_sign.sh` |
| `src/win/` | the Win32 front end, its manifest and resources |
| `src/linux/` | the GTK 3 front end |
| `build.sh` | builds the four downloads into `build/builder/dist/` |
| `release.sh` | builds and publishes them as a GitHub release |
| `check_payload.py` | proves that the payload holds none of either cartridge's data |

## Building

```sh
builder/build.sh                 # all three, from HEAD; or name some: macos windows linux
builder/release.sh --dry-run     # the release notes and the files, nothing published
builder/release.sh               # tag vVERSION at HEAD (already pushed) and publish
```

It runs on a Mac, and builds from a commit (`REV`, default HEAD) and not from the files being worked on. The
head of `build.sh` says what it needs, your own ROM of the DS game among it (`DKR_DSROM`). The icon is `native/icon/`'s.

The macOS builder and game are universal (macOS 12 or later). Windows is x64 (10 or later). Linux is x86-64
with glibc 2.31 or later, or 64-bit ARM with glibc 2.35 or later.

## Without a hand on it

Every front end takes `--target`, `--dest DIR`, `--rom FILE`, `--dsrom FILE` and `--build`, which starts the build:

| | `--target` | when the build is done |
|---|---|---|
| macOS | `mac`, `ios`, `android-arm64`, `android-x86_64` | it quits, 0 on success |
| Windows | `windows`, `android-arm64`, `android-x86_64` | it quits, 0 on success, its result in `builder-result.txt` beside it |
| Linux | `linux-x86_64`, `linux-arm64`, `android-arm64`, `android-x86_64` | with `--cli` in place of `--build` there is no window: it prints what it does and exits, 0 on success |

`android` is `android-arm64`, and `linux` the processor the builder runs on. `RB_SNAPSHOT=DIR` makes the macOS app write each page it shows to DIR as a PNG.
