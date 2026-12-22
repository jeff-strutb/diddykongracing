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
| **M1** certified: byte exact or behaviour exact | 1,703 | 794,420 | 97.4% |
| Byte exact | 1,639 | 657,528 | 80.6% |
| **M2** byte exact and fully symbolic | 1,611 | 634,424 | 77.8% |

| Area | Bytes | M1 | M2 |
|---|---:|---:|---:|
| objects | 185,792 | 97.8% | 74.8% |
| menus | 183,568 | 100.0% | 83.4% |
| racing | 124,848 | 91.8% | 67.5% |
| tracks | 87,608 | 100.0% | 72.1% |
| drawing | 67,444 | 100.0% | 93.6% |
| audio | 59,008 | 100.0% | 79.8% |
| system | 42,692 | 85.8% | 76.6% |
| effects | 38,736 | 100.0% | 72.7% |
| saves | 20,080 | 97.7% | 92.5% |
| math | 5,664 | 96.1% | 96.1% |
<!-- progress:end -->

The system library (257 functions, 66,096 bytes) is not counted.

## What is open

- 77 functions do not compile to the ROM's own words yet; 15 of them are within four instructions. 69 are
  certified by the behaviour check, which is evidence from many runs and not a proof (it finds 95% of
  planted errors). For the other 8 it found no difference but reached less than 90% of the code.
- 5 more functions are byte exact as assembly, but the C beside them is not certified: `mathAtan2f` was
  not reached far enough, and 4 set up the stack or use the processor's own registers, which the check
  cannot compare.
- Some functions hold a test around a message that the released game never prints. The ROM still has the
  texts of over 160 such messages; 99 of them are written in where they belong. The text is the ROM's,
  the test around it is worked out from the code ([testprint.h](include/testprint.h)).
- [docs/handover/open.md](docs/handover/open.md) lists the 77 with what is known about each, and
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
