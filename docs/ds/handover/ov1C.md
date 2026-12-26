# Handover: ov1C (lots ov1-09 to ov1-12)

135 functions, all written: 124 byte exact, 10 equal by `equiv.py`, 1 marked DIVERGENT by a value nobody reads (below).

| File | Holds | Exact |
|---|---|---|
| `src/ds/racing/tajTokens.cpp` | the token challenge: who takes a token, its end | 2 of 3 |
| `src/ds/objects/tajlamp.cpp` | Taj's lamp in the wishes scene: rub, shake, spark | 28 of 28 |
| `src/ds/objects/pushprops.cpp` | hanging and loose props a racer pushes, the smoke column | 21 of 22 |
| `src/ds/objects/grass.cpp` | fields of swaying blades | 5 of 6 |
| `src/ds/objects/taj.cpp` | Taj on the island: path, talk, menu, vehicles, challenges | 36 of 40 |
| `src/ds/objects/tt.cpp` | T.T. on the island after his rescue | 16 of 17 |
| `src/ds/objects/frog.cpp` | the frogs, Drumstick hidden in one, the trail of a flying frog | 16 of 19 |
## What still differs
- `tajTokensUpdate`, `tajUpdate`, `tajTouch`, `tajStandBeside`, `ttTouch`, `frogTapped`, `frogUpdate`, `frogTouch`: comparing the state with a
  pointer to a member. The ROM loads the first word of the constant from the start of the file's constants (`ldr r5, =0x20F70C8 / ldr r5,
  [r5, 0x58]`) and the second through its own address: so the compiler treats a constant written in the comparison itself. An `extern` one is
  loaded twice through its own address. Behaviour is the same.
- `frogTapped`: `equiv.py` reports r0, which is left over; the function returns nothing (`tajTapped` and `ttTapped`, same place, are exact as `void`).
- `tajMenu`: 7 of 1628 halfwords, `back = FALSE` two instructions later. `hangingPropHit`: 4 of 340, one slot of the stack.
- `grassStart`: the zero above the random number is not kept over the loop, which moves the slots.
## For the handbook
- `MATH_Rand32` of `nitro.h` with a constant limit gives `mov r3, r1` where the ROM has `movs r3, 0x0`. `randomBelow` in `hubthings.h` (two
  `return`s, no local: `return (u32) ((s64) (r->x >> 32) * (s64) max >> 32);`) is exact in my files. With a limit that is a variable, use `MATH_Rand32`.
- `self->state != K` with the state copied to the stack and read twice: the state comes from an inline that returns it, `thingState(self) != K`.
- Constants of one source file reached as `[=start + n * 0x80, offset]`: declare them as one `extern const` structure (`tajConstants`).
- `Vec` and four words copied by `ldm / stm / ldr / str` and then word by word: assignment of a whole structure that begins with a `Vec`.
- `a.x = a.z = v` stores z first. `while (p) { if (hit) break; p = next(); }` gives the test twice, `while (p && !hit)` jumps to it.
## Structures (`include/ds/hubthings.h`, self-contained; it overlaps `hub.h`, `hubobjects.h`, `tapobject.h`)
- `HubThing` 48, `DrawnThing` 78, `TapThing` 21C, `HitBody` 44, `ThingKeys` 14, `ThingPath` 34, `GroundHits`, `HubSprite`, `HubTextBox`, `HubPlayer`, `HubCameras`.
- `Taj` (vt 020F6FD0), `ClockTT` (vt 020F707C), `Frog` (vt 020F7148), `FrogTrail` (vt 020F713C), `RaceChallenge`, `TorchChallenge`.
## Facts for others

- `placedGetDistance` returns the way something lies in, as an angle, not a distance.
- Saved flags of `func_0203FC8C`: 1 torches, 2 tokens, 4 car, 8 hovercraft, 0x10 plane; `func_0203FD58(save, 0x80)`: Drumstick is free.
- Balloons Taj asks for: plane 4, hovercraft 6, torches 24, tokens 28. Byte 0x69D of the level: somebody talks to the player.
- The game's mistakes, kept: `Taj.homeYaw` is filled from the scale; the fifth challenge picture is not removed after the choice.
