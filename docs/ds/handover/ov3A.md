# Handover: ov3A (lots ov3-01, ov3-03, ov3-04, ov3-05)

196 functions, all written: 182 byte exact, 14 EQUAL in `equiv.py`, none THIN or DIVERGENT. Nothing is unfinished.

| File (`src/ds/bosses/`) | Holds | Exact |
|---|---|---|
| `bossracemode.cpp` | the race against a boss: level, frame, steps, display, laps | 34 of 35 |
| `walkerstates.cpp` | states of the first boss (Tricky, model 0x335) | 10 of 12 |
| `bubbler.cpp` | Bubbler (0x337) and what he throws | 26 of 27 |
| `smokey.cpp` | Smokey (0x336) | 24 of 25 |
| `wally.cpp` | Wally (0x338) | 25 of 28 |
| `wizpig.cpp` | Wizpig on foot (0x339) | 20 of 21 |
| `wizpig2.cpp` | Wizpig on the rocket (0x10C2), the spark round him | 31 of 33 |
| `bossmine.cpp` | the thrown mine, to 020EA7E4; the rest is ov3B's | 12 of 15 |

## What still differs, all equal in behaviour
- 12 functions compare the state with a constant (`walkerUpdate`, the `CheckFinish` of walker, bubbler and wally, `smokeyUpdate`, ...): the ROM
  loads the function's word from the start of the file's constants, an `extern` one is loaded through its own address.
- `bossRaceTrackPlayer` 19 halfwords: the offset 0x1F6 is made from 0x1FC in the ROM, from the pool in ours.
- `wallyUpdateTrail`: the ROM clears two vectors on the stack and copies them, ours clears the fields.
## For the handbook
- State kept as a real pointer to a method, `typedef void (Boss::*Method)();`: `(self->*self->state)()` is exact at once.
- The compare nearest to the ROM is `CONSTANT != bossGetState(self)`: constant first, state from an inline that returns it.
- A register that holds a leftover 0 at a call can be an argument: `func_02010B90(matrix, to, row)` has a third one. The same
  with `func_020084A8(camera, eye, target)`. `equiv.py` found both; the byte comparison showed only other registers.
- `Vec a = b;` as a declaration in the middle of a block gives `ldm / stm`; its stack slot comes in the order of the blocks.
## Structures
- `bossstates.h`: `Boss` 210 with 22 virtual functions (+34 wait, +38 run, +3C say, +40 moveBody, +48 setDifficulty, +4C ready, +50 go,
  +54 halt), `Hitbox` 44, `Trail`, `Rail` 34, `RailPoint`, `CourseBar`, `RacerView`. Not to be included with `bossrace.h`.
- The slots +24 and +28 of the bosses' tables are two words of data between the two tables, not functions.
- `BossRace` (738) stands in `bossracemode.cpp`. Its steps: intro, run, outro, leave.
## Facts for others
- `bossrace.h`: `velocity` at 2C is the scale; `headBox` and `bodyBox` have each other's names (2E8 follows the body, 32C the head);
  `music` at 28 of BossIntro is the kind of the sign object; `lapsDone` at 8C of the player is the place.
- Objects by kind: 0x118 trail, 0x11A explosion, 0x147 slick, 0x156 and 0x157 mine, 0x158 Smokey's shot, 0x15B rocket, 0x15C spark.
- Mistakes of the original, kept: `walkerSetBoxStarts` raises `to.y`; `bossRaceInit` clears 8 bytes of the 32 of the player table;
  `bossRaceIsWonTwice` and `bossRaceIsVersusWon` leave the bit unset for other levels; `wizpig2Start` takes the height as the scale.
- `equiv.py` once called `wallyUpdate` DIVERGENT (call 3) for a form that differed only in how the constant was loaded; the cause was not
  looked for, and the present form is EQUAL.
