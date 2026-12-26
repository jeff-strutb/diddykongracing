# Second pass, group P13: the car, the display over a race, a race and its intro, network sessions, heap, route finder

372 functions in 14 sources: 366 byte exact (355 before), 6 `@draft`, all EQUAL in equiv.py. No known difference in behaviour.

## Not exact (halfwords): only registers or the order of instructions
- `carDrive` 9 of 1990: `into` and `burnout` are set one or two instructions earlier or later.
- `hudWidgetUpdate` 6: order of the first loads and of two stores. `hudInit` 2: the first store comes one instruction early.
- `raceSaveResult` 5: a zero is set and stored two instructions earlier in the ROM.
- `hudHeldTell` 13: `level` and `value` have r5 and r6 changed over. `hudIconMeasure` 21: the ROM needs one register less.

## Facts for others
- Stack slots changed over: declare the variable in front of the loop (raceIntroUpdate), use an earlier variable again (one flag for
  two searches in routeSearch, `a` in carDrive), or read the field through a small inline getter (netRaceUpdate).
- A flag that is set BEFORE the value it is compared with is worked out changes the registers of both (end of carDrive).
- A better score can be a wrong program: with `place` and `total` changed over netRaceUpdate came closer and sent the time as the place.
  Run equiv.py on each variant that is taken.
- An inline with a `return FALSE` in the middle jumps to the test of its result; `continue` in the loop itself jumps past it.
- `s32` counter against an unsigned array element: the counter gets a value of its own, lowest on the stack (netRaceSetRates).
- `#pragma opt_propagation off` cannot be taken back in the same file: put that function last (heapOpen).
- Tables of base and class: as an ordinary field `vt` the first store is dropped below offset 0x80 and kept above it, as in hudInit.
- `void *heaps[2] = { NULL, NULL };` clears through a pointer (inetAlloc). An `s64` local is widened at its assignment (routeDistance).

## Corrections to older handovers
- main12: `netRaceSetRates`, `netRaceUpdate` are exact. ov0A: `raceInit`, `raceIntroUpdate` are exact. main05: `routeSearch` is exact.
- `carGetStateCount` was `carGetLastWay`: slot +4C of the second table gives 99, as netCarGetLastWay does.

## Named only after what is done with them
- `unread01`, `unread10`, `unread14`: set and not read. `carDoNothing`: slot +1C, empty for car and hovercraft.

## Names for headers that are not mine
- race.h, Race, f5EC, triggers: every use is triggerSet...; f764, waterPlaces: every use is waterPlaces...
- race.h, Race, f8CC, closedAt: gTime when all were in or 30 s after the first, -1 before
- race.h, RaceRacer, fA8, finishTold: as in racerbase.h. Placement, f14, number: raceFindStart compares it with the number of the place
- race.h, RaceLevel, f08, music: musicStart; f12, sky: trackInit, as touchrace.h; f20, fog: trackPartsSetFog
- race.h, HudPart, f70, playSpeed: hudIconDraw gives it to spritePlay
- game.h, GameState, f20: only set to 0, and compared with 3 in sceneIsLateBoss; purpose not known
