# pass 2, P12: effects, objects and racing (16 sources; particles.h, racecontrol.h, touchrace.h)

411 of 416 exact (400 before). Names: config/ds/symbols.d/pass2_P12.csv.

## Not exact (all EQUAL in equiv.py)
- `particlesSetVelocityIn`: one halfword, `speed` is read from the stack again after the test for 0.
- `particlesSetSpread`: only the last part; `loose` is read from the stack twice, ours keeps it in a register.
- `hudClockDraw`: the store of `hidden` stands four instructions later.
- `drawPuzzleGivePrize`: the address of gameProgress is loaded in every pass and `fresh` has a register; ours the other way round.
- `racerMove`: 50 of 1882, registers only: `i` and `mean` in the loop of the waves, the two pointers to `ray[i]` in the wheel loop.

## Facts for others
- `bool` instead of `BOOL` for a local flag changes when and where it is set: it made three functions exact at once.
- Loops that share one `i` of the function get other registers than loops with an `i` of their own; racerMove has both.
- An `s16` local that is given to a `u16` parameter in a loop is converted once before the loop.
- `u32 left; s32 right = left + w; right - (s32) left` is not simplified by the compiler.
- State constants in .data (not const) are laid out by the compiler in an order of its own, neither that of the source nor
  its reverse; see touchobjects.cpp for an order of the source that gives the ROM's.
- `vtParticles` (02096098, shared.csv) is the table of the drawn part of Particles; the swarm's own is 0209606C, `vtParticlesWhole`.

## Older handovers
- main02: 0200E668, 0200E66C, 0200E6AC are the empty objectHit, objectMoved, objectTrigger (virtual +14, +10, +18).
- main13: hudClockMeasure is exact. ov0C: touchCoinLetGo and touchRaceDraw are exact; the test of `isFree` chooses between two
  branches that both take the rail camera.

## Suggested names for shared headers
- race.h, RaceOutro, f31, rumbleWasOn, set from rumbleIsOn() before the rumble is switched off
- race.h, Race, f8CC, allFinish, gTime when all have finished or 30 s after the first; -1 before
- race.h, RaceRacer, fA8, ready, raceOutro waits for it in all racers; netrace sets it when their message has come
- race.h, RaceLevel, f0C, finishMusic, played at the finish when above 0
- race.h, RaceLevel, f0E, watchMusic, played when the camera follows the racers after the finish
- race.h, HudPart, f1C, screen, last argument of hudWidgetPlace
- game.h, gameOptions, f00, musicVolume, second argument of musicPlay
- hub.h, HubGround, f54, useBoxes, the same place as Scene.useBoxes; the touch race sets it to 1
- hub.h, HubCamera, pad00 from 0C, mtx, given to modelPose as the matrix of the view
