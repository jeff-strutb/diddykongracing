# Second pass, group P10: bosses and boss race, small effects, things of the arenas, tracks and areas

436 functions in 29 sources: 431 byte exact (414 before). `equiv.py`: 4 EQUAL, 1 THIN. No address name and no field that is read is left
under its offset, but for two names other files use (below). C beside asm: `animStateSetSpeed`, `animStateWrap`, `triangleHolds`, `triangleTouchesBox`, all EQUAL.

## Still not exact
- `bossDustSetLight` (51 of 52, EQUAL): the ROM keeps green in r4 and red with its product on the stack; ours the other way round.
- `wishCloudStart` (306 of 344, EQUAL): `self` stays on the stack in the ROM, in r5 here; the rest follows.
- `hexCanvasDrawPiece` (6, EQUAL): r5 and r6 exchanged.
- `areaHitRay` (143 of 222, EQUAL): one place, `addeq / beq` in the ROM, a branch round an `add` in ours; all behind it is moved.
- `surfaceHitsRepeat` (29, THIN 67%): registers and the order of loads. The part the checker does not reach was compared by reading only.

## Facts for others
- `long` where the rest is `s32` keeps a value apart (see also P03): `markTrailDraw` with all locals `long`; `hexUnpackPieces` with `long` parameters in
  the prototype of `fxWrap`; `(long) -a - b` keeps `rsbs / subs` where `-a - b` becomes `-(a + b)` (`streaksDrawAll`).
- A C source with virtual calls: `/* @flags -lang c++ -Cpp_exceptions off -RTTI off */`, `extern "C"` and a class with virtual functions (`bossrace.c`).
- A number read again after a call: read it through a `static inline` from a pointer set just before (`arenaIntroUpdate`, `arenaLevelNumber`).
- A value set within the condition, `while (a[i] != (place = x->place))`, turns the operands of the `cmp` round (`arenaShowPlaces`).
- `ObjectBody` 34 is the shape: 1 a ball, 2 a cylinder. Object 46 is `order`: `objectListInsert` keeps the list by it.
- `vtBoss`: +34 wait, +38 run, +40 moveBody, +44 draw, +48 setDifficulty, +4C ready, +50 go, +54 idle. The old names `bossGo` and `bossGetReady` were
  the wrong way round: +54 is `bossHalt` now, +50 `bossSetOff`.
- What the boss race holds at 728 is no rival but the control on the touch screen (kinds 0x152 to 0x155 of the factory, pen, none or wheel).

## Corrections to older handovers
- scoutA ("accept these halfwords" for virtual calls): no longer so, see the flags above. `bossIntroUpdate` is exact.
- main01, main06, main13, ov0B, ov3B, itcm1: `animBonesBlend`, `areaTreeFindNear...`, `markTrailDraw`, `streaksDrawAll`, `hexUnpackPieces`, the four of the arena,
  `snowShotTapped`, `surfaceHitsAdd` are exact.

## Names for what is not mine
- trackTable.cpp, `sceneF40FC8` (race.cpp uses it): `sceneGetClearColour`: goes to `G3X_SetClearColor`. `trackGetF0` (eight other sources and two headers):
  `trackGetFirstVehicle`: callers set `gVehicle` from it.
- bossracemode.cpp, `BossRace`, `rival`, `control`, and `Rival`, `RaceControl`: as in racecontrol.h; its `effects` at 67C is the map (`mapDestroy`).
- bossracemode.cpp uses `bossCallSoon2`: `bossStopCall`: it stops the voice that sounds.
- race.h, `RacerSetup`, `f28`, `buttons`: the setting of the buttons, as in racercore.h; `f04`, `range`, `f06`, `group`: as in object.h.
- hub.h, `HubCameras`, 34 (in `pad34`), `target`, Vec: `arena.cpp` turns the view by it.
- ov3B.csv: the row `gSnowShotStates` can go: it is the first of nine constants, each with its own name in `pass2_P10.csv`; no source uses it.
