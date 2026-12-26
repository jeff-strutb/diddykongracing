# Second pass, group P01: the racer all vehicles share, hovercraft, car setup, network racers, cameras, small objects

369 functions in 18 sources: 360 byte exact (346 before), 9 `@draft`, which equiv.py calls EQUAL but for one THIN.

## Not exact
- `hovercraftUpdateTrail` 443 halfwords: the ROM loads the zero from [sp,4] again for every store; all behind it moves.
- `racerTurnTail` 286, `racerTurnEars` 211: which value has a register (ears: `side` in r7, `range` on the stack).
- `hovercraftHop` 84: address and value of `hopTime` change places. `resultsSlideButtons` 8: r0 for r1, one address formed earlier.
- `racerPlaceOnGround` 62: the ROM keeps `self` on the stack. THIN: the two places where a ray hits are never run; compared by reading.
- `racerSendState` 10: `all` is put on the stack later. `racerSetDust` 4: one store later. `racerUseItem` 4: r6 for r7.

## Facts for others
- A source defines its own state constants (last one first in memory), the class declares the functions as members; to return or assign one
  cast it: `self->view = (CameraView) cameraSetLooking`.
- A struct that the ROM keeps in memory and ours in registers: reach it through `(T *) ((u8 *) &local + n)` (`racerSendWay`).
- A second load of a field just read: read it once through another type, `*(u32 *) &self->item`.
- A table declared `extern` without `const` is read again after a store, with `const` it is not (`screenFigure.cpp`).
- With the size setting an inline inside an inline can become a call: write one flat inline.
- Racer.progress (9C) counts to 0x4000, the finish; 586 is a bit for each wheel over WATER, set by `racerMove`, not wall.

## Corrections to older handovers
- main08: `racerSendWay` and `racerUpdateWheel` are exact. `racerPlaceOnGround` is THIN now, not DIVERGENT.
- main01, main06, ov2A: `camera.cpp`, `colliderRun.cpp`, `roller.cpp`, `screenFigure.cpp` and `resultsAddButton` are exact.
- `carGetTurnStep` was no turn step: slot +FC gives the bone of a wheel, now `carGetWheelBone`.

## Named only after what is done with them
- `RacerKit.choiceA`, `choiceB` (3C, 40 of the setup): two bits each, sent and copied; no reader found. `Hovercraft.unused8C4`, `unused8CC`.

## Names for headers that are not mine
- hub.h: `HubObject`, `f46`, `order`: place in the list of objects, as in object.h; `hubStatueStart` sets 3.
- hub.h: `HubPlace`, `f14`, `size` and `f18`, `heading`: for the statue only; the header says they differ by kind.
- game.h: `Tuning`, `f08`, `parts`: the step of the parts; `f0C`, `choiceA` and `f10`, `choiceB`: as above; `factor` is the body's colour.
- race.h: `RaceRacer`, `fA8`, `finishTold`: set with the finish; `raceoutro.cpp` waits for it from all.
- race.h: `RacerSetup`, `f28`, `buttonSetting`: goes to `racerSetButtons`. `GhostRecording`, `character` is right.
- racercore.h: `RacerCore`, `wallWheels`, `waterWheels`: see above; `f640`, `hopping`: from a hop until it stands.
- racercore.h: `RacerCore`, `f7C4` `f7C8` `f7CC`, `shakeHeading` `shakePitch` `shakeRoll`: `racerMove.cpp` adds them when drawn.
