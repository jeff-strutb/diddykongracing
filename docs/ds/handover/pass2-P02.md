# Second pass, group P02: the bosses' states, the bubbles, the spaceship, T.T., three menus

282 functions in 15 sources, all byte exact (263 before). No address name is left in them. Nothing differs from the ROM.

## What the 19 were
- 18 compared a state with a constant that was `extern`. Each source now defines all its state constants (order from `tables.py`), its class
  declares the state functions as members, and `CONSTANT != xGetState(self)` with the state from an inline is exact at once.
- `wallyUpdateTrail`: two vectors cleared by their declaration, `Vec from = { 0, 0, 0 };`, and copied through a pointer. A `vecSet` on such a
  local is folded away; the initial value is not. In the ROM: `add r0, sp, x / str r1, [r0] / str r1, [r0, 4] / str r1, [r0, 8]`.
- `bubbleStepHold`: the racer's place through a pointer, word by word, and the size in a local.

## Facts for others
- `tables.py` shows the words 0x34, 1 and 0x38, 1: pointers to virtual functions (wait and run of a boss). Declare the function in the struct
  whose constant it is, not virtual again: `void wait();` overrides the one of `Boss`, and `&Walker::wait` gives these words.
- Tables of numbers between the constants (the cries and laughs) are defined with them, in the same order. A constant that nothing reads must
  be defined when it lies between two others: `wizpigSpareRun`, `wizpig2SpareWait`.
- Two comparisons in one condition take their places on the stack in another order when they stand in an inline of their own:
  `bossBubbleUpdate` is exact with the whole condition in the `if`.
- A class that is not made from the one `objectSetState` takes: pass `*(const Method *) &constant` (`bossMineSetState`); the compiler refuses the cast.
- The `ChooserSetup` of `editorsteps.cpp` is the `ItemGridSetup` of `itemgridopen.cpp`; its first four words are edges, not cell and palette.
- What the last boss calls his rocket is a `BossBreath`; the `Trail` of the bosses is `BossDust` (F0: nothing drawn beyond).

## Corrections to older handovers
- main06, ov3A, ov3B, ov1C: the functions listed there as not exact because of the constants (walker, bubbler, smokey, wally, wizpigs, mine,
  `bossBubbleUpdate`, `bubbleTake`, `bubbleMessage`, `spaceshipCall`, `ttTouch`) are exact. The two of `bubble.cpp` were reported DIVERGENT;
  they are the ROM's bytes.
- `gBubbleSteps` (main06.csv) and `gBossBubbleSteps` (ov3B.csv) are no tables but the first of six constants each; no source uses these
  names now, the rows can go. The constants have their own names in `pass2_P02.csv`.

## Names for headers that are not mine
- frontscreen.h: `Background`, `f0`, `screen`: `bgSetLoadNumber` takes it back to restore the picture; other sources call it so already.
- trackeditor.h: `StepBlock`, `f0`, `arena`: the number of the arena, counted 0 to 3 by `editorStepBegin`.
- game.h: `RacerChoice`, 1C (in `pad00`), `computer`, u8: as in race.h; `editorStepBegin` sets it 0 for the player and 1 for the other.
