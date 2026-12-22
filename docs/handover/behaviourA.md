# behaviourA: lots objbehaviour01 to objbehaviour04

90 functions, 0x80033CC0 to 0x8003B058, all written, none cut short; 74 are exact. Files in `src/objects/kinds`, structs in `include/kinds.h`.

| File | Functions | Exact |
|---|---|---|
| scenery.c, effectbox.c | 6 | 6 |
| lasers.c | 6 | 3 |
| hubplaces.c | 6 | 5 |
| eggs.c, zippers.c | 9 | 9 |
| racemarkers.c | 6 | 3 |
| fish.c, textureanimator.c | 4 | 1 |
| animated.c | 21 | 18 |
| smoke.c | 10 | 9 |
| gates.c | 13 | 13 |
| timekeeper.c | 3 | 2 |
| parkwarden.c | 6 | 5 |

Behaviour check on the 16 not exact: 16 EQUAL, none THIN or DIVERGENT. No difference is known.

What keeps the 16 from exact, as of the second grade (a few lines changed after it):
- registers or temporaries only: shotLoop, laserGunLoop, ghostLoop, characterFlagInit,
  characterFlagLoop, animatorLoop, animationInit, solidNoisyLoop, trophyCabinetLoop, fishLoop
- laserBoltLoop: the ROM keeps `gone` in a register and stores it around calls; ours stays in memory
- fishInit: ours ends the loop over the corners by address, the ROM by count
- characterSelectLoop: ours holds the constant 1 in a saved register
- explosionInit: ours loads the entry again; timekeeperLoop, wardenLoop: size of the frame and order

Facts for other areas
- A `& 0xFF` on a u8 field before a shift or a float, and an int divisor (`scale /= 64`), are what the
  ROM shows in nearly every init: they drop the unsigned fix and keep the division.
- Walker (T.T. and the park warden): nodes at 0x0C, fog to give back at 0x11 and 0x20, music at 0x28.
- AnimationEntry and AnimatedData: the entry of an animation step and the data of what it moves.
- Gate: a plane, a radius and at 0x14 the exit's kind (s8) or the vehicle (u8).
- racer_1D6 is the vehicle; a gate of kind 0 gives racer_1D7 back. racer_193 counts hatched eggs in
  the egg challenge, laps elsewhere. racer_108 holds the exit object as a number.
- D_8011D4E0 to D_8011D4E2 belong to the warden; talkerHeight (0x8003ACAC) is read by the camera.
- Bugs kept: both walkers set an angle past half a turn to 0xFFFF instead of turning it back; the
  texture animator uses the width for the height and first moves by 0x20000 frames; infoPointLoop
  reads the racer's header without a NULL check.
