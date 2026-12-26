# main13: lots main-51 to main-54, main:02057B30 to 0205E490

346 functions: 329 byte exact, 17 the same in behaviour by `equiv.py` (all EQUAL, none THIN).

| File | Holds | Exact |
|---|---|---|
| `src/ds/racing/hudparts.cpp` | panels of the race display: racer, place, gauge, clock, item | 46 of 48 |
| `src/ds/racing/coursemap.cpp`, `include/ds/coursemap.h` | the map of the course, its markers and pictures | 55 of 57 |
| `src/ds/tracks/hextrack.cpp` | tracks drawn of six-sided pieces: cells, pieces, their picture | 26 of 28 |
| `src/ds/drawing/backdropinfo.cpp` | backgrounds by number | 2 of 3 |
| `src/ds/objects/factory.cpp` | `objectMake` and 141 constructors | 140 of 142 |
| `src/ds/objects/objectkinds.cpp` | small answers by kind, props and parts of films, tests of a place | 17 of 17 |
| `src/ds/system/downloadchild.cpp` | start without the card; the end when the radio fails | 4 of 4 |
| `src/ds/tracks/surfacefilters.cpp` | which surfaces count, one question for each caller | 4 of 12 |
| `src/ds/saves/savecheck.cpp` | the save chip as the game calls it, with the screens for its errors | 21 of 21 |
| `src/ds/objects/shockgate.cpp`, `src/ds/effects/shocksmoke.cpp` | the gate of kind 0xE6, the smoke of kind 0x159 | 8 of 8, 6 of 6 |

## Not exact
- `hudClockDraw`, `mapUpdateBackground`, `hexUnpackPieces`, `hexCanvasDrawPiece`, `ttMake`: other registers or stack places.
- `mapFit`: the ROM takes the signs of two values earlier. `walkerMake`: it builds the end of the array anew.
- `backdropFind`: it loads the address of the table twice. `hudClockMeasure`: it adds a place to a width and takes it off again.
- 8 of `surfacefilters.cpp`: `ands` in the ROM, `tst` in ours. Exact is `flags &= X; if (flags) flags = TRUE; return flags;`.

## Structures
`CourseMap` 184, `MapMarker` 3C, `MapPicture` 18, `MapFit` 18, `BackdropInfo` 68, `HexCanvas` 220, `ShockGate` 318 (table
vt_0209D6BC), `ShockSmoke` F4 (vt_0209D700). The size and the parts of every object kind stand in `factory.cpp`.

## Facts for others
- `mapTurnAngle` does not take the result of its second wrap: an angle of a turn or more stays as it is. The game's mistake, kept.
- `saveFileUnpack` reads the size of a voice from memory it has just given back; `hexCanvasShrink` goes by the new width for both sides.
- Random numbers byte exact: an inline with `s64 most` that returns `(u32) ((s64) (r->x >> 32) * most >> 32)`; `MATH_Rand32`
  gives `mov r3, r1` where the ROM has `movs r3, 0`. See `shocksmoke.cpp`.
- `new X` is `made = objectNew(size); if (made != NULL) made = init(made); return made;`, not `made ? init(made) : NULL`.
- Constructors are named after the class's `Destroy`; a class renamed later wants its `...Make` renamed as well.

## Formats
- Backgrounds, 0209BC4C, 0x44 bytes each to id 0x5C: id, file of the palette, four layers of 0x10 (used, files of screen and tiles).
- A packed track: count, a byte, x and y of the first cell, then 3 bits for each piece, the way on from it; 85 pieces at most.
- Sizes of files on the save chip by kind 1 to 8: 220, 2EE0, 4FC, 4FC, 24, 800, 328, DC8. At most 6 of kinds 1 and 6, 30 of 4 and 5.
