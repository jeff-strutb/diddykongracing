# ov0B: the arena games and what lies in them (ov0-05 to ov0-08, 166 functions)

160 byte exact, 6 not; equiv.py: 6 EQUAL, none THIN or DIVERGENT. No known difference in behaviour.

| File | Holds | Exact |
|---|---|---|
| src/ds/racing/boostMeter.cpp | the bar and mark of a boost gate, unmaking of gate and missile | 25 of 26 |
| src/ds/objects/baseSign.cpp | the face over a base | 6 of 6 |
| src/ds/objects/lifeBalloon.cpp | the balloons that are lives | 10 of 10 |
| src/ds/objects/beast.cpp | the great animal on its path | 15 of 15 |
| src/ds/objects/arenaEgg.cpp | eggs | 19 of 19 |
| src/ds/objects/flyer.cpp | the great bird | 12 of 12 |
| src/ds/objects/arenaCoin.cpp | coins and treasure | 26 of 26 |
| src/ds/racing/arena.cpp | the scene, its states, results, screen | 16 of 18 |
| src/ds/racing/arenaRace.cpp | racers of the scene, banking, messages | 25 of 26 |
| src/ds/racing/arenaRank.cpp | who is behind whom | 4 of 5 |
| src/ds/racing/arenaIntro.cpp | the words before the start | 2 of 3 |

Shared: include/ds/arena.h. Names of data: config/ds/symbols.d/ov0B.csv.
## Still different, all in order or allocation only
- arenaMakeResults, arenaMakeHud: stack slots of two or three values exchanged.
- arenaShowPlaces: the operands of `cmp r0, r5` the other way round, twice.
- boostMeterHit: `adds r4, 0x20` comes three instructions later.
- arenaIsBehindEggs: one store comes two instructions later, twice.
- arenaIntroUpdate: the level's number is kept in r0 instead of being read again.

## Structures (arena.h)
Arena 7B4; ArenaIntro 60; ArenaPlayer 48 (D_020D127C); ArenaResult 1C; Hitbox 44; GroundHit 44; Follower 20; ThingSetup;
Thing with its virtual functions; ArenaRacer (only the fields these games use); all messages of the arena.

## For other areas
- A state is a pointer to a member function, two words. `self->state == &X::f` makes a constant of its own for each use; the
  function word is read through the first constant of the file. `STATE_IS` and `STATE_DIFFERS` give that code exactly. The
  block must be declared as one structure (`MethodBlock`) under another name than the single constants.
- D_027E0BC8 is the Arena, D_027E0C28 the eight racers, D_027E0BAC the shared clock, D_027E0BBC the net (NULL alone).
- Levels 80 eggs, 81 and 82 balloons, 83 treasure; func_0203E638(level) says whether it is a race for coins.

## Formats
Setups of a level (ThingSetup): kinds in hexadecimal: 69 base or nest, 74 egg, 75 place of a coin (f14: its number), C1 place at the start;
f18 is the size, f1C the number of the path (beast and bird).
