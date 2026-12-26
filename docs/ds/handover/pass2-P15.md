# Second pass, group P15

248 of 251 functions are exact (229 before). Not exact, each EQUAL in equiv.py:
- main:0201E78C splineMakeSamples, 4 of 271: the ROM stores the spilled `onlyPlaces` before it loads `steps`; order only.
- main:02010724 mostChosen, 11 of 122: `most` and `i` have r2 and r3 the other way round. 14 ways to write the loops tried.
- main:02046D20 loadingFrame, 6 of 2030: the address of gIsDownloaded is loaded one place earlier between the stores of 0.

## Facts
- A random number below a limit is exact as `(u32) ((r->x >> 32) * max >> 32)` with two returns (randomTo in game.cpp and butterfly.cpp); MATH_Rand32 differs there when the limit is a variable.
- `a |= b` between two objects where the ROM loads b first: `flags = b; flags |= a; a = flags;` (shot.cpp).
- An inline that returns `cond ? &x[v][p] : &y[v][p]` gives the address worked out in place (gameTakeTuning).
- patchDraw is exact only with the format read a second time through a plain `s32 *`.
- Tables a file defines are sorted by size, small first. Of n equal ones d1..dn the order was mostly d(n-1)..d1, dn; for n = 6 it was d6, d4, d3, d2, d1, d5. `const` goes to .rodata, the rest to .data.
- gameData is three words of their own (who set a record, who set a lap, which lap), not one struct. This corrects main09.md and main09.csv ("sound flag and a state"): 020986B0 is the list of files of the place, 020986B4 the pause menu's off state, and gameBeforeSleep opens the pause menu.
- The row gPlaneWheelPoints of ov2B.csv is not needed any more: the two words are a local initializer in showItem.cpp.
- Names that say only what is seen: noneAtStart (gamescene.h), identity, choiceA and choiceB (showItem.cpp).
- pass2_P15.csv names single states where older rows name the whole table at the same place: gShotSteps (main07.csv, 02097320) and gShowItemStates (ov2B.csv, 020FFE6C). Those two rows can go.

## Names suggested for shared headers
- game.h, GameState, f01, coinRace, gCoinRace: the race for eight silver coins
- game.h, GameState, f04, lastListTrack, gLastListTrack elsewhere
- game.h, GameState, f06, lastListKind, gLastListKind elsewhere
- game.h, GameState, f10, lastLevel, gLastLevel elsewhere
- game.h, GameState, f20, raceKind, gRaceKind elsewhere; 0 the story
- game.h, GameState, f24, frontSheet, gFrontSheet: the open sheet of the front menu
- game.h, GameState, f38, slotIcon, gSlotIcon elsewhere
- game.h, GameState, f3C, netError, gNetError elsewhere
- game.h, GameState, f78, wins, wins of each racer in results.c; also gameF78, gameClearF78
- game.h, GameState, fB8, points, points of each racer in the trophy race; also gameFB8, gameClearFB8
- game.h, RaceTimes, f00, place, -1 none
- game.h, RaceTimes, f14, marks, as in RacerResult of resultsscreen.h
- game.h, RaceTimes, f18, driver, as in RacerResult of resultsscreen.h
- game.h, Tuning, f08, body, which of 14 parts; `upgrade` in wishshop.h
- hub.h, HubHitBox, field at 30, kind, the kind of the box; the struct is 44 long
- game.h, RacerChoice, f28, no name found: set to 3 for every racer here and in hub.cpp and arenaRace.cpp
- game.h, GameOptions, f02 and f1EC to f1EF, no name found: only given their first values (0; 1, 0, 0, 0)
- game.h, GameOptions, f1F2, billboard, the same place in PlayerProfile of wishshop.h: slot of the picture, FFFF none
