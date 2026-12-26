# main10: lots main-39 to main-42

Files: `src/ds/drawing/paintcanvas.cpp`, `src/ds/menus/namepage.cpp`, `button.cpp`, `menupage.cpp`, `menufiles.cpp`,
`menuracer.cpp`, `itemgridopen.cpp`, `src/ds/racing/trophy.cpp`, `chasecamera.cpp`, `src/ds/system/loading.cpp`,
`src/ds/tracks/trackscroll.cpp`, `include/ds/menupage.h`, `config/ds/symbols.d/main10.csv`.

244 functions, all written: 239 exact, the other 5 EQUAL in `equiv.py`. No known difference in behaviour. Not exact:

- `pixelSetKeeping` (5 halfwords): which side of the last `|` gets the new register.
- `menuPageSetScreens` (9): the mask of the last setting of DISP3DCNT is worked out one instruction early.
- `menuPagesTurn` (5): the ROM loads nextPage before page for the compare.
- `chaseCameraSlide` (9) and `loadingFrame` (6 of 2030): order of a few stores of 0 at the start of a block.

## Structures

- `menupage.h`: MenuPage 0x3C4 (vt_0209910C), MenuPages 0x3EC (vt_02099154), MenuButton 0xA0 (vt_0209907C), MenuIcon 0xB0
  (vt_020990DC), MenuIconPair 0xC0 (vt_020990AC), MenuLabel 0xC4 (vt_0209904C), MenuPlate 0xD8 (vt_0209901C).
  States are pointers to members, run once in a frame; `entered` is set in the first one.
- LoadingScreen 0x17C (vt_020999AC); eight steps, the weight of each in D_02099958.
- Camera, the first 0x90 bytes, constructor func_02008290; ChaseCamera 0x108 (vt_02099AAC), PlaneCamera 0x110 (vt_02099A74),
  TracksideCamera 0xA0 (vt_02099A94). vt_02093354 and vt_02093464 are two more cameras with `chaseCameraUpdate`.
- ItemGridSetup 0x48 in `itemgridopen.cpp`: what the owner of an `ItemGrid` gives it.

## Facts others need

- The size setting of `itemgridopen.cpp` starts at 0204910C, not at 020492BC as `size.csv` has it: the loop of
  `itemGridDestroy` works out `&arrows[i]` on each pass.
- `/` and `%` in game code are calls of `divideS32` and `remainderS32` by name; the operators call `_s32_div_f`.
- `x = 0x80;` set before an `if` and again in it gives `movs r0, 0x80 / lsls r7, r0, 5` for constants near it.
- A member array of objects built in a constructor: `do { init(p); p++; } while (p < array + 4);`, no test before the loop.
- `a ? x : y` and `if (a) return x; return y;` lay out their two returns the other way round.
- `bossRaceFilesDestroy` is called by `loadingFrame` on new memory: it is the constructor of that list.
- `powerOfTwoShift` squares where it should double: the ROM's own mistake, kept. `tracksideCameraChoose` returns an unset
  value when no point of the path has a camera, also as in the ROM.

## Formats

- Level file, camera points: things of kind 0x6A. Part 0x37 names the point of the path, parts 0x70 and 0x6D the racer
  (+14) a point is kept for.
- `/game` is the folder of the lists of files; file 0x81B holds textures that move, 0x10FF the player's emblem.
