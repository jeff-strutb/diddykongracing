# What is open in the DS game

## 112 functions that are not byte exact

`config/ds/notexact.csv` lists them: file, place, lines that differ in `grade.py -v`, what kind of difference, and how much of the
code the behaviour check reached (90% at least, 100% for most). It found no difference in any of them. What was tried for each is in
`main*.md`, `ov*.md` and `pass2-P*.md`; the later pages are right where they contradict the earlier ones.

- 15 differ only in which register holds a value, 30 only in the order of instructions, 67 also in places on the stack or in a few
  instructions.
- `bgSetControl` and `mapUpdateBackground` become exact with `#pragma opt_propagation off`. Nothing else in their files points to that
  setting, so it is not in the source.

The check is evidence from many runs and not a proof. On the ROM's own functions with one instruction changed it noticed 352 of 364
(96.7%). It is weaker where a loop needs many things to be true at once: of 24 changes to `surfaceHitsRepeat` it noticed 17. That one
and the eight others that were certified last (`bgDrawColumn`, `assetPackRead`, `itemBalloonStart`, `racerPlaceOnGround`,
`wishTrackMake`, `doorFindLevel`, `resultsBuild`, `trackScreenUpdate`) were compared with the listing by eye as well: registers, places
on the stack, order and the layout of branches are all that differs.

## Assembly

70 functions are assembly, as the ROM's code was written by hand or cannot be had from C. 69 have C beside them that the check calls
equal. `MIi_CpuCopy32` (56 bytes) has not: for a size that is no multiple of 4 its jump lands between a load and its store, which C cannot
say. It is byte exact and counts for M1, not for M2.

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
