# main01: lots main-01 to main-05

Files under `src/ds/`: `menus/netLobby` (rooms for races with others), `system/gameMain`, `saves/` saveChip, runRecord, `objects/` animPlayer,
camera, `tracks/` trackFile, trackParts (water, moving parts), areaSearch, `drawing/background`, `net/` netSession, netTransfer, netFriends
(play over the internet). Headers: `savechip.h`, `anim.h`, `trackfile.h`, `background.h`, `camera.h`, `netsession.h`.

398 functions, all written: 360 exact, 38 not. `equiv.py`: 36 EQUAL, `friendLobbyUpdate` THIN (its unreached parts read against the
listing: only stack places differ), `bgDrawColumn` reported DIVERGENT only for r0, though it returns nothing and no caller reads it.
No known difference in behaviour. Not exact:

- Registers: `trackDrawMakeList`, `trackTriangleSetNormal`, `runRecordWrite`, `bgFillColumn`, `bgDrawColumn`, `wideBgFillRow`,
  `wideBgFillColumn`, `waterPatchFindTop`, `saveJobNew`, `saveChipInit`, `saveTitleCompare`, `inetGetError`, `animPlayerGetBones`,
  `animBonesBlend`, `areaTreeFindNear`, `areaTreeFindNearLine`, `areaTreeFindNearIn`, `areaTreeFindNearLineIn`.
- Stack places: `friendLobbyUpdate`, `saveDirReadFile`. Two lines the other way round: `joinLobbyOpen`, `saveChipRepair`, `saveKindIsNew`,
  `cameraInit`.
- `cameraControlChange`, `cameraControlKeepPlace`, `cameraBlendLinear`, `cameraBlendSine`, `cameraBlendRound`, `cameraGetPlaces`,
  `cameraGetAngles`: a pointer to a member function is compared; the ROM reads its first word through D_020932EC, its second through 0209332C.
- `bgSetControl` (the ROM reads the register before it shifts), `bgStep`, `bgGetPlace`, `waterPatchGetHeight`, `inetOpen`,
  `inetIsOnline`, `inetIsJoined`: the order in which values are worked out, or which are kept.

## Facts others need

- 02009B04 to 0200A134 is marked SIZE in the listing but is `optimization_level 2` with `opt_common_subs off`; 0200A278 needs the latter too.
- `animStateSetSpeed` and `animStateWrap` are assembler in the ROM (they save r4 and r5 without lr); the C stands beside them.
- D_027E0080 is the `NetSession` under way (table in `netsession.h`), NULL when one plays alone. gInet (0209E360, about 0x290C bytes) is the
  one over the internet; its fields are in `netFriends.cpp`.
- Bg (0x1B0, table 02093194), WideBg (0x2C4, table 020931EC): layers bigger than the hardware's map, one row or column drawn for each step.
- Camera looks at a point or along its own turn, by which member function `view` points at (`cameraIsTurned`).

## Formats

- File on the save chip: 0 sum of the data's bytes, 2 sum of the next 0x14 bytes, 4 kind, 8 number, C "DRKF" (`SaveChip.magic`), 10 serial (-1 deleted),
  then the data from 18. The serial grows with every file. Kinds 1 to 8 each have their own stretch, cut into places of one size.
- Animation file: C bones, 10 where the table of bones begins, 1C frames.
- Track file: 0 blocks, 4 offsets of the blocks, 10 rows of bits (which blocks are seen from each), 14 words in a row, 18 textures,
  1C texture pack, 20 tree of the blocks by place. All offsets are from the file's start.
- Tree: s16 axis, s32 line (high half first), s16 length of the first side; a leaf is minus the count, then block numbers.
- Block: 4 batches, 6 corners, C triangles, 14 corners (s16 x, y, z, 64 to a unit), 18 texture places, 1C colours, 24 origin, 30 move,
  3C box, 6C batches (first, count, flags). A triangle is 0x14: texture, normal, then three 10-bit numbers each for corners, places, colours.
- Backgrounds: characters (count, data), blocks (count, 4 x 4 u16 each), map (width, height, block numbers).
