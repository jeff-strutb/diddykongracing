# ov4: the cutscenes

Overlay 4 is the player of the 52 cutscenes (levels 0x90 to 0xBF and 0xCD to 0xD0). All of `src/ds/menus/`:

- `cutscene.cpp`: the base: making, unmaking, the frame, the row of clips with its fades, the lines, the list of files.
- `cutsceneactors.cpp`: parts of a clip that are no plain model: the player's racer, nothing, flickering models, a film.
- `cutsceneballoon.cpp` balloon won, race lost; `cutscenetitles.cpp` introduction and credits; `cutscenestory.cpp`,
  `cutscenekeys.cpp`, `cutsceneboss.cpp`, `cutsceneamulet.cpp`, `cutscenewizpig.cpp`, `cutscenetrophy.cpp`.

359 functions, 358 exact. Not exact: `cutscenePlay` (020E29F4), equal in behaviour: 22 halfwords, all from r6 and r7
changed between `button` and `clip`. Tried: order of declaration, set after the calls, an inline function.

## Structures (`include/ds/cutscene.h`)

- `Cutscene` 4B0 and the clip index at 4B0; table of 12 functions. Each cutscene is a class made from it and has a table
  `vtCutsceneNAME`, destroy, delete, update, a maker and a register function that runs when the overlay is loaded.
- `LevelMaker` 10: table with the one function that makes the level, links, `LevelInfo`. `func_020417D4` puts it on the list,
  `func_02041824(level)` finds it. `SceneView` A0 or 128 (both screens), `SceneClip` 94, `SceneButtons` 10, `SceneText`.
- Next to the maker lies its destructor link. The ROM loads that address twice, so it has two names: `...Statics` and `D_ov4_...`.

## Facts for others

- `func_0203F620(level)` sets the next scene. `func_020416B8`, `func_02041748` fade one screen in, `func_020416FC`, `func_0204178C` out,
  at the speed in `f1E`; `func_02041494` says that a fade is still running.
- `D_020D0C04` 1: save at the next change. `D_020D19F4`: boss race 1 first, 2 second, 3 against others. `D_020D19E4`: the scene is new.
  `D_020D19F0`: where the credits lead back to; `D_020D19FC`: the scene behind a trophy sign.
- The clip is worked out by a thread that runs until the next frame of the screen; `cutsceneFlip` puts it to sleep.
- An `enum` as loop counter leaves the test in front of the loop (`cmp r4, 0xd1 / bge`), with an `s32` it is gone. A field with an
  `enum` type is loaded again after a compare, where an `s32` is kept in its register.
- `nitro.h` has no `extern "C"`: included before the source's own `extern "C"` in a .cpp its names come out mangled ("no address for
  _Z..."). `cutscene.h` includes it inside its own.

## Formats

- `LevelInfo`, 14 bytes: s32 level, name of the `LEVEL_x.lev`, s16 music, 0, 0. For tracks the words from 10 on are s16 files of the
  sky, its part, the placed things, and at 20 the fog; for hubs s32 at C, 10, 14.
- Clips: s32 numbers of files, one row for each cutscene (`...Clips`). Lines: s16 numbers of texts (`...Lines`); -1 clears the box.
- `cutsceneStoryLineTimes`, `cutsceneBeforeSpaceLineTimes`: s32 frames a line stands before the next, -1 until the next clip.
- `creditsLines`: 228 s16: text, -1 empty line, -2 short gap (unused), -3 the three title cards.
- Placed thing with the key 0x29A: where the clips of a cutscene are laid on a track.
