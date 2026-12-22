# behaviourB: lots objbehaviour05 to objbehaviour08

80 functions, 0x8003B174 to 0x80042CD0, all written, none cut short; 65 are exact. Files in `src/objects/kinds`, structs in the second half of `include/kinds.h`.

| File | Functions | Exact |
|---|---|---|
| goldenballoon.c | 3 | 2 |
| doors.c (doors, triggers, bridges) | 10 | 8 |
| bananas.c | 8 | 7 |
| collectables.c (silver coins, keys, weapon balloons) | 9 | 8 |
| weapons.c | 10 | 6 |
| surroundings.c (scrolling textures, buoy, log, weather, flare) | 12 | 10 |
| butterfly.c | 2 | 0 |
| musicfades.c, frog.c | 5 | 3 |
| markers.c, emitters.c, soundplaces.c | 17 | 17 |
| animatedthings.c (boost, level's name) | 4 | 4 |

Behaviour check on the 15 not exact: 15 EQUAL, none THIN or DIVERGENT. No difference is known.

What keeps the 15 from exact
- registers only: goldenBalloonUpdate, bananaThiefUpdate, rocketFlyHoming, texScrollUpdate, weatherZoneUpdate,
  butterflyUpdate; rocketUpdateSound has one compare with its operands the other way round
- doorUpdate, ttDoorUpdate: the ROM loads the text signed and cuts it to u8 apart, and copies the sound's
  handle to a0; ours does each in one step
- weaponBalloonUpdate: the ROM holds the constant 1 in a register
- rocketUpdate, trapUpdate: the ROM keeps `reach` and `props` in other places over the branches and calls
- butterflyInit: the ROM ends the loop over the corners by count, ours by address
- musicFadeInit: ours unrolls the loop over the model's corners, the ROM does not
- frogUpdate: the ROM keeps two distances and the 0.0f in saved registers

Facts for other areas
- `(s16) y + 36` stored to an s16 leaves no code but moves the temporaries: that spelling, `& 0x3F` before
  `<< 10` for an angle, and int factors (`* 2`, `/ 64`) made about ten functions exact.
- func_8003FC44 (place, object, sound, size, setting) makes every explosion and puff of smoke.
- WeaponState: target, owner, the racer it homes on, sound at 0x1C; types 0 and 1 are rockets, 2 a mine,
  3 an oil slick, 10 a bubble. TrapProps lies over prop0 and prop1.
- A door's, trigger's or balloon's bit in the level's flags is 0x10000 << its number.
- A silver coin's prop0 has a bit for each player who has it; 3 means that it is not there.
- Bugs kept: a ramp at rest stops its sound each frame and never forgets the handle.
- goldenBalloonUpdate reads a word of the cartridge (0xA0000284): if it is not the ROM's own, no balloon can be taken.
