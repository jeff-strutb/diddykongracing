# The standard

The program is Diddy Kong Racing (USA) for the Nintendo 64, `orig/us/dkr.z64`. The work is done when
the C in `src/` and the assembly in `asm/` are the source of its code, and that is proven by machine.

## What counts

The game's own code is 1,659 functions the compiler made (802,016 bytes) and 57 written by hand in
assembly (13,424 bytes): 815,440 bytes, listed in `config/us/functions.csv`. The system library
(257 functions, 66,096 bytes) is Nintendo's and Silicon Graphics', is named where it can be
recognised, and is not in the count. `tools/denominator.py --check` proves that the table covers the
code from the first byte to the last with no gap.

## The two milestones

- **M1**: the function's C is written and certified. Certified means one of two things:
  - *byte exact*: IDO 5.3 compiles it to the ROM's own words, relocations resolved and every literal
    compared (`tools/grade.py`), or
  - *behaviour exact*: the ROM's code and the compiled C are run from the same made-up machine
    states and must leave the same memory, make the same calls with the same arguments and return
    the same values (`tools/equiv.py`). The report says how much of the function's code ran.
- **M2**: byte exact and fully symbolic. No name made of an address (`func_8000ABCD`, `D_80123456`)
  or of an offset (`racer_1D6`) is left in it. For a function written by hand in assembly: symbolic
  assembly that assembles to the ROM's words, and C beside it certified as for M1.

Both are counted in bytes of the ROM's code. The plain byte-exact figure is shown beside them.

## What the behaviour check shows

`tools/equiv.py` runs the ROM's function and ours from hundreds of made-up states, chosen so that each
branch goes both ways. EQUAL means no run differed and at least 90% of the ROM's instructions ran. It is
evidence from runs and not a proof for every input. THIN means no run differed but less of the code
ran; such a function is not counted.

- A run is dropped when the ROM's own code leaves what the program can do: it writes past its frame, uses
  a made-up number as a hardware address, reads half of a stack address as a number, or finds a
  variable above the most its writers ever store (`MOST` in the tool). Ours alone doing so is a
  difference.
- Functions whose input must hold together, such as a compression code or a net of paths, run from the
  states in `tools/equiv/states.py` only.
- `--control` tests the tool: byte-exact functions must come out EQUAL, and copies with one
  instruction changed must be found.
  On 2026-12-21, of 1,044 byte-exact functions 1,020 came out EQUAL, 20 THIN, 4 could not be run and none
  was called different. Of 2,056 changed copies 1,978 were found (96%). 51 of the 78 others were called
  EQUAL: mostly a constant or a mask changed by one, or an offset, where no run showed the difference.

## The image

`tools/image.py` lays every byte-exact function over the ROM at its address and compares the whole
image: 0 bytes may differ.

## What the source is

- C a person would write: named fields, loops, calls. Never one statement per instruction.
- Bugs of the original are kept and said in the header. Code nothing reaches is written too.
- Each function has the header in [WRITER.md](WRITER.md). `@implements` is set by the grader when
  the function is byte exact and taken away when it is not; until then it is `@draft`.
- No ROM data, no listing and no compiler is in the repository. `setup.sh` takes the ROM from the
  owner's own copy.
