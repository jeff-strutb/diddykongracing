# Second pass, group P03: characters, titles, track drawing, front menu, saved things, shop, touch screen, exits, makers of levels

224 functions in 10 sources: 222 byte exact (216 before), the other two EQUAL in `equiv.py`. No address name is left in them.

## Still not exact
- `shopDrawList` (10 halfwords): `item` and the running `i * ROW_HEIGHT` have changed places on the stack (ROM: 0xC and 0x10). The compiler gives
  its own running value the last place; an explicit `row` gets the right one, but is then set before the test of the loop and not after it.
- `editorFollowDots` (one halfword too short, the rest the same): `end = reached > lastDot ? reached : dotCount` has in the ROM a branch to the
  very next instruction after `mov r0, r2`. `if` and `else`, an inline and other types give no such branch.

## Facts for others
- **An integer type that is not quite the same keeps a copy.** `s32` is `int` here. A parameter of a `static inline`, or a local, that is `long`, `u32`
  or an `enum` keeps a register of its own where an `s32` is replaced by the value it was given: `u32 radius` in `circlePos` (`iconRingPos`:
  the radius in a register, the angle on the stack); `HexPiece piece = (HexPiece) pieces[i];` before a call with `piece >> 1`
  (`trackMakeThumbnail`: loaded before the argument on the stack, shifted after it); `long from, long to` in `editorPassDots`.
- Two loops with one counter declared before both, `s32 i;`: the compiler's own pointer of the second loop comes before `i` in the registers
  (`shopStart`). With `for (s32 i = 0; ...)` twice it is the other way round. So the rule "a counter belongs to its loop" has exceptions.
- A comparison of a state that stands alone in an `if` reads the state's function again before the test for NULL; one of several joined by `&&` does
  not. For tables shared by several sources write the second reading out: `((const Method *) &self->step)->fn == NULL` in place of `now->fn`
  (`STEP_IS_ALONE` in `editortrack.cpp`). `self->step == CONSTANT` with the constant defined in the source gives the same code.
- `-(x - oldX)` after `y - oldY`, the values declared in the order they are worked out: `touchLineIsHit`.

## Corrections to older handovers
- main03 (`touchLineIsHit`), main12 (`shopGoBack`, `shopStart`), ov2C (`editorUpdateLesson`, `trackMakeThumbnail`), ov2D (`iconRingPos`): exact now.
- characterSelect: 16 to 18 of a `GridPlace` are the three rows of stars, not two bytes and a word.
- The rows `levelMakersF....` with their `First` and `Link` (ov0C.csv, aliases.csv) are not used by any source now; the rows can go. Each maker has
  the name of its level: `forwardAncientLakeMaker`, `...Info`, `...Link`, the rows `raceMakers1` to `4`, `touchMakers1` to `6`.

## Names for headers that are not mine (hubExit.cpp uses these fields)
- hub.h: HubReturn, f00, `next`: a vehicle is given it as its `pathNode`; the `RacerPathNode` of racecontrol.h has `next` there
- hub.h: HubReturn, f10, `way`: the same; racerAi.cpp looks for the next node by it
- hub.h: HubReturn, f14, `size`: the same; hovercraft.cpp takes half of it as the height
- hub.h: HubReturn, f18, `choice`: the same; racerAi.cpp hands it to racerTakesOneWay
- hub.h: HubReturn, f1D, `speed`: the same; car.cpp: 16 is the full one, 255 no limit
- hub.h: HubPlace, f14 f18 f1C: way, size and choice for a record of kind 6D only; the words mean something else for other kinds
- hub.h and racercore.h: HubPlayer and Racer, f7E6, `beforeExit`: 1 from racerInit, 0 when an exit or a world is entered; no code loads its offset to read it
