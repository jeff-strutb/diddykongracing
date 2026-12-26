# main04: main 020184F8 to 0201F058, 370 functions

349 are byte exact and tagged `@implements`, 21 are `@draft`. equiv: EXACT 349, EQUAL 21, nothing DIVERGENT or THIN.
No known difference in behaviour.

## Files
- drawing/drawbudget (8): detail by distance, and turns. drawing/scene (35, 1 draft): lists of what is drawn, views, a picture square.
- drawing/framemodel (32, 3 drafts): scenes played from a file. drawing/tileimage (10, 3 drafts): pictures to tiles and textures.
- objects/collider (18, 1 draft), objects/trigger (51), objects/waterplaces (7). system/rumble (11).
- math/bits (12): hand-written ARM is `asm`, with C under DS_NO_ASM. math/spline (32, 1 draft): the paths things follow.
- audio/sounddriver (33), microphone (31, 5 drafts), soundbank (19, 3 drafts), music (23), soundeffects (48, 4 drafts).

## What differs in the drafts
- Only registers or stack slots: 0201C030, 0201C120, 0201C15C, 0201C1A8, 0201C2CC, 0201C8E4, 0201D638, 0201E024, 0201E0A4, 0201B198.
- Order of a load or store: 02018F4C, 02019F14, 0201AD60, 0201E78C. The ROM makes the zero twice: 0201A590.
- 0201922C: the ROM branches, ours is conditional. 0201A350: `k * 4` is worked out in the loop, ours walks a pointer.
- 0201B208: the ROM adds 4 + 0x14 while it runs. 0201DB3C: ORs 4 and 0x10000 one by one. 0201CCDC: `at + 1` is a value of its own.
- 0201CA00: a copy of `at << 8` before the kind is put in.
- The loops of 0201EA2C and 0201EBE8 look like the size setting; both are exact with speed.

## Structures (include/ds)
- scene.h: SceneItem 28, SceneList, SceneView, Scene (main at vt_02095E20). collider.h: Collider 44, tables 02095E40 cylinder,
  02095E78 ball; ColliderList 18. trigger.h: conditions, actions, zones (vt_02095E94 on).
- sound.h: Sound 3C0 at 020D00B4, SoundWork around it at 020D00AC, SoundSave 2348 (parts 4 and 5 of a saved state).
- spline.h: Spline 34 (also `ObjectPath` and a boss at +7C), SplineSample 34, PathNode kind 12 of the level's places.
- framemodel.cpp: FrameModel 94, FrameModelPart, FrameProp 88 with two tables. waterplaces.cpp: WaterPlaces 24, Water 40.

## Facts for others
- A hit test answers 32.32 time; never is -1.0, that is FFFFFFFF_00000000 and not -1.
- rumbleStartHard, Light, Short, Weak take (seconds, priority): the first is a fx32 time, a lower priority wins.
- Number of a sound: bits 0-1 kind, 2-3 has a place, 4-7 player, 8-15 count, 16-31 groups. 0 is none.
- 0208C9C8 is not a virtual table: pairs for sequence and wave, set volume and is used.
- Mistakes of the game, each in its header: no weaker player is ever found, shadows are paid from the cars' budget,
  a path goes toward the start of its last segment past the last sample, the failed background frees at +4.

## Formats
- Scene file (framemodel): s16 parts, rate, frames, bones, props, camera bone, frames in a piece, 0; then offsets of parts,
  props, pieces, parents. A piece is LZ8, then RL8; every even word has its bytes turned round; the order is bone, number (place,
  angle, scale), frame. The first frame is whole, later ones are differences.
- Level sound list: s16 count and that many numbers, then a count and the effects.
