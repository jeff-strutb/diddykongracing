# The downloads

What is on the repository's Releases page: the finished game for each system, with none of the cartridges' data in it.
The first time it is started it asks for the player's own ROMs of both games, and makes its data from them. No program
is made on the player's machine, and the game starts no other program.

| download | for |
|---|---|
| `…-macOS.zip` | `Diddy Kong Racing.app`, Apple silicon and Intel, macOS 12 or later; signed with a Developer ID and notarized |
| `…-Windows.zip` | a folder with `diddykongracing.exe`, x64, Windows 10 or later |
| `…-Linux-x86_64.tar.gz` | a folder with `diddykongracing`, glibc 2.31 or later, and the Steam Deck |
| `…-Linux-arm64.tar.gz` | the same for 64-bit ARM, glibc 2.35 or later |
| `…-iOS.ipa` | iPhone and iPad, iOS 15 or later; unsigned, for the player to sign |
| `…-Android-arm64.apk` | nearly every phone and tablet, Android 8 or later with Vulkan |
| `…-Android-x86_64.apk` | the same for a 64-bit Intel or AMD processor |

## The first launch

1. The two ROMs. The MD5 expected of each is shown beside the file's own, and it goes on only when both are right:
   - the No-Intro dump of Diddy Kong Racing (USA) (En,Fr), `.z64` (the same dump as `.v64` or `.n64` is taken too),
     MD5 `4f0e07f0eeac7e5d7ce3a75461888d03`;
   - the dump of Diddy Kong Racing DS (USA), `.nds`, MD5 `46dbee8efb7cb1b1bd7b62c83b5a9e06` (one cut off after its
     last file, or with its secure area as the console sees it, is taken too: the rest is compared).
2. The data is made, in a few seconds.
3. It says that the ROMs can be archived or removed, and Play starts the game.

Every later start only looks whether the data is there. A new version that wants the data in another form makes it again
from what the data folder keeps, and asks for nothing.

| | the data | saves and settings |
|---|---|---|
| Windows, Linux | `data` beside the game | `saves` beside the game |
| macOS | `Diddy Kong Racing Data/data` beside the app | `Diddy Kong Racing Data/saves` beside the app |
| iPhone, iPad, Android | in the app's own storage, not in backups | in the app's own storage |

On the Mac they are beside the app and not in it: an update replaces the app with all that is in it, and a file written
into it breaks its signature.

- **A new version** unpacked over the old one, or an app put in place of the old one, finds both where they are. In another
  place it copies them from the copy played last, the first time it starts, if that is still there. Where that is stands in a note
  in the player's own folder of the system (`%APPDATA%` and `%LOCALAPPDATA%`, `~/.local/share`, `~/Library/Application Support`), which
  holds nothing else.
- **Saves from up to 1.4**, which were in that folder, are copied the first time, and stay there as they are.
- **Deleting the game's folder deletes the saves.**
- Where the game's folder cannot be written, the saves are played where they are, and new ones and the data go to the player's own folder.

How it works: `native/setup/setup.h`, `native/platform/host/desktop/savedir.c`.

## Making them

| path | what |
|---|---|
| `VERSION` | the version of the game |
| `build.sh` | builds the downloads into `build/release/dist/` |
| `android_key.sh` | makes the key of the Android releases, once |
| `publish.sh` | builds and publishes them as a GitHub release |
| `check_payload.py` | proves that they hold none of either cartridge's data |
| `check_starts.py` | proves that nothing in them can start another program |

```sh
release/build.sh                 # all, from HEAD; or name some: macos windows linux ios android
release/publish.sh --dry-run     # the release notes and the files, nothing published
release/publish.sh               # tag vVERSION at HEAD (already pushed) and publish
```

It runs on a Mac, and builds from a commit (`REV`, default HEAD) and not from the files being worked on (`REV=work`
tries those). The head of `build.sh` says what it needs, your own two ROMs among it.

Two things are asked of whoever publishes:
- **Notarization.** Xcode signed in to the team's account (Settings, Accounts), and `NOTARIZE=1`, which `publish.sh` sets by
  itself. `build.sh` sends the app through Xcode, so no password is kept for it.
- **The Android key.** Once: `release/android_key.sh`, which asks for a password, makes `~/dkr-android.keystore` and keeps
  the password in the keychain. Keep a copy of both somewhere else: an app is updated only by one with the same key.
  Neither belongs in the repository. (Another key: `ANDROID_KEYSTORE`, `ANDROID_KEY_ALIAS`, `ANDROID_KEY_PASS`.)

Without them the files are made all the same, `dist/NOT-READY` says what is missing, and `publish.sh` does not publish them.

The iPhone's app is not signed because a signature for other people's devices is the App Store's to give: a development
or ad hoc one names each device, and at most 100 of a kind in a year.

## Without a hand on it

`--rom FILE --dsrom FILE` names the ROMs beforehand, and `--go` sets up without a window and goes on to play.
`DKR_DATADIR` is another place for the data, `DKR_SAVEDIR` for the saves and `DKR_HOMEDIR` for the notes. `DKR_SNAPSHOT=1` makes the first launch's window go on by
itself with two good ROMs; on the Mac a folder's name there gets a picture of each page.
