# main05: lots main-18 to main-21

Files under `src/ds/`: `drawing/` waterWaves, screenWipe; `system/heap`; `effects/` particles, racerGlow, twinTrail, wheelTrail, blast,
bossDust; `racing/routeFinder`; `objects/` roller, itemBalloon, butterfly, ornament, cannon, turntable, seekerBomb, rocketRing,
snowballStart. Headers: `actor.h`, `particles.h`, `homing.h`. Names of data: `config/ds/symbols.d/main05.csv`.

280 functions, all written: 261 exact, the other 19 without a difference in `equiv.py` (17 EQUAL; routeSearch 87% and
itemBalloonStart 89% covered, THIN). No known difference in behaviour. Not exact:

- `wavesInit`: the ROM makes 1.0 as 2.0 shifted right by one, not folded. `rollerUpdate` (1 halfword): 0x2000 added twice.
- `particlesAlloc` (4), `particlesSetVelocityIn` (1), `butterflyPlace` (8), `ringPlace` (9), `routeSearch` (9), `particlesSetPosIn` (14),
  `routeDistance` (18), `butterflySetPicture` (21), `itemBalloonStart` (24), `heapClose` (27), `particlesSetOffsetIn` (34): registers,
  stack places or the order of two lines.
- `heapOpen`, `particlesSetSpread`, `bossDustSetLight`, `ringAttack`: a value kept in another register, and what follows from it.
- `wheelTrailUpdate`, `itemBalloonTake`: a state is compared with a constant that the ROM reads from the start of the state table
  for the function and by its own address for the other word. That needs the table defined in the same file.

## Structures

- `actor.h`: Actor (48), Solid (78, own virtuals from +34), HitBody 44, ActorModel 24, Billboard 18, TextureAnim 0C, PathMover 34, Shadow.
  States are pointers to members: `(self->*self->state)()`.
- `particles.h`: Particles, own fields of a swarm from C8, virtuals spawn +34, step +38, stepAll +3C, copy +40, draw +44.
- `homing.h`: HomingShot: the plain missile of `shot.cpp` with the fields of the ring's rocket and of the seeker bomb.
- Heap: a block's head is 0C (distance back, size, tag, flags: 1 used, 2 kept when the heap is emptied, 4 a heap itself).

## Facts others need

- `heapKeep` (0201FD94) and `heapLetGo` (0201FDB4) set and clear flag 2: a heap that is emptied frees all blocks but the kept ones.
- `Vec none = { 0, 0, 0 };` gives `add r1, sp / str [r1] / str [r1, 4]`; three assignments store through sp.
- A field tested with `&&` gives no 1 or 0 of its own only if it is `_Bool`; so does an inline that returns `bool`.
- `s32 file = -1; fx32 size;`: with calls in between, the first one declared takes the highest register kept over calls.
- `actorRand(max)` in `actor.h` is the generator with a 64-bit product, exact for known and unknown limits.
- Mistakes of the game, kept: `particlesSetOffsetIn` tests against the radius taken three times, `heapOpen` returns with the lock held when there is no room,
  `particlesCompact` leaves one particle when the first is the last, `routeFinderDestroy` takes freed entries out of its list.

## Formats

- Assets by number: 0693 seeker bomb and rocket, 0991 cannonball, 08D5 its glow, 03BF roller, 036B snowball, 03A0 turntable, 03B9 and
  03C8 ornaments, 044D and 047C butterflies, 117C and 117D blast, 0BB4 and 0BB5 racer glow, 03CD to 03D0, 0432 and 140B balloons.
- Setup words 5 to 8 of an object: butterfly field height, radius, kind, count; roller path; cannon and turntable heading (6: scale).
