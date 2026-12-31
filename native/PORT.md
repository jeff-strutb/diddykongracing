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
   those of Diddy Kong Racing DS (USA), whose code is decompiled in `../src/ds`, and this repository
   are sources: no other decompilation or port of either game is read.

## Where things are

| | |
|---|---|
| `include/` | `game.h` (includes the rest), `types.h`, `gbi.h` (drawing commands), `files.h` (the pack's kinds, `packFile`, `packCopy`), `machine.h` (what the game asks of the platform), `tick.h` (60 ticks a second), `functions.h` (generated: one prototype of every function), and a header for each subject |
| `src/` | the game |
| `convert/` | the converter: cartridge data to native records, when the game is built; `ds.c` reads the DS cartridge, `dsshape.c` its tracks' shapes; `dstrack.c` makes levels of its own tracks, `dslevels.c` puts its shape on the levels both games have, `dsways.c` leads animals, scenes and views through it, `dstunes.c` takes its tunes and voices, `dsmodel.c` reads its models and how they move, `dsracers.c` makes the racers only it has and puts its bodywork on every vehicle, `dsportraits.c` draws their portraits, `dsfilm.c` makes the film its story begins with |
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

**Split screen.** Every view is drawn as one player's is (`viewDraw`, tracks/trackdraw.c), the camera beside the
track with three players too. Not used are the console's cuts for more players: scenery that is removed, the sky of
two colours, still water, no weather and no flare, shadows and particles for few or none, the nearer distances for simpler
models and for hiding, light that does not go with the camera. The camera's distance, the race display, the number of
computers and the sound by the number of players are the game's and stay. The display list is read when the tick is
over, so what depends on the camera has a place of its own for each view until then:
- the waves' vertices (`WAVE_BUFFER`) and how they fade at the edge;
- the weather's values and flakes, and the rain's sheets (`WEATHER_VIEWS`): a weather zone changes only the view whose
  player is in it. Sound, thunder and what the views share move on once a tick, with the first view;
- models that are lit or mirror by the camera (`modelOwnLight`, objects/objectdraw.c): copies in the tick's buffers;
- the size of the arrow over a computer's racer (`positionArrowInView`).
A key (`gxKey`) of such a thing has the view in it. What is made once for all views goes by the nearest of their
cameras (`cameraNearest`).

**The end, on the Mac.** The window leaves full screen and is closed before the program ends (`host_window_close`,
host/macos). The system takes a full screen window's space down after the window has left it. When it had to do that for
a program that was already gone, its window server could stop, and the whole Mac's picture with it.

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

**Where the pack is.** Inside the program (`ROMDATA=embed`, what `package_*.sh` make), or beside it as `dkrdata.bin`
(`ROMDATA=file`): in a macOS or iOS app's resources, in the folder of the Windows and Linux programs, in the assets of an
Android package, read where it lies.

**A release** (`ROMDATA=ask`, `RELEASE=1 package_*.sh`, [release/](../release/README.md)) has no data. The first time it is started it
asks for the player's two ROMs, before the game's window opens, and makes a data folder (`setup/setup.h` says where and what is in it;
each host has the screens, `setup_*`). It converts in its own process, once (`dkr_convert_here`): the converter normally learns which words of
the pack are pointers by running twice at two places in memory, and here it is told. `tools/sites.py` puts their places, the
pack's size and its MD5 into the program, and none of its data. The result must have that MD5, so every player has the same pack, byte for byte.
The MD5 also stands in the folder's `setup.txt`: a version whose pack is another converts again from the parts of the two ROMs that the folder keeps.
A release starts no other program: `--convert` and what it needs are left out of it (`DKR_FIRST_LAUNCH`), and SDL's calls for it are
answered in `setup_windows.c` and `setup_linux.c`.

**Memory.** `memAlloc(size_t, colour)` and its kind give zeroed host memory aligned to 16. Sizes are
`sizeof`, never the console's numbers. What trails a record (`(u8 *) obj + sizeof(Object)`) is laid out
with each part aligned to 16. Buffers are larger than the console's: nothing is left out for want of room.

**Pictures.** `const DkrImage *`; a `Texture` binds its image with `cmd`.

**Matrices.** `Mtx` and `MtxF` are both 4 by 4 floats, `m[3]` the place.

## From the DS game

With the ROM of Diddy Kong Racing DS (USA) too (`DKR_DSROM`, else `../orig/ds/dkrds.nds`) the build takes from
that game what it has more of or has better: four racers, the bodywork its shop sells on every vehicle, its four own
tracks with their music, the shapes of the levels both games have, and the film its story begins with. Without it the
game is made without them, and is the same otherwise: every tick, picture and sound. How the ten racers of
the N64 game drive, the camera, the menus and the adventure are the N64 game's. Taj's shop and the speed it sells are not taken, and his tent is left out of the island (`TentRemove`).

**The racers** (`racers.h`, `convert/dsracers.c`, `src/menus/roster.c`): Tiny, Dixie, Taj and Wizpig, numbers 10 to 13
behind the N64 game's ten.
- Tiny and Dixie are open from the start. Taj comes when the first adventure is won and Wizpig when the second is, each by
  the last race against Wizpig, in space, as in the DS game (`newcomersOpen`, `rosterAdventureWon`). It holds for all save
  files, as Drumstick and T.T. do: Taj by the setting that opens the second adventure, Wizpig by a bit the cartridge leaves
  free (`SETTING_ADVENTURE_TWO`), which a save file with a second adventure won before sets too (`rosterFromSaves`).
  A build without the DS cartridge keeps both as well. Erasing the bonuses closes them. The computer draws its racers from those who are open.
- In a network game all characters and all tracks are open, whatever was won on that machine (`everybodyIsOpen`, `bonusTrackIsOpen`).
- Each stands and dances on Player Select, and has its own voice, portrait and colour on the map. Tiny and Dixie have a
  car, a hovercraft and a plane, with the driver's moves in the car (steering, looking back, boost, being hit, an item).
- With a player at the wheel Tiny and Dixie drive as in the DS game: see "The driving of the four" below.
- Saves have none of the console's sizes. `adventures`, `settings` and `times` are files of their own with every value at
  its full size (`src/saves/savefile.c`), the times for every track with every vehicle. A Controller Pak is a file too,
  `pak-1` to `pak-4`, with 16 notes as large as they need to be (`platform/os/io.c`), and its ghost file holds a ghost for
  every track with every vehicle (`src/saves/ghostfile.c`). `eeprom`, `ds-times` and `controller-pak-N.mpk`, from before
  or from a real console, are read where the new file is missing, and never written. A pak's files in the cartridge's
  forms still load.
- Taj and Wizpig have no vehicle to choose, before a race in the tracks mode (`trackSetUpVehicles`) as in the network lobby.
  Alone one goes on to the choice of the time trial at once; with several players only the others choose. The computer racers
  then have the track's usual vehicle. The records and ghosts of the two are a plane's (`menuRecordVehicle`).
- On Player Select all four are the DS game's models with its dances (`SelectMake`). In a race Taj and Wizpig are the N64
  game's own large models (`bigracer.h`, `src/objects/bigracer.c`; `BigMake`):
  Taj on the carpet of his challenges, Wizpig as he runs in the first race against him. They
  move as a plane (`characterVehicle`), by `planeUpdate`, also in the hands of the computer. Wizpig runs near the ground
  and flies over it, and always over water and lava (`IsLiquid`), with the boss's animations for both and for what is
  between them. He is 110 high, as the lowest tunnel of all tracks is 120 (level 20), and Taj 65. Under a ceiling they go as low as their heads need (`KeepUnder`), but
  not in a loop. The camera is a plane's, farther off and higher (`bigRacerCamera`), also in loops and after the finish;
  shield and magnet are as large as they are. They have no engine: Wizpig has the boss's steps and Taj is silent, as
  in his challenges. Doors and bridges that keep a vehicle out let them through, for they cannot take another.
- What the N64 game knows of a racer by number, and has no more than ten of, is taken from the one it is like (`NEW_LIKE`,
  `characterLike`): Tiny and Dixie as Diddy, Taj and Wizpig as Krunch, the ones that have their speeds in the DS game's own
  table. The computer's racers go by it, and the sounds of the engines. Ask `roster.c` for what belongs to a racer, and
  never a table of ten by its number.
- Their models are objects of the N64 game's kind: the drivers' bones are worked out into places of the vertices, `FINER`
  keys to one of the N64 game's. The numbers of the objects are free ones of the cartridge (`OBJECT_NEW_RACERS`).
- Player Select stands in two rows of seven (`SELECT_BACK_ROW`, `SELECT_FRONT_ROW`). Drumstick, T.T., Taj and
  Wizpig have their places in them and come when they are won; until then the others close up. The scene has a set of
  animations for each lot of characters that can be open, twelve in all (`conv_select_places`, `rosterScene`). The signs with the players' numbers and
  the taps follow.
- The choice of an adventure or the tracks comes before Player Select, in every build (`selectOpenGame`, `selectOpen`); the
  cartridge has it behind. For an adventure only the N64 game's racers can be chosen and race, in the scene as the
  cartridge has it (`ObjectMap.adventure`), and no more players can join than an adventure takes.
- The portraits (`convert/dsportraits.c`) are that cartridge's own drawn ones, in the frame and as large as the N64
  game's.
- The voices (`conv_dsvoices` in `convert/dstunes.c`) are at the end of the table of sounds, seven to a racer.
- A ghost keeps its racer's number. A build without the DS cartridge shows a new racer's ghost as the one it is like.

**The driving of the four** (`src/racing/ds`, `dsdrive.h`, `convert/dsdrive.c`). The DS game's own program for a car, a
hovercraft and a plane, written again in C from `../src/ds` with that console's arithmetic: but for the steering every
number is the one the cartridge's program works out from the same start. Its tables are read from the cartridge (`PACK_DS_DRIVE`), without the
upgrades of Taj's shop.
- `dsDriverTakes` says when: a player's racer, on every level, but not Taj or Wizpig, who are planes of the N64 game. In a loop, at a door, held by something, after the finish
  and when it is the computer's it goes the N64 game's way, and is set down anew afterwards.
- That game makes a frame every second tick. `dsdriver.c` hands it the pad, the hits and the pushes, and takes back the
  place, the angles and what the wheels stand on, by which the N64 game's camera, sounds, flames and dust go. What is
  seen, the driver's arms, the front wheels and the fan too, goes halfway in the tick between (`DsPose`).
- They steer as the N64 game's racers do. That game's cross knows only all the way to a side; here the stick steers as far
  as it is held, and the steering, a plane's lean, turn and dip, and the car's body follow it by the shares of the way the
  N64 game takes in a frame (`FOLLOW_SIDE`, `FOLLOW_DOWN`, `FOLLOW_LEAN`, `BODY_MOST`). How far a racer turns with the stick
  at its end is his own number of that game's: `steerSlow` and `steerFast` of a car, at rest and at speed, `hoverTurnMost`,
  `planeTurnRate`, as the N64 game has a number for each of its ten. Not so Taj and Wizpig (`HeavyTurns`, `convert/dsdrive.c`):
  there their cars turn at full speed as at rest, and their hovercraft and planes as the lightest racers', so that a key
  held turned the two heaviest sharper than anybody and a slide was of no use. Their cars' `steerFast` is a sixteenth of
  `steerSlow`, as all the others' is, and their planes' is Krunch's. Every hovercraft of that game turns its nose far faster
  than one here, Krunch's too, so theirs turn at most as Krunch's does here (`HOVER_TURN`); hops still bring them round a bend. In a drift the stick goes evenly between what that
  game does with it to the one side, left alone and to the other. Of the N64 game too: the brake turns a car further, and
  the stick held back a hovercraft, which then has less push. With nobody steering every number is still that program's.
- One unit here is 64 there, and a velocity 2048. The heading there is this one with the other sign.
- The ground is a `DsGround` for each shape (`PACK_DS_GROUND`): the DS tracks' own faces, flags and lids as they stand, and
  the faces of the N64 game's levels in the same form (`conv_dsground_like`).
- A zipper with a way of its own holds a racer that comes at it from aside until it has turned there, as in that game.
- The camera is the N64 game's for everybody. What turns it with a hovercraft is part of the N64 game's driving, so
  `hoverTurnCamera` does that for these.

**The bodywork.** The parts that game sells for a car, a hovercraft and a plane are on every racer's, in the yellow and red
they have there before anybody paints them. They are only seen: speed, handling and weight stay what they are.
"Karts" in the pause menu says whether they are there: Restored, or Original for the N64 game's own vehicles, and for Tiny and
Dixie those the DS game has before anything is bought. A vehicle's model has both: the converter marks the batches that only one
of the two has (`MODEL_BATCH_RESTORED`, `MODEL_BATCH_ORIGINAL`), and `gxKarts` in the list has the drawer leave them out as it
runs it. So a change is seen at once, in the paused picture too, no tick knows of it, and each player of a network game has his
own.

**Its own tracks** (`convert/dstrack.c`): Thunder Cove, Meandering Mount, Splashdown Pass and Strangled Shrine.
- Each is made an ordinary level: the shape, the pictures, the ground, and an object map with the checkpoints, the
  side ways, the starts, the balloons and the cameras (`sThings` says which object stands for which place). What the
  DS game has no value for is taken from a level of the N64 game (`TRACK_LIKE`, and `waves` in `sTracks`). New
  tracks go at the end of that list: saved times are found by a track's place in it.
- `LevelHeader.bonus` is the track's number from 1, and 0 for the N64 game's own levels. The track select shows these
  in a row of their own below the others, with the vehicles that game allows there and its usual one first
  (`TRACK_VEHICLES`). They have no balloons to win and are not raced in the adventure.
- The adventure opens them (`src/menus/bonustracks.c`), where the DS game sells them in its shop: Dino Domain the first, Snowflake
  Mountain the second, Sherbet Island the third, Dragon Forest the fourth. A world is complete when its boss is beaten the second
  time (`GameState.bosses`), for which all eight balloons are needed, as in the DS game (`progressWorldIsDone`). The track select
  shows a locked one darker, with the world to complete written over it (`trackLockDraw`), and does not let it be taken. In the next hub
  the player drives in, a line in the subtitles' window says what was unlocked (`bonusTracksTell`, `caption.c`), also with the
  subtitles off; then a bit of the settings keeps it for all save files (`SETTING_BONUS_TRACK`). A save file with worlds
  completed before counts too, and so does a first adventure that was won. Erasing the bonuses clears the bits.
- What kind of ground a face is comes from the kind that game gives its picture. Grass and sand throw dust there but slow no
  car on these tracks (`SURFACE_GRASS_ROAD`, `SURFACE_SAND_ROAD`). Its rock walls lean a little here and there, and the N64
  game would take that for ground: no wheel stands on them there, so here they push a car away level, and it never climbs
  them (`BATCH_CLIFF`, `cliffPush`).
- The fog, the sky with its size and turning, the picture behind it, the light and the sliding pictures are that game's
  (`LevelHeader.fogByTable`, `skyScale`).
- Their water rises and falls by that game's own small field of heights (`src/racing/ds/dswater.c`), and water is only where
  its triangles are (`LevelModel.ownWater`).
- What stands on them is as large, as near and as long gone as there, and swings, turns, floats and is pushed by its rules
  (`src/racing/ds/dsthings.c`).
- The flight to the start is that game's (`dsFlightUpdate` in `dscamera.c`) and ends in the N64 game's camera.
- That game's camera slides along walls, and these tracks have bends that need it. Here the N64 game's camera is placed
  as ever and then slides as that one does, by the same rule (`cameraKeepClear`, `dsCameraSlide`), on these tracks only.
- Of the DS shapes' pictures with holes (trees, vines, grass) each point that is there hides what is behind it, as on
  that console: their faces have `BATCH_BIT_4`, the N64 game's own flag for such pictures. Without it they would hide
  nothing, and what is far off would show on top of them wherever the blocks are not drawn from far to near.
- Their best times start with the DS cartridge's own.
- A level can have 64 checkpoints here (`CHECKPOINTS`): one of these tracks has more than the console's 60.

**The levels both games have** (`convert/dslevels.c`): the hubs, the tracks and the arenas in `sLevels`.
- Both games keep them at the same places and in the same lengths, so objects, checkpoints, cameras and the map stay
  the N64 game's. Of its shape stays what moves or changes colour (water, falls, belts, lamps, signs), what kind of
  ground one drives on, what one drives through, and the lid over a track. All moving water, and water that reaches far,
  is in blocks of its own on a grid over the level (`LevelHeader.waveWhole`, `src/tracks/wavegrid.c`), and water is only
  where its triangles are (`LevelModel.ownWater`).
- A picture there is the kind of ground this game has under most of it, so a car is as slow on grass and sand as before.
  Pictures that lie on fast and slow ground are chosen face by face (`KindUnder`), but for those that game calls road or
  grass: they are one kind everywhere. That game's own slowness is not used: there only grass slows a car, not sand.
- Some walls that are not seen stop only some vehicles: on the island the way behind the waterfall is shut to cars alone, and
  planes fly through others (Star City). The DS game marks them as the N64 game does, and they keep it (`dsshape_passed`).
- A foot of a walking dinosaur flattens a car, as in the DS game (`racerTrodden`), and there a hovercraft too, so also
  Tiny's and Dixie's. Everything else is pushed, as the N64 game does with all of them.
- That console reads the nearest point of a picture, this machine a mean of four, so at the end of a picture the other end
  would show as a stray line. Faces that stop there get a picture without it or stop a little earlier (`dsshape_borders`).
- An object keeps its height over the ground, and comes out of rock where the DS shape has some (`conv_dslevel_place`).
  A ring that speeds one up, in the air or on the water, needs room as wide as it is, and before and behind it: it moves to the
  nearest place where no wall cuts it (`RingFits`). What stood on faces that are not solid comes up to the new ground.
- What goes a way of its own must not go through that shape's rock (`convert/dsways.c`). The dinosaurs and pterodactyls
  take the DS game's ways, which has one for each of them; one that walks gets a key on the ground every 150 units
  (`sAnimals`). They keep the N64 game's looks and speed. The DS game has no such data for the flights round a track, the
  scenes and the ship: their keys are moved by about the least that leaves the way and the view free (`sMoved`,
  `sTurned`). Plants and fish that would be in the way or in rock have a new place (`sPlaced`), plants one where the DS
  game has a plant.
- Dino Domain has no roof there, so it gets the island's sky (`OPENED`).
- In Treasure Caves the N64 game's planes fly out through a gap in the walls that are not seen, which the DS game has
  closed, so there the N64 game's stay (`OWN_WALLS`).
- Whale Bay (level 8) keeps the N64 game's shape: the DS game's has another course. So does Tricky's mountain (levels 38, 46
  and 57): there the road leaves the N64 game's two thirds of the way up and reaches the top higher, by a way its
  checkpoints, his race and his scenes do not go. The other bosses race on the DS shapes.
