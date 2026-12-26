# Handover: ov2A (lots ov2-01, ov2-02, ov2-04, ov2-05)

148 functions, all written; 137 exact (20,110 of 28,378 bytes). `equiv.py`: EXACT 137, EQUAL 10, THIN 1, none divergent.

## Files
- `src/ds/menus/startscreen.cpp` (8, all exact), `optionspage.cpp` (12, all), `sharepages.cpp` (18, all: DS Download Play and
  the hosts that are heard), `savefiles.cpp` (11, all): pages of the front menu.
- `trackmenu.cpp` (30, 26): the track menu and its list of tracks with times.
- `resultsscreen.cpp` (13, 10), `resultsrows.cpp` (14, 12), `resultsbuttons.cpp` (19, 17): every board after a race.
- `src/ds/objects/menuobjects.cpp` (23, all): sign, figure, trophy model and sliding figure of the menus.
- `include/ds/frontmenu.h`, `include/ds/resultsscreen.h`: structures and prototypes.

## Not exact (no difference in behaviour found)
- `resultsBuild` (THIN, 79% reached): the ROM keeps the title in r7 and the jingle flag in r6, sets the flags before the first store and
  reads a flag of 1 back from the stack. The parts not reached were read against the listing: only registers and order differ.
- `resultsPutRow`: the ROM reads the first zero flag back from the stack for each of the others. `resultsBringRows`: flags set earlier.
- `resultsSort`: other registers; the ROM keeps the -1 on the stack. `resultsAsk`: address of `yes` formed from that of `no`.
- `resultsAddButton`, `resultsSlideButtons`: in `state != resultsAsk` the ROM reaches the first word of the constant from 020FFB2C, the
  second by its own address.
- `trackListInit`, `trackListInit2`: a counter and the zero change registers. `trackListStart`: the place of the first track is loaded
  earlier. `trackMenuBuild`: `subs r2, 4` one instruction earlier, twice.

## Structures
- `ResultsScreen` (758, vtable 020FFC6C) on `MenuPage`; `ResultsRow`, `ResultsButton` (24), `ResultsMark`, `RacerResult` (1C, D_020D0F90).
- Object kinds: 12C sign (50, vtable 020FFCD4), 13A figure (19C, 020FFCFC), 142 trophy (1AC, 020FFD44), B sliding figure (188, 020FFDD0).

## Formats
- `LEVEL_RESULTS.lev`, message 13, opens the results (maker data 020FFBE4). Models: figure 5EC with animation 5EF, sliding figure 5FA.
- Texts: questions 020FFBFC, buttons 020FFC0C; places of the endings of 1st, 2nd and so on 020FFC24.
- Trophies: one hex digit for each racer or cup, METAL_* 11111 to 88888. Levels BC to BF follow one to four gold trophies.

## For others
- D_020D19D8 is the number of silver coins of the race, D_020D0C05 says that it is a silver coin race.
- 020FFB2C to 020FFBDC are pointers to members of `ResultsScreen`: 020FFB4C and 020FFB5C are `resultsAsk`, 3C fadeOut, 30 control.
- `resultsCountDown` never writes `secondsShown`, so the ROM makes the number anew in every frame; kept.
- `if (x) return;` before a long switch gives a far branch of its own; `if (!x) { switch }` shares the one of the switch.
- `s32 v = 0x7F * f(x) >> 12;` in its own statement keeps the product in the register of the constant.
- `case 0: break;` written out gives the switch its table from 0.
