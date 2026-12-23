

https://github.com/user-attachments/assets/659d7ab5-7b5d-4341-b21d-351ddbc6bb4f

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

https://github.com/user-attachments/assets/40968163-2c93-486e-b258-6695656b437e

[`native/`](native/PORT.md) is the whole game as a native 64-bit program: courses, menus, adventure, multiplayer,
saves and sound, in C ported by hand from the decompiled source. No processor instructions run, and there is no
imitated memory, display processor, sound processor or operating system. The game's own logic is the original's;
everything below is added round it.

| ![The title over a race through the village](docs/native/shots/title.png)<br>The title | ![The eight racers on player select](docs/native/shots/players.png)<br>Player select |
|---|---|
| ![Cars racing toward a dinosaur under a low sun](docs/native/shots/car.png)<br>By car: Fossil Canyon | ![Hovercraft crossing a lagoon](docs/native/shots/hovercraft.png)<br>By hovercraft: Crescent Island |
| ![Planes taking off past a windmill](docs/native/shots/plane.png)<br>By plane: Windmill Plains | ![Four hovercraft views in one window](docs/native/shots/four-players.png)<br>Four players |

The window's shape sets how much of the game is seen. This is 21:9:

![Fossil Canyon in a very wide window, seven racers in view](docs/native/shots/ultrawide.png)

*Pictures the native game drew on Metal, run without a window on December 22, 2026: 16:9 at 1280 x 720, the last at
2560 x 1080 and scaled down. The races were started at their course by a test entry to the same code.*

### What it adds

- **A true 60 Hz tick.** The original's races ran at 30 updates a second or fewer. Every count, decay and chance in
  the source was gone through so that the game keeps its pace at 60.
- **Pictures at the display's refresh rate.** Each is blended between the last two ticks. There is no other limit.
- **The window's own pixels.** Everything is drawn at the window's resolution, not at the console's.
- **Any window, any shape.** A wider or taller window shows more of the course. The race display moves out with the
  window's edges, for one to four players.
- **Controllers.** Up to four, in the order they were connected; each keeps its player until it is unplugged. When one
  comes or goes, the screen says whose is whose for three seconds. The keyboard is player 1, and player 2 while there
  is no second controller.
- **Every note and every sound.** The original let a tune sound 24 notes at once at the most, 19 in most levels, and left
  out those above that. It let 8 to 16 sound effects sound at once, by the number of players, and cut off or held up the
  others. Here each note and each sound gets a voice of its own.
- **Rumble and Controller Paks for everyone.** Each player has both at once, with nothing to swap.
- **A pause menu for everything,** in a race, on the title and in any menu (Escape, a controller's View, or Start in a
  race). It names each control by what it does and changes the keys and buttons of each of the four players by
  themselves, and it has Default Controls, Full Screen, an FPS counter, Quit to Title and Quit Game. In a race it also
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
- **macOS (Metal), Windows (Direct3D 12, or Direct3D 11 without it), Linux and Android (Vulkan), iPhone and iPad
  (Metal)** from one source.

### Not done

- **Testing by hand.** The game has been run and compared by machine, not played through. Taj's challenges, the trophy
  races, the silver coins and the ghost menu have not been tried in play.
- **Controllers and rumble** are written but have not been tried with a real controller.
- **Sound** has been checked in recordings, not yet through speakers.
- **Network games** have been run between programs on one computer, the iPhone Simulator and the Android emulator
  included, with lag and losses made up. They have not been tried over real Wi-Fi or between real devices. Nearby play
  has been run between two iPhone Simulators and over an imitated Bluetooth link, not yet between real phones; its Android
  part is built but has not been run. The network game's
  texts are in English only, and nobody can join while a race runs.
- **Platforms:** in a window it has run on macOS and Windows 11. On Ubuntu a race has been drawn on a graphics card without
  a window. iOS has been run in the Simulator and Android in the
  emulator. On an iPhone the game starts and runs; it has not been played through there, and not yet run on an Android
  device.
- **On the Android emulator** the edges of cut-out pictures (leaves, wheels, bananas) are hard, where the Mac draws them
  soft. Whether a real device does this is not known.
- **Known faults:** a black area can show at the left when the camera is inside a wall.
- **The Builder** has made every one of its games on macOS, Windows 11 and Ubuntu. The Mac, Windows and Linux ones were
  started, and the `.apk` in the Android emulator; the `.ipa` has not been installed on a device yet.

### Getting it: Diddy Kong Racing Builder

[Diddy Kong Racing Builder](builder/README.md) makes the game from your own ROM of Diddy Kong Racing (USA) in a few
seconds, with nothing else to install. Download it from the
[Releases page](https://github.com/jeff-strutb/diddykongracing/releases):

| The Builder on | makes the game for |
|---|---|
| macOS | the Mac, iPhone and iPad, Android |
| Windows | Windows, Android |
| Linux | Linux, Android |

It has none of the game's data in it. It takes the data from your ROM, and the ROM is not needed after that.

### Building it from source

The build takes the game's data from your own ROM of Diddy Kong Racing (USA) and puts it inside the program. The ROM is
not needed after that, and nothing made from it is ever committed.

```sh
native/package_app.sh --rom "your ROM.z64"        # build/native/macos-metal/Diddy Kong Racing.app
native/package_linux.sh --rom "your ROM.z64"      # build/native/linux-vulkan/Diddy Kong Racing/
native/package_windows.sh --rom "your ROM.z64"    # build/native/windows-d3d/Diddy Kong Racing/
native/package_ios.sh --rom "your ROM.z64"        # build/native/ios-metal/Diddy Kong Racing.app, for the Simulator
native/package_android.sh --rom "your ROM.z64"    # build/native/android-vulkan/DiddyKongRacing.apk
```

It needs `clang` and a Python 3 with `libclang` (set `PYTHON` to it). Windows is built with mingw-w64. Windows and Linux
also need SDL 3, and Linux built on another system a sysroot: both are looked for in
[Boss Rally's](https://github.com/jeff-strutb/brally) `tools/toolchains`, in a checkout beside this one, or where
`DKR_TOOLCHAINS` says; the `setup.sh` in its `linux` and `windows` folders makes them. The keys and the save folder are in the `README.txt` beside the Windows and Linux games.

iOS needs Xcode; `--device` builds for an iPhone or iPad, signed when `IOS_SIGN` and `IOS_PROFILE` name an identity and
a profile. Android needs the SDK (build-tools and a platform, 35 or later), the NDK and a Java runtime; the game runs on
Android 8 and later, 64-bit ARM.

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