- Bubbler's start line lies on the ground under the water, which is deeper there, so it is laid down on it (`LineLay`).
- Where the N64 game lets a shadow fall on a steep hill, it falls on that hill here (`GroundsMake`): the DS game calls all
  that wheels cannot stand on a wall.

**Where one can fall.** A shape of the DS game has no ground beside some roads (`LevelHeader.hasPits`). As in that game,
who falls below the whole track is put back on the last checkpoint passed (`racerPutBack`), once the race runs: before that
the planes of a boss's race wait beside the track and fall. The N64 game's own way of putting a racer on the start takes
the highest face over the place; with these shapes it is the highest one can touch (`racerPutAtLastCheckpoint`).

**The tunes** (`convert/dstunes.c`, `src/audio/tuneplayer.c`). A tune of the DS cartridge is a list of events and the
sounds it asks for (`Tune`, audio.h). They have the numbers after the N64 game's own, first one for each track, then the
film's, and `music.c` starts them, sets their volume and speeds them up as it does the others. The player follows the
rules of that console's sound program (its clock, envelopes, volumes and pitches). Every note has a voice of its own,
and the waves are read between their samples.

**The film** (`convert/dsfilm.c`, `film.h`, `src/menus/story.c`, its subtitles `caption.c`) runs when a new game begins, before Taj's welcome. That
console wrote what is said on its second screen; here it stands over the picture as subtitles, always, as there are no
voices. A, B or START ends it.

