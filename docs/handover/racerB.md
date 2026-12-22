# racerB: lots racer06 to racer10

31 functions, 0x8004C0A0 to 0x80055A84, all written; none is missing or cut short.

| File | Functions | Exact |
|---|---|---|
| `src/racing/planehandling.c` | 3 | 2 |
| `src/racing/racerloop.c` | 2 | 0 |
| `src/racing/racerupdate.c` | 4 | 2 |
| `src/racing/car.c` | 20 | 12 |
| `src/racing/racercollide.c` | 2 | 0 |

Behaviour check on the 15 not exact: 13 EQUAL, 1 THIN, 1 DIVERGENT.

- DIVERGENT racerUpdate (0x8004DE38) is not a difference of ours. With racer_1D2 set, func_80049794
  stores a local it never set as velZ (0x8004BC7C); the word there is an old return address, so it is
  0x8004E6E8 in the ROM and the same place of our copy in ours. With the return addresses taken as
  equal in a scratch copy of the checker, the function was EQUAL over 96% of its code.
- THIN racerCollideWheels (0x80054FD0), 87%. Not run: the push by an object (0x800551A8), the squash
  under one (0x800555A8), the wider turn after a push (0x80055938). Read again against the listing.

What keeps the others from exact: loops the ROM unrolls and ours does not (racerInit,
carUpdateWheels, the wheel count in racerCollideWheels); a handle copied to a0 before func_8000488C in
carDrive and carFly; else registers and order. After the second grade one line of racerUpdate changed:
racer_1FF is made a float before the division by 256.

Facts for other areas

- Racer: racer_10, 14, 18, 1C, 20, 24 and 17C are sound handles; racer_34, 74, 78, 7C, 80 are f32.
- Camera: cam_3C to cam_3F are four u8. The header's velX is the camera's height and cam_1C its
  distance; velY, velZ and cam_2C are not speeds either.
- ObjectHeader hdr_5C and hdr_5D are u8 indexes for func_8001E29C (speed table, wheel points).
- `include/racercar.h` holds the pad bits, WRAP_ANGLE, RacerEntry, WheelPoint, Checkpoint, BoostRow.
- racer_2C is the speed backwards: forward is negative.
- func_800521B8 and func_80052188 share D_8011D582 with carDrive: 2 when Z is pressed on surface 12.
- Bugs kept: carDrive tests the surface after its sound took the variable; the loop camera asks for
  zoom 1 twice.
