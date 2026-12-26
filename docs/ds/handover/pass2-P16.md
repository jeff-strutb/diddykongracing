# Second pass, group P16: track menu, friend codes and matches over the internet, boost meter, racer and walls, saves

347 functions in 14 sources, 332 byte exact (320 before). `equiv.py`: 332 EXACT, 14 EQUAL, 1 THIN (`trackScreenUpdate`), none DIVERGENT.

## Not exact, with the halfwords that differ
- `trackScreenUpdate` 2: `adds r1, r2, 4` stands before the store of `fresh`. 78% of it was run by equiv; the rest is compared by the listing only.
- `trackListShowTimes` 17: r6 and r7 swapped. `trackListScroll` 262: the ROM keeps the palette in r7 and the frame on the stack, ours the reverse.
- `trackListInit`, `trackListInit2` 13 each: registers of the inner counter and the zero. `trackListStart` 13: a table's address is loaded earlier.
- `boostMeterHit` 5: `adds r4, 0x20` comes later. `racerPutBack` 6: the ROM has four unused bytes of stack more.
- `racerHitWall` 11: the ROM works out roof and soft before it tests either. `racerRubWall` 5: place of the store `roof = 0`.
- `saveChipInit` 15, `saveJobNew` 7, `saveGameIn` 9: r1 and r2 swapped. `saveDirReadFile` 6: two places on the stack swapped.
- `saveKindIsNew` 5: order of two instructions and a load from another copy of the same value.

## Facts for others
- A value handed to an inline as `left ? -1 : 1` is hoisted out of the loop; a BOOL that the inline turns into -1 or 1 is not (`strangerOptionsUpdate`).
- A function of a C source that calls through the object's own table is exact with `#pragma cplusplus on`, a struct with one virtual function,
  and `off` after it (`trackListControl`).
- A constant of states must have the type pointer to member, not two words, where it is passed by value (`trackMenuBuild`).
- `voicerecorder.cpp` compares its states through `recorderStatesBlock`. Defining all its constants in the source, as pass2-P02 does, would be plainer;
  this was not tried.
- `TrackList` C8 is `u16 letters[3]`, one for each other saved game; 10 are the captions, 38 the plate.
- `SaveChip` 10 to 24: two pieces of memory that `saveChipFreeWork` gives back and that nothing in the group's sources takes.

## Corrections to older handovers
- ov2D, itcm1, main12: `boxIsInView`, `strangerOptionsUpdate` and the three compares of the recorder are exact now.
- `racerWorld.cpp` said of 581 "a wheel on the ground"; it counts wheels on water.

## Names for headers that are not mine
- frontscreen.h, MpScreen, f18, title; f1C, bottomText: so in `NetScreen` of netscreens.h, the same object; in `wfcMatch.cpp` f1C is the button that starts the match.
- game.h, GameProgress, f10E, lastVehicle: one for each adventure; `hubExit.cpp` stores `gVehicle` and takes it back.
- game.h, GameProgress, f114, puzzleFlags: one for each adventure; `drawPuzzle.cpp` sets and tests its bits.
- game.h, GameOptions, f1F2, letter2: `saveReadLetterFiles` reads it for 6 as it reads `initial` for 1.
- With them the functions `progressSetF10E`, `progressGetF10E` (LastVehicle), `progressSetF114`, `progressHasF114` (PuzzleFlags): used outside the group.
- racerbase.h, Racer, +8C, initPath in place of warmUp: `racerInitPath` stands there; racercore.h has it so.