Two machines can play over the network only when both games were built alike, with the DS cartridge or without it
(`MachineNetBuild`).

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

## The network game

Two to four players on a local network, each with the whole screen. All of it is the game's own C over nine
calls of the platform (`machine.h`: `MachineNet...`; `host_udp_...`, `host_net_ifs` in `host.h`; one file for
Windows, one for all others).

| | |
|---|---|
| `src/menus/netmenu.c` | the menu: host or find a game, the lobby |
| `src/net/netsearch.c` | finds games: by broadcast, and by asking each address of the network, for a phone may not broadcast |
| `src/net/netgame.c` | who plays, what is sent and when, leaving and silence, the race's start and end, the clock |
| `src/net/netpacket.c` | the packets' bytes |
| `src/net/netrace.c` | the race: inputs, guesses, going back, the hashes, the smoothing of the others |
| `src/net/racestate.c`, `platform/os/sections.c` | the copy of the race's state |
| `src/net/netsound.c` | each sound once, however often its tick is run |
| `src/net/netoverlay.c` | the menu over a race that goes on, and who is waited for |
| `src/net/nettest.c` | the tests' player |

**Nearby play** (`host_near_...` in `host.h`, `MachineNearby...` in `machine.h`) is for phones that share no network. It is on unless it
is turned off in the network menu. `host/near/near.c` has the packets, for each system's radio: Bluetooth in `host/ios/near_ios.m` and
`Near.java`, direct Wi-Fi in `host/ios/direct_ios.m` and `Direct.java` (`host/android/java`, called through `near_android.c`).

