# Diddy Kong Racing (N64) decompilation

## Bring your classic game to a new generation

**Jeffrey Wilbur, Strut B, LLC** ·
[retro@strutb.com](mailto:retro@strutb.com)

If you hold the rights to a classic game, I would love to help it live again. This repository shows what I do: I take
a shipped cartridge back to readable, commented source that compiles to the original's own bytes, prove that it behaves
exactly as the original did, and then run that source natively on today's hardware, with no emulation of any
processor. Here all but one of the game's 1,716 functions are byte exact, and Diddy Kong Racing Remastered is the whole
game, native on macOS, Windows, Linux, iOS and Android. From there a game can grow: modern frame rates, widescreen, and builds for
the platforms your players use, all without losing the game your players remember.

- **Preserve** it: source you own and can read, maintain and build on, recovered from the code that shipped, checked
  against the original at every step.
- **Remaster** it: modern frame rates, screens and controls, on the platforms your audience plays on today, with the
  feel of the original intact.
- **Reach new players**, and give your longtime fans the version they always pictured.

If you have a game you would like to see again, write to me at
[retro@strutb.com](mailto:retro@strutb.com).

## Diddy Kong Racing

A decompilation of *Diddy Kong Racing* for the Nintendo 64 (USA, `NDYE`) to C, with the parts that were
written in assembly as assembly. Every function of the game is written. Each one either compiles to
the ROM's own words or is checked by machine to do the same; the table says how much is which.

