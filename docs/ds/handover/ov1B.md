# ov1B: 020E8D9C to 020EF4CC (lots ov1-05 to ov1-08)

203 functions, 193 exact, the other 10 EQUAL in `equiv.py`, none THIN or DIVERGENT:
- `objects/`: `rubpad.cpp` 7, `candle.cpp` 21, `ringdoor.cpp` 20 (1 not exact), `fixedthings.cpp` 11, `scratchcard.cpp` 28 (4),
  `trophystatue.cpp` 6, `crossline.cpp` 5, `hubcannon.cpp` 30, `trophydoor.cpp` 21, `portal.cpp` 6
- `racing/`: `hubchallenge.cpp` 17 (4), `tajrace.cpp` 11, `candlerace.cpp` 11 (1), `tokenplaces.cpp` 9

## Not exact, all equal in behaviour

- `ringDoorDraw`, `scratchCardUpdate`, `scratchCardCount`, `challengeCountdown`, `challengeWon`, `challengeLost`, `challengeEnded`,
  `candleRaceRun`: a state is compared with a member constant. The ROM reads the first word as "start of this file's tables + offset",
  the second by its own address; the compiler does so only for tables defined in the file.
- `scratchCardChoose` 7 halfwords: the address of the covers is made a little later in the ROM. `scratchCardBlowCrumbs` 6: a vector is
  cleared before self is saved.

## Structures

- `hubobjects.h`: Thing 48, Drawn, Modelled 184, BigThing 30C, Talker 21C (bubble over it), Sign, Placement, Player and Driver (the table of
  a racer), Input 10, Collider 44, Surface 48, Camera, World, with the prototypes used. `hubthings.h` is another view of the same.
- `hubrace.h`: Challenge AE with 8 virtual functions from +20 (run, won, outro, four for the display, start), Rival, CrossLine, HudPart.
  Kinds: TajRace 104, CandleRace E8, TokenRace C4. `tajTokens.cpp` holds the rest of TokenRace under the name TokenChallenge.

## Facts for others

- `D_027E0C48` is the list of listeners itself, not a pointer to it.
- A value compared after a getter (`static inline Think thingThink(Thing *self) { return self->think; }`) gives the copy on the stack that
  the ROM has before a comparison of states; a plain `self->think` does not.
- The compiler gets it wrong when `thingThink(self->list[i])` stands in a loop: the pointer steps by 2 instead of 4. Pass `self->list[i]` to one
  more `static inline` function. `equiv.py` finds it ("off the alignment").
- The game's own mistakes, kept: `cannonTargetInit` leaves `broken` unset for an unknown kind; `scratchCardDraw` passes a state that was never
  set up.
- States with a number at the end are further copies of one constant.

## Formats

- Things placed on the island: 0x48, 0x49, 0x4A walls for the cannon (progress bits 1, 2, 4); 0x5B candle; 0x5D the line; 0x5E Taj's racer;
  0x73 Taj; 0xA5 place of a token; 0xC3 gate: f14 is 0x32, 0x33 or 0x34 in the first of a ring (car, hover, plane), f18 and f1C the radii.
- Challenges won are the bits 1 candles, 4 car, 8 hover, 0x10 plane (`func_0203FC6C`). Medals: four bits to a world, 1, 2, 4, 8 gold.
- Models: 0x85E to 0x860 walls, 0x868 cannon, 0x88F ball, 0x4E4 trophy door, 0x67F to 0x683 discs, 0x684 to 0x687 metals, 0x9FC scratch card.
- Music 0x44 is a challenge. Candles: 0x708 frames. Prizes of the scratch card: 5, 10, 20 coins.