- Bluetooth LE goes across: any iPhone and any Android phone from Android 10 on, either as host, without being paired. The host advertises a
  service in which the number of its L2CAP channel can be read; who looks for games opens that channel.
- Direct Wi-Fi goes within one family. Between Apple's devices it is the system's own link, through the Network framework. On
  Android it is Wi-Fi Direct: the host makes a network with a fixed name and password, the others come into it, and the
  ordinary sockets do the rest. The host's lobby shows both, for a computer or an iPhone that is to have more than Bluetooth.
- A link is one more address (240.0.0.0/8 and its number), so little of `src/net` knows of it. All ways are tried at once and the best is
  taken (`MachineNetRank`): a network, direct Wi-Fi, Bluetooth. A player who is in the lobby by Bluetooth goes on looking, and moves over when
  the host is heard by a better way (`wayHeard`). The other way is kept, and taken when the first falls silent, in a race too.
- Bluetooth loses nothing, so what is held up would hold up all that follows: `near.c` lets no more than six packets wait and drops
  the oldest.

**Only inputs are sent.** The same inputs from the same start give the same race on every machine (the random numbers
are the race's own, the C has `-fwrapv`, and floats are computed the same way everywhere), so nothing about a kart's
place ever crosses the network. Everybody sends his inputs to the host, who passes them on. A packet holds all inputs the other
side has not yet confirmed, so a lost one costs nothing.

**One's own input counts at once.** The others' are guessed to stay as they were. When one comes that is different, the
state is put back to the last tick for which all were right and the ticks since then are run again, unseen and
unheard, before the picture is drawn (`netRaceTick`). A machine goes at most `WINDOW` ticks ahead of what it knows
and then waits. What a correction moves another player's kart by is taken out of the picture over the next ticks: it is only
drawn so, never computed. Clients set their clock by the host's, by fractions of a millisecond a tick
(`MachineClockShift`), so that nobody runs ahead and is corrected more than the others.

**What goes back.** All of the game's variables and its memory, unless they are named in `tools/outside.txt` or marked
`OUTSIDE_RACE`: the picture's buffers, the menus, the sound, the files, the network itself. A new variable is therefore right by itself if
the race computes with it. Mark it if it belongs to the picture or to the machine: what one player sees or hears
differs from the others, and nothing the race computes may read it (`netRaceLocal`, not player 1, is who sits here).

**Different all the same.** Every 30 ticks the machines compare a hash of the random numbers and of all objects' places. If two machines differ the race ends for all and the lobby
says so. Two programs play together only if they are made from the same source and lay the pack's records out the same way
(`MachineNetBuild`: `tools/globals.py` writes both hashes).

**Computer racers.** The cartridge lets a computer racer that no camera sees slide along its path, without the
ground and without being hit. What a camera sees is not the same on every machine, so in a network game
`racerSeenInNetRace` (`racing/racerai.c`) decides it by the race's own state: a racer near any player, or before any
player's camera, is driven in full.

**Somebody is gone.** Who leaves, or is silent for four seconds, is driven by the computer from a tick on that the
host names. When the host is gone the game is over. The race ends when all players are through, or all racers but one.

Switches for tests, none of them needed to play:

| | |
|---|---|
| `DKR_NETPLAY=host:PLAYERS[:LEVEL[:RACES]]`, `join`, `menu` | goes into a network game by itself, or to its menu |
| `DKR_NETAUTO=1` | the player here is driven, towards the next checkpoint |
| `DKR_NETLAG=MS[,JITTER[,LOSS]]` | what arrives comes so much later, up to JITTER more, and LOSS in a hundred never |
| `DKR_NEARBY=only` | nothing is sent over the network, only over the links between phones |
| `DKR_NETGROUP=N` | several test games on one machine that do not see each other |
| `DKR_REALTIME=N` | a headless run by the clock, N times as fast |
| `DKR_NETHASH=FILE` | the hash of every tick that is certain, to compare two players' |
| `DKR_NETTEST=...`, `DKR_NETCHECK=1` | a race with made-up players in one program that goes back all the time (`nettest.c`) |
| `DKR_NETWORK=1` | the line on the title in a scripted run too |

A build with `-fsanitize=address` takes each piece of the race's memory from the host, which finds more faults, but a race cannot go back
so: the variables would be put back without what they point to. With `DKR_NETTEST` or `DKR_NETPLAY` (`menu` to play by hand) it uses the
stretch as every other build does, and has it watched piece by piece (`memStretchWatch`, `system/memory.c`). Any other network race stops
there with a message.

## The run

`platform/os` starts the game (`gameThread`) on a thread of its own. The display's thread draws the
pictures. The mixer has a third; it and the game's calls into the sound share its state under
`MachineSoundLock`. `diddykongracing --convert OUT` converts: `conv_textures`, `conv_models`,
`dkr_lift`, `conv_program`, `conv_objects`, `conv_tables`, `conv_sounds`, `conv_check`, then writes the pack. The build
runs it and links the game again with the pack inside.

`DKR_START=level[,players[,vehicle[,cutscene[,entrance]]]]` begins with that level (0 to 64, and 65 to 68
for the DS game's own tracks) instead of the company screens: races and challenges as in the tracks mode, all others as in an adventure. Left out:
one player, the level's usual vehicle, cutscene 100 (none), entrance 0. `DKR_START=film` begins with the DS
game's film.
`DKR_CHARACTERS=character[,...]` says who races, the players first, however the run begins, the network ones too (0 to 9,
and 10 to 13 for the DS game's: Tiny, Dixie, Taj, Wizpig).

`DKR_WAV=FILE` writes all the mixer makes to a WAV, 16 bits stereo at the game's own rate, headless too: by
the run's own time, so the same run makes the same file. `DKR_MUTE=1` keeps a run in a window silent; the
mixer runs as ever, only the host's sound is not opened.

**The music's voices.** The console had 24 voices for the tune and 16 for the jingle, and let a tune use fewer in most places (a limit
of 18 in most levels, which lets 19 sound). A note that found none was left out. Here a player makes more voices when it has none left
(`seqMapVoice`, `src/audio/seqvoice.c`), as its queue of events does, so no note is dropped and nothing sets a limit; the level's own
(`LevelHeader.voiceLimit`) is not used.
`tools/tunetest.sh [SECONDS [FIRST [LAST]]]` plays the tunes on a build with `HOST=null` and counts the notes that are asked for and those
that sound; it fails when one is dropped.

**The sound effects' voices.** The console let 8, 12 or 16 sound at once, by the number of players. One more cut off the oldest of no higher
priority, or waited when it was one that loops. Here each gets a voice at once, and more states are made when none is left (`soundNewState`,
`src/audio/soundplayer.c`), so the priorities in the cartridge's tables are not used. The game asks in many places whether a sound still
plays, and may draw a random number by the answer (`racerPlayVoice`): a race alone can therefore go differently from one with the limits,
as it did on the console by the sound's own clock. A race over the network does not ask the mixer (`netsound.c`). The places in the
world that sound (`soundPointAdd`, `audiolines.c`) and the sounds that wait (`soundPlayDelayed`) have no fixed number either, where the
console had 40 and 8. The places are the race's state, so more are made in a race's tick and never while it is only drawn. What
`netsound.c` keeps of a network race still has one, 96 sounds; no more than 33 were seen.

`DKR_TICKHASH=FILE` writes a line for each tick with hashes of all it draws, before any renderer has a part
in it: the same run must give the same file on every system.

**Game controllers.** Four places, by the order they were connected in, never by which was touched last: a
controller keeps its place until it is pulled, and one that comes takes the first free one. For three
seconds after one comes or goes the top left corner says whose is whose (`platform/os/si.c`,
`src/menus/padnames.c`); those there in the first two seconds are taken as they are.
`DKR_PADNAMES="S:NAME[,NAME...]"` lets it say these names from S seconds on, to look at it.

**Keys and the cross.** The console steers with its stick alone, which passes through all that lies between the middle and
the end. So while somebody is at the wheel (`touchDrives`) a key, or a controller's cross, moves the stick out in
`WAY_OUT` ticks and back in `WAY_BACK` (`stick_from_ways`, `platform/os/si.c`): a short press steers a little, a long one all the
way. The two numbers are of neither game; they were measured, as the quickest and evenest of those tried in the same races.
In menus and talks the stick is at its end at once, and scripts give it as it is.

**Touch.** `platform/os/touch.c` turns fingers into player 1's controller, `platform/gfx/touchpad.c` draws the
wheel, the pedals and the arrow, and `src/system/touchgame.c` says what the game is doing. A menu says as it draws
where its things are and what a tap on each does (`dkr_touch_pick`); the tap is played as that button, and in the same
tick `dkr_touch_picked` tells the menu's input which thing it is for, so that it puts its cursor there at once and the
rest of its logic is untouched. While there is touch the menus' lines are larger and further apart (`menuTouchText`,
`menuGrown`, `TOUCH_STEP`); a controller, a keyboard or a scripted run has the cartridge's layout. Text that names a
button goes through `dkr_touch_words`. The arrow is for menus that B leads out of, never for a race. All of it does nothing where there is
no touch. `DKR_TOUCH=SCALE` shows it on any system, SCALE pixels to a point, `DKR_SAFE=LEFT,TOP,RIGHT,BOTTOM` with it
takes so many points from the edges as a phone's camera does (the race display keeps clear of them: `hudSafe`), and `DKR_TOUCHES=FILE` plays fingers from
a file (its form: `os/touch.c`).

**Phones.** The host has the process's own `main` and runs the game's as `dkr_main`. On Android `environment.txt` in
the app's files may hold `NAME=VALUE` lines and `args ...` for the switches here. The game stands still while the app
is in the background, and the window it draws into may go and come back. On iPhone the game is heard with the silent
switch on too, beside the player's own music (`audio_session`, `host/ios/host_ios.m`).

**The pause menu.** `src/menus/pausescreen.c`, over anything: ESCAPE or VIEW opens it, in a race START too, in place of the
cartridge's (`pausemenu.c`, which a scripted run still has). While it is there no tick is run: the last frame's list is
drawn again with the menu over it (`pauseScreenRun`). A network game cannot wait: it goes on under the menu, with nothing
pressed. "Restart Race" and "Quit Race" are there where the cartridge's menu has such a line and could be opened
(`raceMayPause`, `pauseMenuHasWay`): the answer is the cartridge's own, and `raceUpdate` takes it from `pauseScreenAnswer`
in the next tick as if its menu had given it. In a network game only the host has "Quit Race", which takes everybody back to
the lobby (`netGameEndRace`); the others have "Leave Game" in its place, and the race goes on without them
(`netGameLeave`). All it draws with is loaded once at the start, so a race's memory is the same with it and without it. "Quit to
Title" closes whatever runs as it would close itself: a race in `raceUpdate`, a menu in `menuCloseOpen`, where a new menu
needs its line. The keys and buttons are `platform/os/si.c`'s, named by what they do; each of the four players has buttons
of his own, players 1 and 2 keys. A new one takes the place of the old, and what had it before gets the old one if it
would be left with none. ESCAPE and VIEW are the menu's and cannot be given away. They are in `keys.cfg`, full screen,
the counter and the karts in `display.cfg` (`settings.c`); a `keys.cfg` from before, with the console's names, is read and written anew.

`DKR_KEYS="RETRACE:WHAT[:LENGTH],..."` presses keys in a run that is not scripted, headless too: a key by its name in
`keys.cfg` or `ESCAPE`, a button of a player's made-up controller (`P2.LT`), or the pointer in the menus' 320 by 240
(`AT/X/Y`, `CLICK/X/Y`).

Extras, on top of the original: "Controls" in the options, which opens the pause menu, "Exit Game" and "Network Game" on
the title; a scripted run (`--script`) has none of them, nor the pause menu or the controllers' names. A button or a tap
ends the makers' names at the start (`logosSkip`), and another the title's first scene; not in a scripted run either.

### CRT display on macOS (Metal)

CRT is off by default. In the pause menu, choose **CRT Settings** with A.
Use the D-pad or left stick up/down to select a row and left/right to adjust
it. A toggles the effect on the first row. Adjusting a slider enables the live
preview. B returns to the pause menu. Changes persist between launches.

You can also open **View → CRT Settings…** (⌘,) to adjust curvature, scanlines, RGB mask and
vignette while playing. **Restore Default** disables the effect and sets those
sliders to 12%, 18%, 8% and 14%. Use **View → CRT Effect** (⌘K) to compare
with the original picture. macOS saves these preferences separately from game saves.

The single Metal pass takes inspiration from RetroArch's
[FakeLottes](https://github.com/libretro/slang-shaders/blob/master/crt/shaders/fakelottes.slang).
It applies a 240-line pattern to the full-resolution picture and fades it out at
small window sizes. The game's PNG captures and headless output stay unfiltered.