The native game, **Diddy Kong Racing Remastered**, is built from that C and runs on macOS, Windows, Linux, iOS and
Android with no emulation ([below](#the-native-game-diddy-kong-racing-remastered)).

*Diddy Kong Racing DS* is decompiled in the same repository ([below](#the-nintendo-ds-game)).

## License, and no claim to the game

**I claim no ownership whatsoever of the decompiled source code.** *Diddy Kong Racing*, its code and its assets belong
to its rights holders. The C and assembly in this repository are a reconstruction of their work, recovered so that they
compile back to the original bytes, and the native game's C is made from it. It is not mine to own, license or give
away, and nothing here says otherwise. No game data ships in this repository: every build starts from your own copy of
the cartridge.

This project exists for preservation and for love of this game, so that the racer Rare made for the Nintendo 64 in
1997 can still be read, studied, built and played long after the cartridges and hardware it shipped on are gone.

The work that is my own (the tools and the native game's platform code) is dedicated to the public domain under
[CC0 1.0 Universal](LICENSE). Anyone may use it for any purpose, with no permission or credit needed.

**Why CC0.** A preservation project should claim as little as possible. CC0 asserts nothing over the reconstructed
game, and it gives everything that is mine to the public domain, with a fallback licence for countries where copyright
cannot be waived outright. That fallback is why CC0 was chosen over the Unlicense, which has the same intent but no
fallback.

## The native game: Diddy Kong Racing Remastered

https://github.com/user-attachments/assets/97ecacbf-7ae4-4444-a23c-7f46cf115164

https://github.com/user-attachments/assets/78f17832-5938-48ff-9e14-bd0113f07c46

[`native/`](native/PORT.md) is the whole game as a native 64-bit program: courses, menus, adventure, multiplayer,
saves and sound, in C ported by hand from the decompiled source. No processor instructions run, and there is no
imitated memory, display processor, sound processor or operating system. The game's own logic is the original's;
everything below is added round it.

| ![The title over a race through the village](docs/native/shots/title.png)<br>The title | ![The eight racers on player select](docs/native/shots/players.png)<br>Player select |
|---|---|
| ![Cars racing toward a dinosaur under a low sun](docs/native/shots/car.png)<br>By car: Fossil Canyon | ![Hovercraft crossing a lagoon](docs/native/shots/hovercraft.png)<br>By hovercraft: Crescent Island |
| ![Planes taking off past a windmill](docs/native/shots/plane.png)<br>By plane: Windmill Plains | ![Four hovercraft views in one window](docs/native/shots/four-players.png)<br>Four players: Whale Bay |

The window's shape sets how much of the game is seen. This is 21:9:

![Fossil Canyon in a very wide window, seven racers in view](docs/native/shots/ultrawide.png)

*Pictures the native game drew on Metal, run without a window on December 22, 2026, the four players on December 26:
16:9 at 1280 x 720, the last at 2560 x 1080 and scaled down. The races were started at their course by a test entry
to the same code.*

### What it adds

- **A true 60 Hz tick.** The original's races ran at 30 updates a second or fewer. Every count, decay and chance in
  the source was gone through so that the game keeps its pace at 60.
- **Pictures at the display's refresh rate.** Each is blended between the last two ticks. There is no other limit.
- **The window's own pixels.** Everything is drawn at the window's resolution, not at the console's.
- **Any window, any shape.** A wider or taller window shows more of the course. The race display moves out with the
  window's edges, for one to four players.
- **Full quality in split screen.** With two or more players the original leaves out trees and other scenery, the sky's
  clouds, waves, snow, the sun's flare, dust and most shadows, and draws simpler racers and, with four, only half as far.
  Here each player's view has all that one player's has, and so has the T.T. camera with three.
- **Controllers.** Up to four, in the order they were connected; each keeps its player until it is unplugged. When one
  comes or goes, the screen says whose is whose for three seconds. The keyboard is player 1, and player 2 while there
  is no second controller.
- **Every note and every sound.** The original let a tune sound 24 notes at once at the most, 19 in most levels, and left
  out those above that. It let 8 to 16 sound effects sound at once, by the number of players, and cut off or held up the
  others. Here each note and each sound gets a voice of its own.
- **Rumble and Controller Paks for everyone.** Each player has both at once, with nothing to swap.
- **A pause menu for everything,** in a race, on the title and in any menu (Escape, a controller's View, or Start in a
  race). It names each control by what it does and changes the keys and buttons of each of the four players by
  themselves, and it has Default Controls, Full Screen, an FPS counter, Karts, Quit to Title and Quit Game. In a race it also
  has Restart Race and Quit Race, which goes back to the track select or, in the adventure, to the lobby. It takes
  the place of the original's pause menu.
- **Network games** for two to four players on one local network, on any mix of the five systems, each with the whole
  screen. One hosts and picks the track, the others find the game in a list, everybody picks a character in the lobby
  and says when they are ready, and after the race all are back there. The host can end a race early with Quit Race,
  which takes everybody back to the lobby, and the others can leave with Leave Game while the race goes on. Your own kart answers at once, whatever the network does: only the players'
  inputs are sent, every machine runs the same race, and a wrong guess about another player is corrected before the
  next picture. [How it works](native/PORT.md#the-network-game).
- **Nearby play** needs no network: phones and tablets close to each other also play by direct Wi-Fi, Apple's with each
  other and Android with each other, and by Bluetooth in any mix, without being paired (iOS 15, Android 10). The game
  tries all ways at once, takes the fastest, and changes over when one is lost.
- **Touch controls on phones and tablets.** In a race there are a steering wheel that is also the gas, a brake,
  slide and an item button; flying a plane, a joystick for every direction. Menus are swiped and tapped, and names are
  typed on the system's keyboard. [How it works](#touch-controls).
- **More from Diddy Kong Racing DS.** With your own ROM of that game as well, the build adds four racers, Tiny Kong, Dixie
  Kong, Taj and Wizpig, with their voices: they stand among the others on Player Select for the tracks. Tiny and Dixie have
  cars, hovercraft and planes. In a race Taj and Wizpig are the N64 game's own large characters and need no vehicle: Taj rides his
  flying carpet, and Wizpig runs on the ground and flies above it and over water and lava. Both handle like a plane on every track.
  Tiny and Dixie are there from the start, Taj joins when the first adventure is won and Wizpig when the second is, and
  Drumstick and T.T. join when they are won, as ever. It adds the four tracks only that game has, with their music, by car,
  hovercraft and plane: Thunder Cove, Meandering Mount, Splashdown Pass and Strangled Shrine, in a row of their own in
  the track select. Each is unlocked by completing a world of the adventure, that is by beating its boss the second time:
  Dino Domain opens Thunder Cove, Snowflake Mountain Meandering Mount, Sherbet Island Splashdown Pass and Dragon Forest
  Strangled Shrine. Until then the track select shows them with the world to complete, and a subtitle in the adventure says when
  one is unlocked. In network games all characters and tracks are there from the start. The other tracks and the island take the DS game's richer shapes, Future Fun Land's rebuilt ones and
  the courses of all bosses but Tricky too, every vehicle wears the bodywork that game sells
  (Karts in the pause menu changes between Restored, with it, and Original, without it, at any time),
  and a new game begins with its opening film, with subtitles. Tiny and Dixie
  drive as they do there and steer like the ten, by the stick, each turning as far as her numbers there say; how the ten drive, the camera and the menus stay the N64 game's. [How it works](native/PORT.md#from-the-ds-game).
- **macOS (Metal), Windows (Direct3D 12, or Direct3D 11 without it), Linux and Android (Vulkan), iPhone and iPad
  (Metal)** from one source.

### Getting it: Diddy Kong Racing Builder

[Diddy Kong Racing Builder](builder/README.md) makes the game from your own ROMs of Diddy Kong Racing (USA) and Diddy
Kong Racing DS (USA) in a few seconds, with nothing else to install. It needs both. Download it from the
[Releases page](https://github.com/jeff-strutb/diddykongracing/releases):

| The Builder on | makes the game for |
|---|---|
| macOS | the Mac, iPhone and iPad, Android |
| Windows | Windows, Android |
| Linux, x86-64 or ARM | Linux on either processor, Android |

Android is for 64-bit ARM, which nearly every phone and tablet has, or for x86-64; every Builder makes both.

It has none of the game's data in it. It takes the data from your ROMs, and they are not needed after that.

### Building it from source

The build takes the game's data from your own ROM of Diddy Kong Racing (USA) and puts it inside the program. The ROM is
not needed after that, and nothing made from it is ever committed.

```sh
native/package_app.sh --rom "your ROM.z64"        # build/native/macos-metal/Diddy Kong Racing.app
native/package_linux.sh --rom "your ROM.z64"      # build/native/linux-vulkan/Diddy Kong Racing/; --arch arm64 for ARM
native/package_windows.sh --rom "your ROM.z64"    # build/native/windows-d3d/Diddy Kong Racing/
native/package_ios.sh --rom "your ROM.z64"        # build/native/ios-metal/Diddy Kong Racing.app, for the Simulator
native/package_android.sh --rom "your ROM.z64"    # build/native/android-vulkan/DiddyKongRacing.apk; --arch x86_64 for x86-64
```

For what is taken from the DS game, set `DKR_DSROM` to your ROM of Diddy Kong Racing DS (USA) before any of these.
Without it the game is made without that; the Builder always asks for it.

It needs `clang` and a Python 3 with `libclang` (set `PYTHON` to it). Windows is built with mingw-w64. Windows and Linux
also need SDL 3, and Linux built on another system a sysroot: both are looked for in
[Boss Rally's](https://github.com/jeff-strutb/brally) `tools/toolchains`, in a checkout beside this one, or where
`DKR_TOOLCHAINS` says; the `setup.sh` in its `linux` and `windows` folders makes them. Linux on ARM has a sysroot of its own, Ubuntu 22.04's, where `DKR_ARM_SYSROOT` says, and builds its SDL 3 itself. The keys and the save folder are in the `README.txt` beside the Windows and Linux games.

iOS needs Xcode; `--device` builds for an iPhone or iPad, signed when `IOS_SIGN` and `IOS_PROFILE` name an identity and
a profile. Android needs the SDK (build-tools and a platform, 35 or later), the NDK and a Java runtime; the game runs on
Android 8 and later, 64-bit ARM or x86-64.

| | Controller | Keyboard, player 1 |
|---|---|---|
| Steer; in a plane dive and climb | left stick or cross | arrows |
| Accelerate; choose in a menu | A | X |
| Brake; with down held, reverse; back in a menu | X or B | Z |
| Use the item | LT or LB | C or Shift |
| Hop and slide | RT or RB | Space or E |
| Camera | Y, right stick up | W |
| Race display | right stick down or pressed in | S |
| Map | right stick right, or left stick pressed in | D |
| Pause, and start | Menu | Return |
| The pause menu, anywhere | View | Escape |

The pause menu changes all but the last line, for each player.

Keys and the cross steer as a stick does: tap for a little, hold for more.

#### Touch controls

| | |
|---|---|
| Start | TOUCH TO GO! lights up in the half second before GO: a touch anywhere then gives the boost, one too early loses it |
| Steer | a finger right of the pedals: a wheel comes up and turns under it, and the gas is held as long as it is down |
| Fly | the same finger is a joystick, for every direction |
| BRAKE | the red sign at the lower left. Held on after stopping it is reverse |
| Item | a balloon with the color of the one you carry, the item and how many you have on it; faded, you have none. On the island it is the horn |
| SLIDE | hop and slide; in a plane, ROLL |
| Pause | the sign with two bars at the upper right |
| Menus | tap what you want, or swipe; the arrow in the corner goes back, and so does GO BACK under every "OK?" |

The controls go away when a game controller or a keyboard is used, and come back at the next touch.

### Checks

- **Against the original.** The port, set to the original's 30 updates a second, was run in step with the ROM under
  random driving. Every object's position, speed and animation, the racers' state and the random numbers were compared
  on every frame.
  - One player: 102 course and vehicle pairs, 4,000 frames each. All the same but for the heading at the start of two
    boss courses, which the original reads from memory it never set when they are started directly.
  - Two to four players: 50 pairs, 2,000 frames each. All the same.
  - Left out: what follows the sound chip's clock, such as when a voice is played, and values too small to matter
    (below 1e-36).
- **Between systems.** The macOS, Windows and Linux builds gave the same drawing data and the same sound, tick for tick,
  in a run through the menus and in a four-player race. The Android build gave the Mac's in a scripted race.
- **Network games.** Whole races of two to four players with up to 130 ms of delay each way and up to 8% of all packets
  lost: the same state on every machine at every tick. The Windows build was compared with the Mac's in the same way on
  32 course and vehicle pairs, 2,500 ticks each. About 380,000 damaged or made-up packets did no harm to a host or a
  player.
- **The music.** Each of the 65 tunes was played for five minutes by the tunes' player and by the jingles': none of
  some 790,000 notes was left out. With the original's limits 26,000 were, most of them in one tune.
- **The sound effects.** 16 races of one to four players, driven by made-up inputs for 100 seconds each: no sound was cut
  off or held up. With the original's limits 1,413 were cut off, of some 7,650 played. The network races among them had the
  same state at every tick with the limits and without.
- **For bad memory use.** Every course was run in a build that checks each memory access and undefined operation.

How the port is made, and its switches for testing: [native/PORT.md](native/PORT.md).

## Progress

<!-- progress:start -->
Measured 2026-12-22 by `python3 tools/progress.py --write`.

| | Functions | Bytes | Share |
|---|---:|---:|---:|
| Game code (what is counted) | 1,716 | 815,440 |  |
| Written in C | 1,716 | 815,440 | 100.0% |
| **M1** certified: byte exact or behaviour exact | 1,715 | 815,360 | 100.0% |
| Byte exact | 1,715 | 812,568 | 99.6% |
| **M2** byte exact and fully symbolic | 1,714 | 812,488 | 99.6% |

| Area | Bytes | M1 | M2 |
|---|---:|---:|---:|
| objects | 185,792 | 100.0% | 98.5% |
| menus | 183,568 | 100.0% | 100.0% |
| racing | 124,848 | 100.0% | 100.0% |
| tracks | 87,608 | 100.0% | 100.0% |
| drawing | 67,444 | 100.0% | 100.0% |
| audio | 59,008 | 100.0% | 100.0% |
| system | 42,692 | 99.8% | 99.8% |
| effects | 38,736 | 100.0% | 100.0% |
| saves | 20,080 | 100.0% | 100.0% |
| math | 5,664 | 100.0% | 100.0% |
<!-- progress:end -->

The system library (257 functions, 66,096 bytes) is not counted.

## The Nintendo DS game

*Diddy Kong Racing DS* (USA, `AWDE`, 2007) is decompiled here too. It is a program of its own and not a port of the N64
code: C++ for another processor, more than 6,000 functions in a main program and overlays. Every function of the game is
written. The source is in [`src/ds`](src/ds), to the [same standard](docs/ds/STANDARD.md) as the N64 game's. Nintendo's
libraries are named and not counted, and there is no native game of it.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/ds/pictures/progress-dark.svg">
  <img alt="All functions are written and certified; the bar shows the share of bytes that is byte exact and the share that is behaviour exact" src="docs/ds/pictures/progress-light.svg" width="860">
</picture>

### How a function is certified

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/ds/pictures/proof-dark.svg">
  <img alt="The compiled C is compared with the ROM byte by byte; where it differs, both are run from the same states and must do the same" src="docs/ds/pictures/proof-light.svg" width="860">
</picture>

### What the game is made of

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/ds/pictures/areas-dark.svg">
  <img alt="Bytes of game code in each area, split into byte exact and behaviour exact; the table below has the numbers" src="docs/ds/pictures/areas-light.svg" width="860">
</picture>

### The numbers

<!-- progress-ds:start -->
Measured 2026-12-26 by `python3 tools/ds/progress.py --write`.

| | Functions | Bytes | Share |
|---|---:|---:|---:|
| Game code (what is counted) | 6,788 | 799,022 |  |
| Written in C | 6,788 | 799,022 | 100.0% |
| **M1** certified: byte exact or behaviour exact | 6,788 | 799,022 | 100.0% |
| Byte exact | 6,782 | 794,378 | 99.4% |
| **M2** byte exact and fully symbolic | 6,782 | 794,378 | 99.4% |

Of the byte exact functions 65 (6,374 bytes) are assembly; they count for M2 only with C beside them that behaves the same. 162 more (4,536 bytes) are the steps the compiler itself puts before a virtual function.

| Area | Bytes written | M1 | M2 |
|---|---:|---:|---:|
| menus | 223,342 | 100.0% | 99.7% |
| racing | 171,640 | 100.0% | 100.0% |
| objects | 166,066 | 100.0% | 99.9% |
| drawing | 52,404 | 100.0% | 100.0% |
| bosses | 39,388 | 100.0% | 100.0% |
| tracks | 34,522 | 100.0% | 89.4% |
| net | 28,122 | 100.0% | 100.0% |
| system | 22,912 | 100.0% | 100.0% |
| math | 18,850 | 100.0% | 100.0% |
| effects | 16,788 | 100.0% | 100.0% |
| audio | 12,828 | 100.0% | 98.6% |
| saves | 12,160 | 100.0% | 100.0% |
<!-- progress-ds:end -->

### Checking it yourself

```sh
tools/ds/setup.sh                    # take the DS ROM from your own copy and verify it
python3 tools/ds/grade.py            # compile every source, compare each function with the ROM
python3 tools/ds/equiv.py            # the behaviour check for what is not byte exact
python3 tools/ds/image.py            # lay it all over the ROM: 0 bytes may differ
python3 tools/ds/progress.py --write # M1 and M2, the table and the pictures above
```

It needs the CodeWarrior compiler for Nintendo DS, `mwccarm` 2.0 (and 1.2 for two files), and `wibo` to run it, in `tools/toolchains`. The kinds of
files on the cartridge are in [FORMATS.md](docs/ds/FORMATS.md).

6 functions are not byte exact. The behaviour check finds no difference in them; that is evidence from many runs and not a
proof (it finds 97% of planted errors). [docs/ds/handover/open.md](docs/ds/handover/open.md) says what is known.

## What is open

- 1 of the 1,716 functions does not compile to the ROM's own words yet: `objectCollidePair`. The behaviour
  check finds no difference in it and reached 99% of its code; that is evidence from many runs and not a
  proof (it finds 95% of planted errors). [docs/handover/open.md](docs/handover/open.md) says what is known.
- `programStart` is byte exact as assembly. Its C is not certified, as it sets the stack pointer, which C
  cannot say. It is the one function that M1 does not count (80 bytes, so M1 rounds to 100.0%).
- `python3 tools/equiv.py` runs the behaviour check and names what is not certified.

## What is worked out and not read

A byte-exact function has the ROM's instructions. Some of its C is still inferred, where the original
said something that left no instruction:

- 27 tests have nothing in them and are marked `a test that left no code`. The compiler's choice of
  registers shows that a value was read at that place; what was asked there is not known.
- Some functions hold a test around a message that the released game never prints. The ROM still has the
  texts of over 160 such messages; 100 of them are written in where they belong. The text is the ROM's,
  the test around it is worked out from the code ([testprint.h](include/testprint.h)).
- In `skyDrawPlane` a step of the sky's texture is worked out a second time for the four outer points; what
  the second one was for is not known.
- Names of functions, variables and fields are ours, except where a text in the ROM gives one. A name with
  `unread` or `Unread` in it is a value that is set and that nothing found reads.

## The standard

The game was compiled from C by Silicon Graphics' IDO 5.3 at `-O2 -mips1`. **M1** counts the functions
whose C is certified: it compiles to the ROM's own words, or a machine check that runs both from
the same states finds no difference in memory, calls or results. **M2** counts the ones that are byte
exact and fully named. See [docs/STANDARD.md](docs/STANDARD.md).

## Building the decompilation

```sh
./setup.sh                        # take the ROM from your own copy and verify it
python3 tools/grade.py            # compile every source, compare each function with the ROM
python3 tools/equiv.py            # the behaviour check for what is not byte exact
python3 tools/image.py            # lay it all over the ROM: 0 bytes may differ
python3 tools/progress.py --write # M1 and M2
```

Python 3 and a C compiler (`clang`) are all it needs besides IDO 5.3, which goes into
`tools/toolchains/ido53`. The ROM is not included.

## Docs

- [docs/STANDARD.md](docs/STANDARD.md): what counts and how it is proven
- [docs/WRITER.md](docs/WRITER.md): how each function is written
- [docs/HANDBOOK.md](docs/HANDBOOK.md): from the listing to the C, one rule per finding
- [docs/AREAS.md](docs/AREAS.md): how the program is divided
- [native/PORT.md](native/PORT.md): how the native game is made
- [docs/handover](docs/handover): what is known and what is open in each area
