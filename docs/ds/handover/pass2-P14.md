# Second pass, group P14: backgrounds, models, made pictures, voice recorder, course map, start play, wish track

344 functions in 14 sources, 321 byte exact (315 before). `equiv.py`: 321 EXACT, 21 EQUAL, 1 THIN, 1 DIVERGENT.

## Not exact, with the halfwords that differ
- `surfacefilters.cpp`, eight functions: one instruction each, the ROM has `ands r0`, C gives `tst`. surfaceTest.cpp has asm for the same.
- `bgDrawColumn` 51: registers. DIVERGENT only in r0, which it leaves behind; it returns nothing and no caller looks at it.
- `bgSetControl` 136: order in which the parts of the register are loaded. `mapUpdateBackground` 23: `whichBefore` is loaded first.
- `bgFillColumn` 16, `wideBgFillColumn` 91, `wideBgFillRow` 190: registers. `bgGetPlace` 37: the ROM shifts x before it tests y.
- `backdropFind` 20: the ROM loads the address of the table twice.
- `modelDrawJoints` 489: the ROM keeps `joints` on the stack and negates it again at the end, ours keeps the negative number.
- `mapFit` 5: two places on the stack swapped. `pixelSetKeeping` 5: order of the last load and mask.
- `imageMakeBackground` 13: order of the stores at the start. `imageMakeTiles` 27: registers, and a store of the file comes earlier.
- `imageMakeTextureFile` 37: the ROM adds 4 and 0x14 at run time, ours folds them.
- `wishTrackMake` 129: places on the stack, and one load earlier. equiv ran 81% of it; the rest is compared by the listing only.
- `#pragma opt_propagation off` makes `bgSetControl` and `mapUpdateBackground` exact. That came from trying settings one after the
  other, which WRITER.md forbids, so it is not in the sources. Nothing else in the two files points to such a setting.

## Facts for others
- `listVtxAfter`: the C beside the asm now behaves like the ROM; the last three parameters are s32, only x y z are fx16.
- `_Bool` locals in place of BOOL made `bgStep` exact. An if on `A && (B && C)` without a BOOL between made `voiceRecorderUpdate` exact.
- The states of the voice recorder are pointers to members, defined in voicerecorderopen.cpp in the order of the ROM.
- Things of a course file (wishtrack.cpp): 02 links, 04 range, 06 group as in object.h. A mark 0x6D has way 14, size 18, choice 1C and
  speed 20 (255 no limit), as RacerPathNode in racecontrol.h and racer.h reads them. Its links begin with prevCount and nextCount.
- `vtBgSetLoad` (main:020931EC) is the table of WideBg, not of the set of layers; `vtWideBg` fits. The name is in a shared table.

## Names suggested for headers and sources that are not of this group
- coursepath.h, PathItem, f14, size, the mark's 18, see RacerPathNode
- coursepath.h, PathItem, f18, choice, the mark's 1C
- coursepath.h, PathItem, f1D, speed, the mark's byte 20
- coursepath.h, PathItem, id, way, the mark's 14, which RacerPathNode calls way
- race.h, Placement, f02, links, spline.h reads the links there
- race.h, Placement, f04, range, as object.h
- race.h, Placement, f06, group, as object.h
- drawOrder.cpp and scene.cpp, function frameListsSet68, keptListsSetHeap, displayList.cpp takes the kept lists from that heap
