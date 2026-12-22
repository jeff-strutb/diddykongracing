# water: lots tracks05, tracks06, waves01 to waves04

57 functions, all written, none cut short; 23 are exact. Files in `src/tracks`, structs in `include/waves.h`.

| File | Functions | Exact |
|---|---|---|
| wavesetup.c | 4 | 3 |
| waves.c (view, patches, triangles, drawing, height at a point) | 10 | 4 |
| waveblocks.c (what the level's model says about the water) | 5 | 1 |
| wavetriangles.c (for shadows and moving things) | 3 | 1 |
| swells.c | 8 | 2 |
| transitionflags.c | 3 | 2 |
| shadows.c | 13 | 4 |
| fog.c | 9 | 5 |
| blockplanes.c | 2 | 1 |

Behaviour check on the 34 not exact: 31 EQUAL, 3 THIN, none DIVERGENT. The parts of the THIN ones no run reached were read against the listing and agree: swellHeightAt (a swell along one way, left of its middle), swellAdd and wavePowerUpdate (conversions of numbers too large for a signed word). No difference is known.

What keeps the 34 from exact
- under ten words: wavesFindTexture 2 (one register), wavesMakeEdges 7 and fogSet 6 (order of a few lines)
- registers only, or nearly: transitionActive, swellMove, swellsUpdate, shadowCutWaves, shadowBoxTouches
- same size, homes or order differ: wavesPlacePatches, wavePowerUpdate, shadowBuildMesh, fogChangerUpdate
- shadowSetHeights: the ROM turns its second loop round, ours loads the count again each time
- the rest differ in size by up to 22 words, wavesUpdate the most; frames and spilled values

Facts for other areas
- ObjectHeader 0x42 and 0x44 are the least and greatest height a shadow falls on, 0x46 and 0x48 (`drawDistance`) the same for the water effect; 0x4C and 0x4A are where a shadow begins to fade and ends.
- ShadowData 0x0C is two s16, the texture's frame and its step; `include/game.h` was split so.
- Entries: a swell has u8 speed 0x08, u8 angle 0x09, u16 radius 0x0A, height 0x0C, length 0x0E, u8 along x 0x10, along z 0x11; the wave power object has u16 radius 0x08, power 0x0A, time 0x0C.
- func_800707C4 is the sine and func_800707F8 the cosine of an s16 angle.
- func_800BE654 (waveTrackMake) gives a WaveTrack to follow; func_800BEEB4 asks it for the height.

Bugs kept
- swellRemove clears the owner numbered by the last column; swellAdd leaves its place taken when it returns NULL; a swell along z takes its side from x.
- waveTrianglesIn divides z by the tile's width and counts a row of depths one short.
- waveTextureLoad leaves the mask unset for other widths; wavesAddBlock reads one patch past the end.
- shadowDraw's last test compares its flags with 2, which they never are.
