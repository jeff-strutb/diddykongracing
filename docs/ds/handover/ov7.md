# ov7: the wish shop and the character select

All 94 functions of lots ov7-01 to ov7-04 are written: 87 exact (19,954 of 29,626 bytes), 5 EQUAL, 2 THIN, none divergent.

| File in `src/ds/menus` | What | Exact |
|---|---|---|
| `wishshop.cpp` | pages, prices, purchases, genie and vehicles, frame of the screen | 27 of 32 |
| `wishsound.cpp`, `wishicons.cpp` | recorder; icon board and list, unlockables | all 3, all 19 |
| `wishbillboards.cpp`, `wishpaint.cpp` | billboard board and list; colour sliders | 12 of 13, all 6 |
| `charselect.cpp`, `picturemenu.cpp` | character select; Edit, Erase, Set as Favorite | all 12, 8 of 9 |

`include/ds/wishshop.h` has the structures (`WishShop` 5CC, base `FrontMenu` 3C4, `PictureList`, `PictureMenu`, `PlayerProfile`).

## What still differs, all in form only

- 0210143C, 02104730: the same helper; the ROM keeps the first word of a member pointer in r3, ours loads it again.
- 02101E6C, 02102DB0: the helper that finds the state of a row works through pointers to stack values in the ROM; ours keeps some
  in registers. 02101C4C (13 halfwords), 02106FC0, 02107FE8 (7): other registers.
- THIN: 0210143C 43% (the unreached rest is the code of 02104730, EQUAL), 02101E6C 81% (the code of 02102DB0, EQUAL). Both reread.

## Facts others need
- The size setting covers 02101A3C to 02104D14 at least, more than HANDBOOK.md says.
- Helpers inside helpers are only put in place with `#pragma always_inline on`; `off` before large functions, or the compiler
  runs out of memory.
- `D_020D1070` is one object: D_020D10F0, 1170, 1230 and 1250 are its fields (three vehicles of A0, character, billboard, icon).
- The pool takes tables by chunks of 80 bytes: `wishShopStates` 02108C80 is one array of member pointers.
- Mistakes of the game, kept: the page test `page << 22` (0210465C), rows cleared with four places for three (02107FE8), a failed
  save that loses the drawing (021056B0, 021070B0), sound step 4 that nothing leads to (02104DA8).

## Formats
- Pages `wishPages` 021086DC, 27 of 30: u8 rows at 00, s32 page back 04 (-1 leaves), s32 next[5] 08, s16 title[5] 1C, s16 help[5] 26.
  0 root, 1 vehicles, 2 car, 3 bodywork, 4 special, 5 to 8 downforce, sprint, air, custom; the same from 9 hovercraft and 16 plane;
  23 buy, 24 too poor, 25 personalise, 26 sounds.
- Prices in coins: race bodywork 25; each special group 50, 100, 100; the car's sprint 70, 140, 140.
- Upgrade bits, per vehicle: 1; 2, 4, 8; 10, 20, 40; 80, 100, 200; 400, 800, 1000 (hex), for upgrade numbers 1 to 13.
- `pictureMenuTexts` 02108BEC s16[4]; `pictureMenuBoxes` 02108BF4 {u16 width, s16 frame}[6]: 20 to C0, frames 9C8 to 9CD.
- Card files: kind 1 icon (220 bytes: head, dots at C + its u16 offset, 32 by 32, 200 bytes), 2 sound, 6 billboard (800 bytes, 64
  by 64). Slots from FFE0 are the game's own pictures; FFFF is none.
- Assets by number: backdrops 4E, 4F (shop), A (character select); level 11 LEVEL_FE_WISHES.lev, E Character_Select.lev.
