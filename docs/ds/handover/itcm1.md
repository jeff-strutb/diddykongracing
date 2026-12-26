# itcm1: lots itcm-01, itcm-03, itcm-04

126 functions: 116 byte exact, 10 not. By `equiv.py` 8 of the 10 are EQUAL and 2 THIN (`surfaceHitsRepeat` 67%, `collidersRun` 50%
of the code reached). No known difference in behaviour.

| File | Holds | Exact |
|---|---|---|
| `src/ds/tracks/surfaceHit.cpp`, `include/ds/surface.h` | what a line, a ball or a point meets on the track | 25 of 28 |
| `src/ds/tracks/surfaceTest.cpp`, `sceneIsRace.cpp` | which surfaces count; which scenes are races | 8 of 8, 3 of 3 |
| `src/ds/math/vecAngle.cpp`, `bitField.cpp` | vectors, angles; numbers packed in bits | 23 of 23, 3 of 3 |
| `src/ds/system/cpuCopy.cpp`, `interrupts.cpp` | copying; the interrupts of picture and line | 1 of 1, 4 of 4 |
| `src/ds/drawing/boneAnim.cpp`, `listCommands.cpp` | animation frames to matrices; commands into lists | 0 of 2, 15 of 15 |
| `src/ds/drawing/displayList.cpp`, `sceneCull.cpp` | the queues of display lists; what can be seen | 14 of 16, 3 of 4 |
| `src/ds/drawing/billboard.cpp`, `shadow.cpp` | flat pictures, particles; shadows | 6 of 6, 4 of 4 |
| `src/ds/objects/colliderRun.cpp` | all colliders run into each other, once a frame | 7 of 8 |
| `src/ds/racing/racerMove.cpp` | a racer's step: walls, wheels, water, leaning | 0 of 1 |

## Not exact
- Registers only: `surfaceHitsAdd`, `bonePlayerGetMatrices`, `drawListsSendTail`, `boxIsInView`. Also order: `boneFileGetFrame`,
  `keptListFree`, `surfaceHitsRepeat`, `collidersRun` (two `mov`). `areaHitRay`: a branch where the ROM has `addeq`.
- `racerMove`: loop counters take other registers in five loops; two stack places are changed round.

## Facts for others
- The functions 01FF8BE0 to 01FF94CC are marked SIZE but are speed: an inline with an `asm` block keeps the compiler from turning
  their loops round. Without the pragma and with the block (`cellsMeet`) they come out exact.
- `ands / moveq 1 / movne 0` came from no C tried; `surfaceTest.cpp` has it in `asm` with C beside it. `surfacefilters.cpp` has 8 like it.
- `#pragma dont_inline on` keeps small functions as calls. It also makes calls of `Vec` copies: put it round as little as possible.
- Collider virtuals +0C `hit`, +10 `moved`; fields 28 flags (1 off, 2 only touch), 30 kind: not in `collider.h` yet.
- `Area`, `TriangleGroup`, `Triangle` are `TrackBlock`, `TrackBatch`, `TrackTriangle` of `trackfile.h`.
- Mistakes of the game, kept: corners shifted before they are fetched (`triangleIsNear`); a place on the track against corners in the
  area (`areaTreeCollectNear`); an area compared before it is set (`surfaceHitsRepeat`); a number lost when the heap is full
  (`keptListBegin`); the time of a touch never stored (`collidersTryPairs`).
- `func_01FFF630` (scenes 3D to 50, C8 to CB, the third of each track) has no name: its purpose is not known.

## Formats
- Track block: groups of triangles (first, count, flags, cells). Cells: 8 slices of y in the low byte, 8 of z in the next, 16 of x above.
  A corner is 1/64 of its place from the origin; a triangle has three numbers of 10 bits and its axis on top.
- Animation file: 00 flags (low three bits the packing, 8000 no sizes), 0C bones, 10 parents, 20 bytes of a frame, 24 frames, 28 bits of
  a frame. Packing 0: whole. 1: numbers with the widths at 2A, 2C, 2E. 2: numbers of entries (widths 2C, 30, 34) in tables of places,
  turns and sizes (38, 3C, 40 from the frames on; widths 2A, 2E, 32); size 0 is one.
