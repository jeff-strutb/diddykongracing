# Handover: ov1A (lots ov1-01 to ov1-04)

193 functions, all written: 184 byte exact, 9 drafts, none divergent by `equiv.py` (8 EQUAL, 1 THIN).

| File | Holds | Exact |
|---|---|---|
| `src/ds/tracks/hub.cpp` | the scene of the island and its worlds: load, frame, leave, exits, the player's start | 32 of 32 |
| `src/ds/tracks/hubExit.cpp` | triggers that lead to a level or say a text or a level's name | 23 of 23 |
| `src/ds/menus/worldChoice.cpp` | the question how a finished level is to be played | 9 of 9 |
| `src/ds/objects/door.cpp` | the doors: level behind, balloons asked for, areas before and behind | 24 of 26 |
| `src/ds/objects/routeMark.cpp`, `hubStatue.cpp` | the numbered marks; the statue in five stages | 9 of 9, 6 of 6 |
| `src/ds/objects/ballPuzzle.cpp`, `puzzlePrize.cpp` | the rolling ball, the balloon on it | 22 of 27, 8 of 8 |
| `src/ds/objects/drawPuzzle.cpp` | the stone to draw signs on; the pulse of the brush | 21 of 22 |
| `src/ds/objects/tajToken.cpp`, `src/ds/racing/tajRacer.cpp` | a token; Taj as opponent | 7 of 7, 16 of 17 |
| `src/ds/effects/hubSparks.cpp` | sparks behind something fast | 7 of 7 |

## What still differs
- `ballPuzzleTouched`, `Update`, `Roll`, `ChooseCamera`, `Hit`: the state compared with a member pointer. The ROM reaches the constant's
  first word from the start of the file's constants, as `ov1C.md` says; the registers follow from that.
- `doorStart`: 22 halfwords, registers only: r0 and r2 changed in three places. Named local for the place: no change.
- `doorFindLevel`: the same instructions, two long branches join another `b` to the end. THIN: the parts never reached (won once
  but not twice; the fifth world with one of two done) were read again against the listing.
- `drawPuzzleGivePrize`: the address of the progress is kept over the loop, so `fresh` goes to the stack.
- `tajRacerDraw`: two instructions changed about (the 10 and the address it is stored at).

## Structures (`include/ds/hub.h`)
- `Hub` (vt 020F5F94) 69F or more, `HubObject` 78, `HubSpriteObject` A4, `HubContact`, `HubHitBox` (before 0C, after 18), `HubPath` 34,
  `HubKeys` 14, `HubReturn` 20, `ExitTrigger` 18.
- In their files: `Door` 268 (020F6090), `BallPuzzle` (020F62A4), `DrawPuzzle` 2D4 (020F6414), `TajRacer` 3A4 (020F6354), `TajToken`
  (020F6394), `PuzzlePrize` B8 (020F62F8), `RouteMark` (020F5FD4), `HubStatue` (020F6014), `HubSparks` (020F616C).

## Facts for others
- `func_020084A8` takes three arguments: camera, where the eye is, what it looks at.
- `HubGround` word at 04 is the mesh that `func_01FF92FC`, `func_01FF97AC` and `func_01FFDB14` take.
- Progress flag 0x40000 of `func_0203FC8C`: the ball puzzle is solved. Bits of `func_0203FDB8`: 1, 2 to 20, 40 the signs drawn.
- 020E8D68 (`brushPulse`) belongs to the scratch cards of the next lot, not to the drawing stone.

## For the handbook
- `a.y = a.x = v` stores x first. A record filled as z, x read, then x, y, z stored: a `static inline vecSet(&v, x, y, z)`.
- A second zero set just before a loop, stepped with the counter: write `i * step`, no local.
