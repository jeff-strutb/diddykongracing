# effects: lots weather01, weather02, particles01 to particles03

84 functions, 0x800AB1F0 to 0x800B490C, all written, none cut short; 68 are exact. Files in `src/effects`, headers `include/particle.h` and `include/weather.h`.

| File | Functions | Exact | Not exact |
|---|---|---|---|
| weather.c | 10 | 7 | weatherStart, snowMakeSway, snowDraw |
| lensflare.c | 8 | 7 | flareDraw |
| rain.c | 10 | 8 | rainSplashes, rainDrawLayer |
| particlesetup.c | 14 | 13 | particlesInit |
| emitters.c | 9 | 7 | emittersScrollTextures, emittersUpdateRacer |
| particlemake.c | 8 | 8 | |
| particlemotion.c | 9 | 8 | particleAnimate |
| particledraw.c | 3 | 1 | particleDraw, particleBuildTrail |
| emittertable.c | 8 | 6 | emitterRaiseOpacity, emitterLowerOpacity |
| bytestring.c | 5 | 3 | bytesCompare, bytesCompareCount |

Behaviour check on the 16 not exact: 13 EQUAL, 2 THIN, 1 DIVERGENT.
- weatherStart (DIVERGENT): the run that differs has a kind far below zero, so the row lies over gSnow itself. The ROM reads some fields before it stores, ours after. In 597 runs with kinds 0, 1, 2 and 5 it is equal. What is left unreached is the odd part of an unrolled loop, which a count times 4 never enters.
- flareDraw, rainSplashes (THIN): made-up states seldom get past the first tests. With states that hold together (a scratch copy of the checker, not in the tree) both are equal, 98% and 99% reached.

What keeps the 16 from exact
- weatherStart: the ROM stores to gSnow through a base register, ours by absolute address.
- rainSplashes: 4 words, the place of one addition and one load in a delay slot.
- snowMakeSway, particleAnimate, emittersScrollTextures, the two opacity functions: same size, a few words differ, mostly registers.
- the others: size and order of loads or temporaries; the cause is not known.

Facts for other areas
- Particle shares the head of Object and sits in the same object lists; Transform.flags bit 0x8000 tells it apart (behaviorId -1).
- Sprite.baseTexture (offset 0), as particles use it, is the number of frames.
- Object.particleEmitters (0x6C) is an array of ParticleEmitter, 0x20 bytes each; Object.particleFlags has a bit per emitter; Object.obj_1A counts the emitters that are on.
- racer_1DC to racer_1DF: surface under each wheel, 255 for none. racer_1D6 is the vehicle, racer_16E the sideways slide.
- `include/weather.h` is new and holds the weather, flare and rain prototypes. It was written without first looking for one by another writer: check that nothing was lost there.
- Bugs kept: weatherSetDepth compares the old values; snowBuildVertices goes one index too far; rainFree clears D_800E2C88 instead of the pointers; emittersInit never counts the last description; particleFitQuad writes the width for one height; particleMake adds sourceRoll as its step.
