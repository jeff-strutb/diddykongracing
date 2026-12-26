# Second pass, group P06: objects of the open world, doors, missiles, the challenges, pause menu, sound banks

487 functions in 28 sources: 483 byte exact (465 before), 4 `@draft`. No address name is left in them.

## Not exact
- `soundLoadBankFor` 88 halfwords: the ROM keeps `at << 8` in a register and copies it before the kind is put in. EQUAL.
- `soundSaveFindAddresses` 58: `addresses` lies on the stack and `end` in r12, ours the other way round; one load later. EQUAL.
- `doorFindLevel` 65: long branches go by another `b` to the same end, which moves the code behind. THIN: three places are never run (the first
  race of a door won and the second not; the same on the fifth island; a boss door with only the first races won); compared by reading.
- `objectListFindNext` 1: the two sides of a compare. EQUAL.

## Facts for others
- State constants lie in .data. Defined in the source without `const`, last one first in memory, they give the ROM's compare; with `const`
  the compiler takes their address out of a loop (`scratchCardCount`).
- Two tables are now defined in one source and `extern` in the others: 020F6A00 in `hubchallenge.cpp`, 020F8480 in `arenaRank.cpp`
  (`arena.cpp` uses it). A second definition would clash when everything is linked.
- For a table that several sources use: `thingThinkDiffers()` of `hubobjects.h`.
- `s32 id = a->id; if (id == b->id)`: the named left side turns the compare round (`boostGateTouch`, `ringAttack`).
- `at++; read(&data[at]); at += 3;` is not the code of `read(&data[at + 1]); at += 4;` (`soundScanSeq`).
- An address used in a loop: make it whole before the loop, `u8 *pixels = file + start;` (`scratchCardChoose`).
- A function that does not use `self` may still be given it: `scratchCardWind(self)` alone made its caller exact.
- `hubobjects.h`: the fields 14 to 20 of `Placement` have a name for each kind of thing (`turned`, `sized`, `gate`, `start`).

## Corrections to older handovers
- ov1B: the state compares (`candleRaceRun` and the like) are exact now, as are `ringPlace`, `ringAttack` (main05), `boostGateTouch` (ov0A),
  `doorStart` (ov1A), `pauseMenuUpdate` and `pauseMenuOpen` (main11), `scratchCardChoose` and `scratchCardBlowCrumbs`.
- 8C of a flat picture is how it is drawn (4 upright, 10 it stands on its place), not an opacity or a colour (`candle.cpp`, `actor.h` Billboard).
- 210 and 214 of what can be touched are the radius and the height of the circle; `bubbleHeight` was the name of 210.

## Named only after what is done with them
- `HitBody.one` (34), `HomingShot.u.bomb.wandered` (174): set, no reader found. `PauseInstance.f0`: not used in the source.

## Names for headers that are not mine
- hub.h: `HubPlace`, `f14 f18 f1C f20`, a union as in `Placement` of hubobjects.h: door.cpp reads angle, scale, balloons or first/second race.
- hub.h: `HubObject`, `f46`, `order`: place in the list of objects, as in object.h.
- hub.h: `HubPlayer`, `f7E6`, `hasVoice`: as in racerWorld.cpp.
- hub.h: `HubReturn`, `f00`, `zero`: set to 0 as it is made and copied whole; I looked for no reader outside my sources.
- menupage.h: `Object`, `pad2C`, `scale` (Vec, 2C) and `rot` (Vec, 38): `f3C` is `rot.y`; as in object.h.
