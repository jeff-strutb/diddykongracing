# Diddy Kong Racing (N64) decompilation

A decompilation of *Diddy Kong Racing* for the Nintendo 64 (USA, `NDYE`) to C, with the parts that were
written in assembly as assembly. Every function of the game is written. Each one either compiles to
the ROM's own words or is checked by machine to do the same; the table says how much is which.

## Progress

<!-- progress:start -->
Measured 2026-12-21 by `python3 tools/progress.py --write`.

| | Functions | Bytes | Share |
|---|---:|---:|---:|
| Game code (what is counted) | 1,716 | 815,440 |  |
| Written in C | 1,716 | 815,440 | 100.0% |
| **M1** certified: byte exact or behaviour exact | 1,676 | 761,520 | 93.4% |
| Byte exact | 1,270 | 286,716 | 35.2% |
| **M2** byte exact and fully symbolic | 1,250 | 275,152 | 33.7% |

| Area | Bytes | M1 | M2 |
|---|---:|---:|---:|
| objects | 185,792 | 94.9% | 30.5% |
| menus | 183,568 | 97.2% | 39.5% |
| racing | 124,848 | 87.0% | 12.6% |
| tracks | 87,608 | 97.2% | 21.4% |
| drawing | 67,444 | 94.2% | 38.1% |
| audio | 58,640 | 91.6% | 53.4% |
| system | 43,060 | 84.0% | 46.7% |
| effects | 38,736 | 100.0% | 48.0% |
| saves | 20,080 | 76.9% | 50.8% |
| math | 5,664 | 96.1% | 96.1% |
<!-- progress:end -->

The system library (257 functions, 66,096 bytes) is not counted.

## What is open

- 446 functions do not compile to the ROM's own words yet. 411 of them are certified by the behaviour
  check, which is evidence from many runs and not a proof (it finds 96% of planted errors). For 33 of
  the other 35 it found no difference but reached less than 90% of the code; 2 never return and
  cannot be run.
- 5 more functions are byte exact as assembly, but the C beside them is not certified: `mathAtan2f` was
  not reached far enough, and 4 set up the stack or use the processor's own registers, which the check
  cannot compare.
- `python3 tools/equiv.py` lists them by name.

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
