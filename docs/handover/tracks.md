# tracks: lots tracks01 to tracks04

47 functions, 0x800249E0 to 0x8002C954, all written; 26 exact.

| File | Functions | Exact | Not exact |
|---|---|---|---|
| `src/tracks/trackdraw.c` | 3 | 2 | trackDraw |
| `src/tracks/void.c` | 8 | 2 | voidAlloc, voidDraw, voidAddBox, voidAddBlock, voidFillStrip, voidAddWall |
| `src/tracks/trackcamera.c` | 2 | 0 | trackCameraBehindWall, ttCamUpdate |
| `src/tracks/sky.c` | 6 | 4 | skyDrawPlane, skyDrawColours |
| `src/tracks/blocks.c` | 19 | 14 | blockDraw, blockAt, blockInView, trackObjectInView, blockSetVisible |
| `src/tracks/heights.c` | 4 | 1 | surfaceFindWater, surfaceHeightsAt, blockHeightsAt |
| `src/tracks/levelload.c` | 5 | 3 | trackLoadLevel, blockFindCells |

Behaviour check on the 21 not exact: 19 EQUAL, 0 THIN, 2 DIVERGENT. Neither is a real difference:

- skyDrawPlane: the state has random corner numbers in the table at 0x800DC92C, so both read past
  their arrays. With the table as the ROM has it (scratch copy of the checker): EQUAL, 306 runs, 100%.
- trackLoadLevel: only the "TrackMem overflow" message, called with two arguments; the checker also
  compares a2, which holds what was left there. Equal in the 155 runs before that one.

What keeps the others from exact
- Frame or homes only: blockInView (2 words; 40 bytes of frame we cannot name), voidDraw (16 bytes).
- Order only: voidFillStrip (4 words). trackDraw: the ROM keeps `<` in the loop over 7 colour cycles.
- Registers: blockAt, blockSetVisible, voidAddBox, voidAlloc, ttCamUpdate, trackLoadLevel,
  blockFindCells, blockHeightsAt, surfaceFindWater (and y loaded early in the second loop copy).
- Constants or addresses taken out of loops differently: surfaceHeightsAt, blockDraw.
- Conversions shared or scheduled differently: skyDrawPlane, skyDrawColours, voidAddWall,
  voidAddBlock, trackCameraBehindWall, trackObjectInView.

Facts for other areas
- `include/level.h`: LevelHeader, LevelModel, LevelBlock, TriangleBatch, CollisionFacet, Plane,
  BlockTreeNode, SurfaceHeight, the void's buffers, gSPVertices and gSPTriangles.
- `racer.h`: racer_1F7 is u8 (always loaded with lbu). Object.obj_34 is the radius for the view test.
- An entry of gHitList above 0 is a block's address without its top bit, else a facet's address.
- blockGet and blockGetBounds let the number just past the last through; a water height of -10000
  means none; func_8002CC30 returns the bytes it used. blocksOverPoint has no limit on its list.
- 0x8011D320, 338 and 350 are the shadow buffers; I left them unnamed.
