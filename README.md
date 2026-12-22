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
| Byte exact | 1,700 | 767,624 | 94.1% |
| **M2** byte exact and fully symbolic | 1,675 | 744,388 | 91.3% |

| Area | Bytes | M1 | M2 |
|---|---:|---:|---:|
| objects | 185,792 | 100.0% | 84.0% |
| menus | 183,568 | 100.0% | 92.9% |
| racing | 124,848 | 100.0% | 98.2% |
| tracks | 87,608 | 100.0% | 86.7% |
| drawing | 67,444 | 100.0% | 100.0% |
| audio | 59,008 | 100.0% | 92.1% |
| system | 42,692 | 98.4% | 95.0% |
| effects | 38,736 | 100.0% | 80.6% |
| saves | 20,080 | 100.0% | 99.4% |
| math | 5,664 | 100.0% | 100.0% |
<!-- progress:end -->

The system library (257 functions, 66,096 bytes) is not counted.

## What is open

- 16 functions do not compile to the ROM's own words yet; 7 of them are within 13 instructions. 15 are
  certified by the behaviour check, which is evidence from many runs and not a proof (it finds 95% of
  planted errors).
- 2 functions are not certified. For `crashSaveMemory` the check found no difference but reached 84% of the
  code; the rest is the remainder of a loop that never runs. `programStart` sets the stack pointer, which C
  cannot say; it is byte exact as assembly.
- [docs/handover/open.md](docs/handover/open.md) lists the 16 with what is known about each, and
  `python3 tools/equiv.py` runs the check and names what is not certified.

## What is worked out and not read

A byte-exact function has the ROM's instructions. Some of its C is still inferred, where the original
said something that left no instruction:

- 29 tests have nothing in them and are marked `a test that left no code`. The compiler's choice of
  registers shows that a value was read at that place; what was asked there is not known.
- Some functions hold a test around a message that the released game never prints. The ROM still has the
  texts of over 160 such messages; 100 of them are written in where they belong. The text is the ROM's,
  the test around it is worked out from the code ([testprint.h](include/testprint.h)).
- Names of functions, variables and fields are ours, except where a text in the ROM gives one.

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
