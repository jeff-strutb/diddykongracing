# Diddy Kong Racing (N64) decompilation

A decompilation of *Diddy Kong Racing* for the Nintendo 64 (USA, `NDYE`) to C, with the parts that were
written in assembly as assembly. Every function of the game is written. Each one either compiles to
the ROM's own words or is checked by machine to do the same; the table says how much is which.

## Progress

<!-- progress:start -->
Measured 2026-12-22 by `python3 tools/progress.py --write`.

| | Functions | Bytes | Share |
|---|---:|---:|---:|
| Game code (what is counted) | 1,716 | 815,440 |  |
| Written in C | 1,716 | 815,440 | 100.0% |
| **M1** certified: byte exact or behaviour exact | 1,714 | 814,760 | 99.9% |
| Byte exact | 1,656 | 684,928 | 84.0% |
| **M2** byte exact and fully symbolic | 1,632 | 662,044 | 81.2% |

| Area | Bytes | M1 | M2 |
|---|---:|---:|---:|
| objects | 185,792 | 100.0% | 74.9% |
| menus | 183,568 | 100.0% | 88.2% |
| racing | 124,848 | 100.0% | 76.8% |
| tracks | 87,608 | 100.0% | 72.8% |
| drawing | 67,444 | 100.0% | 93.8% |
| audio | 59,008 | 100.0% | 85.3% |
| system | 42,692 | 98.4% | 79.0% |
| effects | 38,736 | 100.0% | 76.9% |
| saves | 20,080 | 100.0% | 92.5% |
| math | 5,664 | 100.0% | 100.0% |
<!-- progress:end -->

The system library (257 functions, 66,096 bytes) is not counted.

## What is open

- 60 functions do not compile to the ROM's own words yet; 9 of them are within four instructions. 59 are
  certified by the behaviour check, which is evidence from many runs and not a proof (it found 95% of
  planted errors when that was last measured, before its latest changes).
- 2 functions are not certified. For `crashSaveMemory` the check found no difference but reached 84% of the
  code; the rest is the remainder of a loop that never runs. `programStart` sets the stack pointer, which C
  cannot say; it is byte exact as assembly.
- Some functions hold a test around a message that the released game never prints. The ROM still has the
  texts of over 160 such messages; 99 of them are written in where they belong. The text is the ROM's,
  the test around it is worked out from the code ([testprint.h](include/testprint.h)).
- [docs/handover/open.md](docs/handover/open.md) lists the 60 with what is known about each, and
  `python3 tools/equiv.py` runs the check and names what is not certified.

## The standard

The game was compiled from C by Silicon Graphics' IDO 5.3 at `-O2 -mips1`. **M1** counts the functions
whose C is certified: it compiles to the ROM's own words, or a machine check that runs both from
the same states finds no difference in memory, calls or results. **M2** counts the ones that are byte
exact and fully named. See [docs/STANDARD.md](docs/STANDARD.md).

## Building

```sh
./setup.sh                        # take the ROM from your own copy and verify it
python3 tools/grade.py            # compile every source, compare each function with the ROM
python3 tools/equiv.py            # the behaviour check for what is not byte exact
python3 tools/image.py            # lay it all over the ROM: 0 bytes may differ
python3 tools/progress.py --write # M1 and M2
```

Python 3 and a C compiler (`clang`) are all it needs besides IDO 5.3, which goes into
`tools/toolchains/ido53`. The ROM is not included.

## Docs

- [docs/STANDARD.md](docs/STANDARD.md): what counts and how it is proven
- [docs/WRITER.md](docs/WRITER.md): how each function is written
- [docs/HANDBOOK.md](docs/HANDBOOK.md): from the listing to the C, one rule per finding
- [docs/AREAS.md](docs/AREAS.md): how the program is divided
- [docs/handover](docs/handover): what is known and what is open in each area
