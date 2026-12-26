# Handover: ov0A (lots ov0-01 to ov0-04)

151 functions, all written: 141 byte exact, 10 EQUAL by `equiv.py`. No known difference in behaviour, nothing unfinished.

| File (`src/ds/`) | Holds | Exact |
|---|---|---|
| `racing/race.cpp` | the race: start, one frame, its three states, what it has won, the end | 21 of 23 |
| `racing/racefield.cpp` | order, grid, lap times, results, slipstream, what the screen shows | 19 of 25 |
| `racing/raceintro.cpp`, `raceoutro.cpp` | flight, title, countdown; what follows the finish | 4 of 5, 5 of 5 |
| `racing/raceload.cpp`, `coursebar.cpp` | the list of files a race needs; the heads that go round the edge | 3 of 3, 12 of 12 |
| `system/nodetable.cpp` | a hash table of nodes and its list | 9 of 9 |
| `objects/boostgate.cpp` | the missile that leaves a gate, the gate | 11 of 12 |
| `objects/{floatprop,bell,drawbridge,pathflapper,passer,whale,fountain}.cpp` | level objects | 57 of 57 |

## What still differs (halfwords)
- `raceInit` (8 of 1172): the bar's first table is loaded before its offset, 0xF8 is added before the base. `raceSaveResult` (5): a zero is
  set two instructions later.
- `raceUpdateStandings` (14), `raceSwapFaces` (2), `raceStopRacers` (6), `boostGateTouch` (12): other registers, one compare turned round.
- `raceMakeRacers` (44), `raceRankResults` (18), `raceIntroUpdate` (35): counter and pointer change places, or two stack slots do.
- `raceUpdateSlipstream` (2 longer): the factors of the 64-bit product are worked out in the other order.
## For the handbook
- A compare with a value from a call inside a `static inline BOOL` leaves a 0/1 value behind; as `bool`, or with the field in its own local
  before the call, it does not. The ROM has both forms.
- States compared or set: define the constants in the file (`tables.py`), as in `frog.cpp`. That made all of `whale.cpp` and `raceUpdate` exact.
- A message sent as a stream and its bytes: one structure on the stack that holds both (`BridgePacket`). Filled by an inline and sent by
  another, the receiver is read after the filling, as in the ROM (`raceOutroUpdate`).
- Two locals set to the same number one after the other (`least = 0xCCD; chance = 0xCCD;`) are not the same code as a copy.
- `t[(u32) i]` stops the compiler from walking a pointer.
## Structures (`include/ds/race.h`, except the last line)
- `Race` 8F8 and then its placements (vt 020F7D00), `RaceIntro` 80, `RaceOutro` 44, `CourseBar` 104 (vt 020F7D5C), `CourseBarHead` 18, `RaceClock` 10.
- `RaceRacer` (named fields up to 8AC, table to +D4), `RacerSetup` 48, `RaceResult` 1C, `RaceLevel`, `RaceTrack` A0, `RacerTuning` 14.
- Each object's structure stands in its own file on top of `actor.h` or `homing.h`.
## Facts for others
- Kinds: 3A fountain, 51 passer, 52 and 55 the hanging things (one is the bell), 8B floating picture, 9F swimming whale, A0 rising whale,
  BB path flapper, DA drawbridge, 14E the missile that leaves the boost gate.
- `D_020D127C` is who drives which racer, 48 bytes each: character +24, control +2C. `D_027E0BD0`: 0 car, 1 hovercraft, 2 plane.
- The game's own mistake, kept: `raceSwapFaces` runs past the last entry when nobody has the place it looks for.
## Formats
- Level entry: numbers of files as `s16`: +10 ground, +14 placements, +16 and +18 pictures of the touch screen, +1A ghosts (3), 0 or -1 none.
