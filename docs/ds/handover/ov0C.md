# Handover: ov0C (lots ov0-09 to ov0-12)

170 functions, all written: 164 byte exact, 5 EQUAL by `equiv.py`, 1 reported DIVERGENT that is a false alarm (below). Nothing unfinished.

| File (`src/ds/`) | Holds | Exact |
|---|---|---|
| `racing/touchrace.cpp` | the balloon touch challenge: scene, states, intro, result | 24 of 27 |
| `objects/touchobjects.cpp` | balloon, coin, purse, scenery that can be touched, the zone question | 48 of 49 |
| `net/netcar.cpp`, `netplane.cpp`, `nethover.cpp` | vehicles driven by another machine | 45 of 45 |
| `tracks/wishtrack.cpp` | a drawn track: from the drawing to a course, its placements and its map | 19 of 20 |
| `objects/wishscenery.cpp` | clouds beside a drawn track, the start gate | 14 of 15 |
| `racing/followertrail.cpp`, `tracks/racelevels.cpp` | things that follow a racer; the makers of all levels of ov0 | 12 of 12, 2 of 2 |

## What still differs
- `touchCoinLetGo`, `touchRaceDraw`: the state is read through the symbol before the constant; `touchRaceDraw` also has an empty test of `isFree`.
- `touchRaceStatePlay` (1 longer): the ROM reloads a zero from the stack. `touchOutroUpdate` (8 halfwords): two registers change places.
- `wishCloudStart`: `self` stays on the stack in the ROM. `wishTrackMake` (574 of 1444): one more word of frame, other stack slots.
- `wishTrackMake` in `equiv.py`: the checker makes up the result of `fxWrap` inside `hexUnpackPieces`, the index leads to old stack words, and
  these depend on the size of our frame. With the real `fxWrap` at that one place (scratch copy) 954 runs over 84% of the code show no difference.
  Never reached: the loop over the scenery (020F4AEC); it was compared by eye.
## For the handbook and tools
- `MATH_Rand32` in `nitro.h` takes the upper half as `u32`. The ROM shifts the 64-bit state (`(s64) (x >> 32) * limit`) and keeps a zero word for each draw.
- `*out = *in` of a `Vec` goes word by word; an inline `vecSet(out, x, y, z)` loads all three first. A `u8` field stores a result without the 0/1 step of `_Bool`.
- Two names for one address (rows in the csv) make the compiler load a symbol again: this made `racelevels.cpp` exact.
- A counter made from `i * step` is set after the test of the loop; a counter of its own before it.
## Structures (`include/ds/touchrace.h`, `wishtrack.cpp`, `wishscenery.cpp`)
- `TouchRace` 724 (vt 020F88A8), `TouchBalloon` 26C (020F8D7C), `TouchScenery` 338 (020F8F08), `TouchIntro` 14, `TouchOutro` 3C, `TouchZone` 20.
- `WishCourse` 558, `WishGround` 38, `WishBlock` 78 (a course file and its blocks), `WishTrack` 70 (`race.h` calls it tajCourse).
## Facts for others
- Kinds: 56 balloon, 58 coin, 104 carpet, 105 purse, 15D clouds of a drawn track, 15E its start gate.
- Mistakes of the game, kept in `wishTrackMake`: the third point of three pieces uses the second piece's place; scenery is written past its count.
## Formats
- Drawing: byte 0 pieces (at most 85), byte 1 slope (<< 4), bytes 2 and 3 the first cell, from byte 4 a direction of 3 bits for each piece.
  The sum of bytes 0 to 3, or 2F45D307, begins the random numbers.
- Placements of a drawn track: count, then C1 start 1C, 6B map corner 24, 15D cloud 14, scenery 14, 15E gate 18, 37 path node 1C, 6D mark 24, links 14 and 8.
- Touch level: 0 level, 4 name, 8 music, C model, 10 placements, 14 fog, 18 silver, 1A gold, 1C and 1E music of the result.
  Balloons for silver and gold: levels 29 to 2C 25 and 35; 2D to 2F 35 and 40; 30 28 and 40; 31 to 3C 40 and 45; 65 to 78 none set (0). All 50 is the best.
- Levels: 80 to 83 arenas, 51 to 64 and C4 to C7 races; 29 to 3C touch challenge, 65 to 78 the same turned round.
