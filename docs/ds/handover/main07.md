# main07: lots main-27 to main-30

Files: `src/ds/objects/shot.cpp`, `slick.cpp`, `key.cpp`, `pickup.cpp`, `spinner.cpp`, `seekmine.cpp`,
`src/ds/effects/shotsmoke.cpp`, `shield.cpp`, `groundmark.cpp`, `src/ds/racing/hovercraft.cpp`, `racer.cpp`, `weapon.cpp`,
`include/ds/courseobject.h`, `pickup.h`, `shot.h`, `racercore.h`, `config/ds/symbols.d/main07.csv`.

220 functions, all written: 216 exact, the other 4 EQUAL in `equiv.py`. No known difference in behaviour. Not exact:

- `shotMessage` (0202EACC), `spinnerUpdate` (02033610): the step is compared with an entry of the table of steps. The ROM
  reads its first word through the start of the table and the second through the entry; ours reads both through the entry.
- `shotMessage` too, and `shotHit` (0202EF88, 5 halfwords): the ROM loads the missile's `hitFlags` before the target's.
- `racerStart` (02034B18, 2 halfwords): the fifth argument of func_0205985C is stored one instruction early.

## Structures

- `courseobject.h`: CourseObject, the base of everything on the course; ObjectStep, Collider, Scene.
- `racercore.h`: RacerCore 0x8B0, the base of all vehicles, with its virtual functions to +104. Hover 0xD54 (`hovercraft.cpp`).
- `pickup.h`: Pickup, the base of Slick and SeekMine. `shot.h`: Shot, the base of the missiles.

## Facts others need

- The field +18 of a CourseObject is a C++ pointer to member. It is called `(self->*self->step)()` and given by value to
  func_0200E568. A value {offset, 1} is a virtual function by its place in the table.
- `(s64) ((u64) r->x >> 32) * max >> 32` gives the ROM's random number exactly (`movs r2 / movs r1, 0 / movs r3, 0`):
  `randomBelow` in `courseobject.h`. `MATH_Rand32` of `nitro.h` gives `mov r3, r1`.
- `bl playersGetLocal / cmp r0, r4` with the id loaded before the call: `playersGetLocal() == objectGetId(self)`, an inline
  function. Without it the compare is turned round or the id is loaded late.
- `movs r1, 0 / subs r0, r1, r0` after a call that gives 64 bits: `(fx32) (0LL - x)`; `-x` gives `rsbs`.
- A jump table whose targets are all the same: a local set to the same constant in each case, not set before, used after.
- `if (!a) x = b ? -x : 0;` and the same with nested `if` and a second local give all registers of the block differently.
- A loop over a member array without a test before it: `do { } while (p < end)`.
- `src/ds/objects/mine.cpp` is another writer's. For a moment a file of mine had that name; mine is now `seekmine.cpp`.

## The game's own mistakes, kept

- `hoverUpdateWheelFall`, three wheels: asks bit 8 for wheel 1 as well as for wheel 3.
- `hoverDrive`: under a ceiling the gap is divided as whole numbers, so the upward speed is always 0 there; one sine is
  worked out and not used. `hoverHitWall`: a dot product that is not used.
- `spinnerStepRub`: stops its sound only when the sound no longer plays.
- `racerFireShot`: one argument is not set for a vehicle that is none of the nine kinds.
