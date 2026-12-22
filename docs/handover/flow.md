# flow: lots camera01, camera02, level, game01, game02

| file | functions | exact | not exact |
|---|---|---|---|
| `src/drawing/camera.c` | 60 | 48 | cameraInit, screensUpdate, screenIsOn, screenSetBox, cameraDrawView, cameraScissor, spriteDraw, spriteDrawFlat, matrixDrawPair, matrixPush, matrixPop, matrixPrintFixed |
| `src/racing/level.c` | 30 | 26 | levelListInit, levelLoad, levelGetName, levelLoadAi |
| `src/system/game.c` | 59 | 52 | gameFrame, raceUpdate, menuFrame, gameStateInit, gameStateLoadTimes, buffersMake, buffersInit |

All 149 are written in full, 126 byte exact. Behaviour check of the other 23: EQUAL 19, THIN 2, DIVERGENT 2.
`include/gamestate.h` has GameState, LevelReturn and RacerSetup.

## Not EQUAL, and why
- `spriteDrawFlat` DIVERGENT: only in a run whose object argument is 0x04D74D59, taken as a hardware address,
  where the order of the loads counts. An object is never there.
- `buffersMake` DIVERGENT: only for a player index of 0xA11B03CF; the size tables are then read at 0x0479E2EC,
  also taken as hardware. The index is 0 to 3 in the game.
- `cameraDrawView` THIN, 76%: the case for two columns is never reached, since that layout is turned into the one
  for four just before. The other addresses are the compiler's fix of unsigned numbers to float for sizes over
  2^31. Both read against the listing, the same.
- `screensUpdate` THIN, 37%: the runs rarely have a view that is on. Read against the listing, the same.

## Not exact, and why
- Registers or the order of a few loads only: screensUpdate, screenSetBox, matrixPop, matrixDrawPair,
  spriteDraw, spriteDrawFlat, levelLoadAi, gameFrame, menuFrame, gameStateInit. Cause not found.
- raceUpdate: in the first switch the ROM moves the new `held` into its register after storing `next`.
- cameraInit: the ROM adds the index anew for each pointer of the unrolled loop, ours adds 64 to a pointer.
- cameraScissor, levelGetName, matrixPush, screenIsOn, levelListInit, matrixPrintFixed: up to two words more
  or less, copies of an argument or a value between registers.
- gameStateLoadTimes: the ROM's frame is 8 bytes larger; it keeps `vehicle << 2` for all four loads.
- buffersMake, buffersInit: the ROM stores each pointer by its address and reads it again.

## Facts for others
- `Camera.zoom` is the byte at 0x3B. `ModelInstance` 0x16 to 0x1C are s16: the point the head turns about, its tilt.
- `Sprite.baseTexture` is used as the number of frames.
- The perspective number goes out with command 0xB4 (`gSPPerspScale` in camera.c); `gbi.h` has 0xB3 for it.
- Bytes for each entry of the frame's buffers: display list 8, matrices 64, triangles 16, vertices 10.
- `gLevelInfos[].vehicles`: low four bits the vehicles allowed, high four from the header's 0x4E.
- `gSaveRequests` is a set of bits that `src/system/joypad.c` works off; its names are there too.
