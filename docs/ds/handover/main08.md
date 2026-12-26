# main08: the racer that all vehicles share

main 020356C0 to 0203C2A8, all in `src/ds/racing/`; the class with its offsets is in `include/ds/racerbase.h`.

- `racerItems.cpp`: the five items, giving, using and losing them, magnet, auras, bubble, spinning out, the ghost's record.
- `racerAi.cpp`: how the computer picks its way and when it uses an item.
- `racerUpdate.cpp`: one frame of the drive, chutes, slipstream, boost, what a hit does, squashing, setting down on the course.
- `racerHits.cpp`: what happens when it meets something, lives, dust, trail, sound, look, speeds.
- `racerPad.cpp`: the pad, its tape and the mirrored tracks.
- `racerDriver.cpp`: head, tail and ears, the wheels, the messages over the network, sliding off walls, the driver's moves.

133 functions, all written, 125 exact. The other 8 behave the same; equiv.py says EQUAL for all but `racerPlaceOnGround`:

- `racerPlaceOnGround`: the ROM keeps `self` on the stack. equiv.py calls it DIVERGENT for r3 at the call of `areaTreeHitRay`, which
  takes three arguments: r3 is a left over register there. The rest was compared by hand.
- `racerUseItem`: the ROM reads `item` again for the message, ours keeps it. Tried: getters, a struct in between, the head first.
- `racerSendWay`: the ROM keeps the `RacerTold` in memory, ours in registers.
- `racerTurnEars`, `racerTurnTail`: which value has a register. `racerSetDust`, `racerSendState`, `racerUpdateWheel`: order of two loads
  or stores.

## Facts for others

- "Is this the player here": `playersGetLocal() == racerGetPlayer(self)` with an inline getter gives `ldr rX` before the call and
  `cmp r0, rX`; the other way round `cmp rX, r0`. A plain field or a local gives other code.
- An inline that returns `bool` or `BOOL` makes the value (`movs 1 / b / movs 0 / cmp`), also in an `if`.
- `x += step` with `step` worked out first and x loaded after it: give `step` its value in two statements that use itself.
- Locals on the stack without an address lie in reverse order of declaration; what is declared last gets its register first.
- `racerbase.h` has its own `Racer`; the vehicles' headers have theirs with the same offsets.
- `D_027E0BCC` is what is played: 0x80 the eggs, 0x81 and 0x82 the games with lives, 0x83 the one where the racer pulls things.
- `racerShowGhostName` copies the ghost's name into the table of names, `racerFinishGhost` the other way.

## Mistakes of the game, kept

`racerPlaceFlame`: a flame that is off goes to a random place. `racerPlaceSpheres`: the front sphere is set twice, the back one never.
`racerUpdateHits`: a hit with nobody behind it reads the name of nobody. `racerUpdateWheels`: `&&` for `&`, so on water one wheel
on the ground rests all. `racerUpdateTrail`: the absolute value of a comparison.
