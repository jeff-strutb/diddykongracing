# What is open in the DS game

## 6 functions that are not byte exact

`config/ds/notexact.csv` lists them: file, place, lines that differ in `grade.py -v`, what kind of difference, and how much of the
code the behaviour check reached. It found no difference in any of them. 106 others that stood here are exact now; the wordings that did it
are in the [HANDBOOK](../HANDBOOK.md), "Found in the third pass". `main*.md`, `ov*.md` and `pass2-P*.md` are older and still call them open.

All 15 versions of the compiler were tried on these, and tens of thousands of wordings on the small ones (a few thousand on `wishTrackMake`, which is
slow to compile). Some 80 switches of the compiler were tried on `walkerMake` and `trackListScroll`. What differs, and what is known:

- `soundSaveFindAddresses` (180 bytes): the order of three neighbouring stores. The ROM forms the address of `gSoundWork` before the 0 for `count`
  and stores through it after; an earlier use of that address, dropped by the compiler, would explain it.
- `trackListScroll` (664 bytes): one load, of `self->screen`, stands four instructions too early. As a local it gives the ROM's registers and the
  wrong place, read in the call the right place and other registers.
- `walkerMake` (140 bytes): the end of the two `parts` is formed anew in the ROM (0x2E8) and from the start in ours (+0x88). A real C++ class with an
  array of members gives the same bytes as our loop, so the original was a constructor; something between the two lines left no code.
- `areaHitRay` (444 bytes): `addeq / beq` after the test of the cells, where ours branches round the add. The test is assembly in the ROM too. A
  branch to its own end (`b done` / `done:`) as the last line of that assembly gives the ROM's bytes; it does nothing, so it was left out.
- `surfaceHitsRepeat` (328 bytes): registers and the order of loads. `i != 0` as a `bool` makes all the rest exact and costs three
  instructions (`movne / moveq / cmp`) the ROM does not have.
- `wishTrackMake` (2,888 bytes): places on the stack. `thingSize` and `markLinkAt` lie among the upper ones in the ROM, `forward`, `step` and `apart`
  among the lower; the type of a local moves it from one group to the other.

The check is evidence from many runs and not a proof. On the ROM's own functions with one instruction changed it noticed 352 of 364
(96.7%). It once errs the other way: it calls `trackSpeedFactor` different from its own copy, for a state in
which the ROM's code jumps out of itself. It is weaker where a loop needs many things to be true at once: of 24 changes to `surfaceHitsRepeat` it noticed 17. That one
and `wishTrackMake` were compared with the listing by eye as well: registers, places on the stack, order and the layout of branches are all
that differs.

## Assembly

65 functions are assembly, as the ROM's code was written by hand or cannot be had from C. All have C beside them that the check calls equal.

## `config/ds/takes.csv`

The check makes up the arguments of a function. This table names a function that means something only for some of them, with the reason. It has
one row: `MIi_CpuCopy32` copies by words, and for a size that is no multiple of 4 its jump lands between a load and its store, so the size is
made a multiple of 4. The C of `MIi_CpuCopy32` is equal for those.

## `config/ds/void.csv`

A function reached by pointer may return something, so the check compares r0. This table names the ones whose callers were all read and
take nothing. It has one row, `bgDrawColumn`.

## Headers

- `vecSet` stands in eight headers and `randomBelow` in five, as inlines. They could be one each; an inline's form decides the code, so
  each move has to be graded.
- `hub.h`, `hubobjects.h` and `hubthings.h` describe some of the same structures, and so do `frontpages.h` and `frontmenu.h`.
- Fields with an offset for a name (`f0C`) are left where no function of ours reads or writes them. Names with `unread` or `unused` are
  set and nothing was found that reads them.

## Files of the cartridge

`tools/ds/assets.py check` tries every file against [FORMATS.md](../FORMATS.md). Not understood: 757 files without a type that fit none of
the known kinds, 11 of the 374 models (a part runs past the end), and the links of 5 placement files. Of the animations only the head is
checked.
