# main12: 02050CB8 to 020579A4 (lots main-47 to main-50)

282 functions, 267 exact, the other 15 EQUAL in `equiv.py`, none THIN or DIVERGENT:
- `menus/voicerecorder.cpp` 18 (3 not exact), `menus/textbox.cpp` 30 (2), `menus/shop.cpp` 20 (3), `menus/yesno.cpp` 7
- `objects/touchplate.cpp` 9, `net/netrace.cpp` 30 (2), `saves/recordkey.cpp` 6
- `racing/coursepath.cpp` 25, `racing/hud.cpp` 57 (3), `racing/hudwidgets.cpp` 80 (2)

## Not exact, all equal in behaviour

- `recorderIsLeaving`, `recorderIsOpening`, `recorderIsReopening`, `textBoxOpen`, `textBoxNextPage`, `shopGoBack`, `hudFindKind`: the
  ROM reads a constant as "start of this file's tables + offset", which the compiler does only for tables defined in the file.
  The six that compare states also copy the state to the stack first.
- `netRaceSetRates` 63 halfwords: only the stack places; the outer counter lies lowest in the ROM. `netRaceUpdate` 91: the pointer to
  the lap times is kept in a register, which moves the stack by 4. `shopDrawList` 10: two stack places changed over.
- `shopStart` 9, `hudHeldTell` 13, `hudInit` 31, `hudIconMeasure`: other registers. `hudWidgetUpdate` 6: order of two loads and stores.

## Structures

- `menuparts.h`: Actor, Sprite, Message, Font, KeyListener as this code sees them, with the prototypes of the functions they use.
- `hudwidget.h`: HudWidget 80 with 10 virtual functions, HudKind, HudPart 1C, Hud 308. Classes by number: 0 number, 1 fraction,
  2 clock, 3 text, 4 pair, 5 icon, 6 place, 7 item, 8 gauge, 9 held items, 10 plate of a racer. `hudparts.cpp` has its own view of the
  same objects: its HudPart is HudWidget, its HudSpot is HudPart.
- `textbox.h`: TextBox CC and ChoiceBox. `yesno.h`: YesNo. `coursepath.h`: CoursePath, PathNode 5C, PathItem 20. `NetRace` AC.

## Facts for others

- The game's own mistakes, kept: `coursePathWithin` throws the limited value away; `netRaceSendResult` writes the retired bits at 55 and
  so over the last lap; `coursePathFree` clears a list whose items are freed already; `hudFractionHide` leaves the number.
- `hudSend(kind, what, value)` speaks to the display: 0 to 2 set, add, subtract a number, 3 show, 4 hide.
- `D_027E0B9C`: race over the internet; `D_020D0C40`: why the connection ended; `D_020D2E10`: open, and the bits of who has left.
- A member state passed to `func_0200E568` in a loop: declare it `extern ActorState` without `const`, or it is moved out of the loop.
- Args are read from right to left: `inline vecSet(&v, x, 0, z)` gives the ROM's order (z first) where three assignments do not.
- A `while` that the ROM does not turn round (test at the top, jump back): `for (;;) { if (!...) break; ... }`.
- `for (p = first; p; p = p->next) if (p->x == t[i]) break;` takes `t[i]` out of the loop, a `while` with `&&` does not.

## Formats

- Shop: `shopItems` 0209A270, 22 of 10 bytes: s32 icon, s16 name, s16 text, u16 price, u8 secret, s32 flag (-1 none).
- Voices: 8 bit signed, 8000 a second, 2 seconds; the header is 10 bytes with rate at 4, size at 8, start of the samples at D.
- Path of a course: things 0x37, linked in a ring; f18 is 1 for the first and 2 for the last; linked 0x6D and 0x70 are items.
