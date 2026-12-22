# Diddy Kong Racing: the native port

The N64 game (USA), decompiled in `../src`, as a native 64-bit program. No part of the console is
emulated: there is no image of its memory, no model of its operating system, no display processor's
commands, no sound processor's lists. The game's own C runs on the host, on native records and
pointers, over a thin platform layer. Metal on the Mac, the iPhone and the iPad, Vulkan on Linux
and Android, Direct3D 12 on Windows with Direct3D 11 behind it.

1. **The original game first.** What it plays, draws and computes is what the cartridge does, seen
   at the window's own pixels, at the display's own rate, at 60 ticks a second.
2. **The player's own ROM, at build time.** Nothing derived from the cartridge is committed. The
   build converts it once into the game's native data (the pack). A built game needs no ROM and
   converts nothing when it runs.
3. **`../src`, `../include`, `../tools`, `../config` are never edited for the port.** `src/` here is
   a fork (`tools/fork.py`, `src/FORKED-FROM`), ported by hand. Only this cartridge's code and data,
   and this repository, are sources: no other decompilation or port of this game is read.

## Where things are

| | |
|---|---|
| `include/` | `game.h` (includes the rest), `types.h`, `gbi.h` (drawing commands), `files.h` (the pack's kinds, `packFile`, `packCopy`), `machine.h` (what the game asks of the platform), `tick.h` (60 ticks a second), `functions.h` (generated: one prototype of every function), and a header for each subject |
| `src/` | the game |
| `convert/` | the converter: cartridge data to native records, when the game is built |
| `platform/os` | the run, the pack, controllers, Controller Paks, saves |
| `platform/gfx` | the drawer: a tick's list kept, and run onto a renderer blended between two |
| `platform/render` | the renderers, behind `rdr.h` |
| `platform/audio` | sound out |
| `platform/host` | window, input, audio device, clock, files of each system; `apple/` is what macOS and iOS share, `desktop/` what the desktops do |
| `tools/` | `globals.py`, `check.sh`, `fork.py`, build tools |

Output goes to `../build/native/HOST-RENDER`.

## The tick, the picture and the window

**60 ticks a second.** The game runs one tick each 1/60 s with `updateRate` 1; the console ran a
frame with 2 (3 when late). Whatever is multiplied by `updateRate` is right already. Whatever is
done once a frame regardless of it, and every whole number that `updateRate` 1 would cut to
nothing, goes through `tick.h`. Every file is read for this, line by line: decays and smoothings
(`x *= 0.9f`, `x += (to - x) * 0.1f`, `x -= x >> 3`), counters (`timer--`), amounts added, chances
(`random(...) == 0`), things made or sampled each frame, `& 1` toggles, comparisons with
`updateRate`, `updateRate / 2`, `>> 1`. With `updateRate` 2 each must give exactly the game's own
value: `DKR_TICK=30` runs it so, to compare with the original.

**Drawing at the display's rate.** `MachineFrameDraw(list)` keeps the tick's list, whole: commands,
matrices, vertices, triangles. The display's thread draws pictures as fast as the screen takes them
(synchronised to its refresh, no other limit), each the newest list with its matrices, vertices,
rectangles, scissors and colours blended from the tick before. What belongs together is told by keys:

- `gxKey(pkt, owner, serial, part)` before a thing's matrices and vertices: `owner` a pointer that stays its
  own, `serial` a number that differs when the memory is used again for another thing (an object's
  is `Object.serial`, from the spawner), `part` which of its pieces, and which view times 256 in a
  split screen. Within a key, commands are paired in order. Pairs whose counts differ are not blended.
- `gxKey(pkt, NULL, 0, n)` before what has no owner (the course, the sky, a menu, the race display's
  elements: `n` one of each area's own numbers).
- `gxCut(pkt, 1)` before a view whose camera jumped (a cut, a warp, a level's first tick), `gxCut(pkt, 0)`
  after it. An object that was moved by a jump takes a new serial.

**The window's own pixels.** Pictures are drawn at the window's size in pixels, whatever its shape,
and follow it when it changes. There is no limit on either: no fixed or preferred ratio, no largest
size, no bars around a view of the world, no cap on how wide it sees (32:9, a tall sliver, three screens
side by side). The vertical field of view is the game's in a window of 4:3 or wider, the horizontal one
in a narrower one; the other follows from the shape. What decides whether something is seen (the level's
blocks, objects, particles, weather, the sky's and the water's extent, sprites at the edge) uses the
real view, so nothing is missing or pops up at the sides. The game counts in 320 by 240, in the window's middle; `MachineView`
says how much more the window shows. Views of the world fill it: `gxViewportWide`,
`gxScissorWide`, the projection's aspect and the culling widened to match (a narrower window sees more
above and below). Halves and quarters of a split screen likewise. Flat pictures keep their shape: menus
in the middle, their backgrounds, fades and bars out to the window's edges (a rectangle that covers the
320 across is drawn across the window, one that covers the 240 down likewise: the drawer does it).
The race display's elements go out to their side of their view (`hudAnchor`, menus/racehuddraw.c).
What scrolls its texture coordinates in the vertices' triangles draws them with `gxTrianglesTurning`, so that they are blended too.

## Data

**Variables.** Every variable the game declares `extern` and nobody defines is given a native object
by `tools/globals.py`, of the size and layout its declared type has on the host. If the cartridge has a
value for it (its address is below .bss, 0x800EBF60) the converter fills it (`platform/os/lift.c`):
numbers in the host's order, an address as a pointer to the object or function there.

- A record of **initialised** data keeps the cartridge's fields in their order and sizes. A pointer is
  declared as a pointer to what it points at. Do not add, drop or reorder its fields. `Mtx`, `Vertex`,
  `Triangle`, `Gfx`, `Vp` in such data are converted by type.
- A record of memory that starts out zero may be changed freely.
- All declarations of a variable agree in type and size, in every file. When you find that two do not,
  put one declaration in the subject's header and use it.
- A variable marked `CONVERTED` has no counterpart of its kind on the cartridge; it gets storage and
  `convert/` sets it. A new variable of the port's own is an ordinary definition in the file that owns it.
- A constant value from the cartridge is never typed into the source.

**Files.** `packFile(PACK_X, n)` is the native record, const and shared. `packCopy` gives a private copy
where play writes to it. The record's type is in the header of its subject, with a comment saying what
the pack holds. No file is read, unpacked, byte-swapped or relocated in play.

**Memory.** `memAlloc(size_t, colour)` and its kind give zeroed host memory aligned to 16. Sizes are
`sizeof`, never the console's numbers. What trails a record (`(u8 *) obj + sizeof(Object)`) is laid out
with each part aligned to 16. Buffers are larger than the console's: nothing is left out for want of room.

**Pictures.** `const DkrImage *`; a `Texture` binds its image with `cmd`.

**Matrices.** `Mtx` and `MtxF` are both 4 by 4 floats, `m[3]` the place.

## The C

gnu17, 64-bit little-endian, `-fwrapv`. `s32` is `int`. `tools/check.sh FILE...` says whether files
compile; it takes seconds.

- No pointer in a number, ever; no arithmetic on addresses as numbers. The compiler stops the plain
  cases, not a cast through `u64` or `uintptr_t`, which is as wrong.
- No prototype of a game function outside `functions.h`. After changing a signature or adding a function
  run `python3 tools/fork.py --protos` (safe while others do). A record it names must have a tag.
- Reading halves or bytes of a wider number through a cast pointer or a union gives the wrong half here.
- A variable read before it is set got what the console's registers held: work out what, or show it does
  not matter. Shifts by 32 or more used the low 5 bits. A float out of range made an integer: spell out
  what the console gave. An index past an array's end that landed in the next variable names it.
- The game is the USA one: what is for PAL or MPAL (`osTvType`) goes, with its variables. Checks of the
  cartridge, the boot chip and the RSP's memory answer as the genuine cartridge does, by being gone.
- What served only the console is taken out: caches, the scheduler, messages, segments, DMA, `unused`
  locals that shaped a stack frame, spin loops that kept time.
- Offsets in comments (`/* 0x1C */`) are the console's: take them out of a record whose layout changed.
  Padding that stands for a pointer is wrong here: declare the field.
- Comments stay as good as they were: plain statements of what the code does; correct what no longer holds.
  Text is plain: no names of tools, vendors or models, no long dashes.

## The run

`platform/os` starts the game (`gameThread`) on a thread of its own. The display's thread draws the
pictures. The mixer has a third; it and the game's calls into the sound share its state under
`MachineSoundLock`. `diddykongracing --convert OUT` converts: `conv_textures`, `conv_models`,
`dkr_lift`, `conv_program`, `conv_objects`, `conv_tables`, `conv_sounds`, `conv_check`, then writes the pack. The build
runs it and links the game again with the pack inside.

`DKR_START=level[,players[,vehicle[,cutscene[,entrance]]]]` begins with that level (0 to 64) instead of
the company screens: races and challenges as in the tracks mode, all others as in an adventure. Left out:
one player, the level's usual vehicle, cutscene 100 (none), entrance 0.

`DKR_WAV=FILE` writes all the mixer makes to a WAV, 16 bits stereo at the game's own rate, headless too: by
the run's own time, so the same run makes the same file. `DKR_MUTE=1` keeps a run in a window silent; the
mixer runs as ever, only the host's sound is not opened.

`DKR_TICKHASH=FILE` writes a line for each tick with hashes of all it draws, before any renderer has a part
in it: the same run must give the same file on every system.

**Game controllers.** Four places, by the order they were connected in, never by which was touched last: a
controller keeps its place until it is pulled, and one that comes takes the first free one. For three
seconds after one comes or goes the top left corner says whose is whose (`platform/os/si.c`,
`src/menus/padnames.c`); those there in the first two seconds are taken as they are.
`DKR_PADNAMES="S:NAME[,NAME...]"` lets it say these names from S seconds on, to look at it.

**Touch.** `platform/os/touch.c` turns fingers into player 1's controller, `platform/gfx/touchpad.c` draws the
wheel, the pedals and the arrow, and `src/system/touchgame.c` says what the game is doing. A menu says as it draws
where its things are and how far its cursor is from each (`dkr_touch.h`); a tap is then played as a controller would
do it, so a menu's own logic is untouched, and a new menu needs only those lines. Text that names a button goes through
`dkr_touch_words`. The arrow is for menus that B leads out of, never for a race. All of it does nothing where there is
no touch. `DKR_TOUCH=SCALE` shows it on any system, SCALE pixels to a point, `DKR_SAFE=LEFT,TOP,RIGHT,BOTTOM` with it
takes so many points from the edges as a phone's camera does (the race display keeps clear of them: `hudSafe`), and `DKR_TOUCHES=FILE` plays fingers from
a file (its form: `os/touch.c`).

**Phones.** The host has the process's own `main` and runs the game's as `dkr_main`. On Android `environment.txt` in
the app's files may hold `NAME=VALUE` lines and `args ...` for the switches here. The game stands still while the app
is in the background, and the window it draws into may go and come back.

Extras, on top of the original: "Keys and Pad" in the options and "Exit Game" in the pause menu and
the title's; a scripted run (`--script`) has neither,
nor the controllers' names.
