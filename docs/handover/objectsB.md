# objectsB: 0x80014B50 to 0x8001E93C, lots objects06 to objects10

All 89 functions are written: 63 byte exact (`@implements`), 26 `@draft`. Nothing is left unwritten.
Behaviour check of the 26: EQUAL 24, THIN 1, DIVERGENT 1; no real difference known.

Files in `src/objects/`, exact of all: objectsort 2/2, objectcollision 6/13, checkpoints 9/12,
musiczones 1/2, racefinish 4/6, racetimes 9/13, racerlists 8/9, ainodes 7/12, objectlighting 5/7,
cutsceneobjects 12/13.

## The two lines of the behaviour check that stay

- raceUpdatePlaces (80019808), DIVERGENT: the difference is not in this function. In the run,
  func_80022E18 finds no object of kind 62, so it writes 31 through a local it never set. That stack
  word still holds a return address into the caller, which is another one in our build. It is
  assumed that such a course always has the object. The check stops at this
  run (60% ran). The rest was read in the diff: the same but for registers, frame size and order.
- checkpointsInit (80017E98), THIN, 85%: only registers and the order of two neighbours differ, so
  the parts not reached (80018140, 8001839C, 80018490) are the same code.

## Not exact

Mostly registers and stack places. Our frame is 8 bytes too big in raceUpdatePlaces and finishUpdate.

## Shared headers changed

- `racer.h`: racer_50, racer_58, racer_11C, racer_120 f32; racer_1AC, racer_1B0 s16; racer_1F3 u8.
- `game.h`: ObjectInteraction.hitboxRadius s8, hit_12 u8; ObjectModel.mdl_1C `s16 *`; Object.obj_44
  `Vertex *`; ObjectShading split anew from 0x0E to 0x27.
- `gamestate.h`: RacerSetup trophyPoints, character, startPosition s8; gst_114[2], gst_116, gst_117 s8.
- `racepath.h`: Checkpoint distance and branchDistance f32 at 0x20, obj, radius s16, chk_3B u8.

## Bugs of the game, kept

- objectSortByDepth writes 0 through a NULL pointer for an empty place.
- objectHitModels has room for 10 near models and does not check.
- checkpointPassed uses dy again after it was changed, so the way after a pass is wrong.
- racetimes: the times of a fourth lap go into the next racer's setup.
- cutsceneInit numbers from an unset variable when the first track is -101; checkpointsInit's
  duplicate is unset in the same way.
- raceUpdatePlaces tests its loops at the end: with no racers they still run once.
