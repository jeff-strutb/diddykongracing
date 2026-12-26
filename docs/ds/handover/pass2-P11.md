# Second pass, group P11: race field, Taj, trophy, menu pages, results rows, net lobby, WFC pages
202 functions: 186 exact before, 199 now. `equiv.py`: 199 EXACT, 3 EQUAL. Names: `pass2_P11.csv` (91).

## Still not exact (registers only; same length)
- `raceUpdateStandings` (14): in `me->speed > gRacers[wasFirst]->speed + FX_ONE` the ROM keeps the pointer in r0, ours in r2.
- `resultsAsk` (14): the ROM forms the address of `yes` from that of `no` (`subs r1, r2, 4`) and has the 1 in r2 before it.
- `mpScreenShowRows` (84): self, mainRow and subRow sit in other registers. Types, order of locals and inlines made no difference.

## What made the others exact
- One counter for some loops of a function and an own one for the rest: `bossBarHide`, `raceRankResults`, `raceMakeRacers`. Which loops share matters.
- The local declared after the test of the table entry (`if (t[i]) { T *p = t[i]; ...`): `raceStopRacers`.
- Both sides of a compare written as memory, no local before it: `raceSwapFaces`. `*(s32 *) &self->page` keeps an early copy away: `menuPagesTurn`.
- A flag parameter is a C++ `bool`, not BOOL: `resultsPutRow`, `mpScreenShowText`, `mpScreenSay`. Flags of a function too, set in one chain `a = b = c = FALSE`.
- G3X_SetShading, G3X_AntiAlias and G3X_AlphaBlend as inline functions with a u16 cast, not as macros: `menuPageSetScreens`.
- An inline that returns an enum keeps `beq / movs 0 / b / movs 1`; a struct with an array inside is copied by ldm/stm: `friendLobbyUpdate`.
- Four bytes copied through volatile pointers on both sides: `joinLobbyOpen`. Order of the stores of a result: `raceUpdateSlipstream`.
- Separate locals in place of one struct for the stack: `tajRacerDraw`.

## Suggested for shared headers: header, struct, field, name, reason
- frontscreen.h, wfcscreens.h, resultsscreen.h, netscreens.h: `mpScreenShowText`, `mpScreenSay` (wait), `resultsPutRow` (big): `bool`. My sources hide the prototypes.
- resultsscreen.h: nine D_ov2_020FFB.. are declared there and used by no source now; the names are in my table.
- frontscreen.h, MpScreen, fA0, hidesSignal: so in netscreens.h, where netScreenBase.cpp reads it
- menupage.h, MenuPad, f0 and f4, next and prev: only cleared here; RaceKeys of race.h has the same shape
- race.h, TouchView, f158, which: CourseMap.which of coursemap.h, the map shown
- race.h, Race, f5EC, triggers: every use is triggerSet...; f764, waterPlaces: every use is waterPlaces...
- race.h, Race, f760, balloonShown: last value of the racer's 890 sent to part 10 of the display
- race.h, RaceRacer, f890, hasBalloon: racercore.h; racerbase.h has canUpgrade for the same byte
- race.h, Race, f8CC, allFinishedAt: raceoutro.cpp sets it to gTime when all are in or 30 seconds are over
- race.h, HudPart, f57, unread: text.h; f70, playSpeed: hudwidgets.cpp gives it to spritePlay (also hudwidget.h)
- race.h, RaceRacer.stats, f10, topSpeed: RacerStats of racerbase.h
- race.h Placement and RacerSetup, hub.h HubPlace, f18, angle: Taj and the racer of a cutscene take their direction from it
- functions others use: `trackGetF0` trackGetVehicle; `trophySetF4`, `trophyGetF4` trophySetMedals, trophyGetMedals (the worlds of the saved game)

## Corrections
- 020D0C07 is `cardMessageOff` of gameState, not "the console must not sleep". gOwnChoice+C are the rules of the game, not a colour; so is `NetUser.colour`.
- `wishShopRegister` enters LEVEL_FE_TRACK_EDITOR.lev (scene 8A), the track editor; `worldMenuRegister` enters LEVEL_RESULTS.lev, the results.
- The lines on these functions in main01, main10, ov0A, ov1A, ov2A, ov2C and ov3B are out of date except for the three above.
