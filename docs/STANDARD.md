# The standard

The program is Diddy Kong Racing (USA) for the Nintendo 64, `orig/us/dkr.z64`. The work is done when
the C in `src/` and the assembly in `asm/` are the source of its code, and that is proven by machine.

## What counts

The game's own code is 1,658 functions the compiler made (802,000 bytes) and 58 written by hand in
assembly (13,440 bytes): 815,440 bytes, listed in `config/us/functions.csv`. The system library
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
- Such a state may also change an instruction of a function that is called, the same for both sides and never
  in the function under test. It was made for `crashSaveMemory`, which is byte exact since: `objectLogGet` always answers with 128 entries, so
  the rest of its loop for a number that four does not divide never runs in the game.
- Only what the runs that count have reached is counted as reached. Until 2026-12-22 the code of dropped
  runs was counted too; nothing certified before was lost by the correction.
- The status register is state like memory, and library functions that only read or set it are run. A move
  to a watch register is compared by its value; the ROM has no copy of the library's two functions for it,
  so that rests on what the library says they do. A thread's endless empty loop ends the run and is told
  from a return.
- `--control` tests the tool: byte-exact functions must come out EQUAL, and copies with one
  instruction changed must be found.
  On 2026-12-22, of 1,427 byte-exact functions 1,374 came out EQUAL, 50 THIN, 3 could not be run and none
  was called different. Of 2,822 changed copies 2,683 were found (95%). Of the first 60 it missed, 49 were
  called EQUAL: a constant, a mask or an offset changed where no run showed the difference.

## The image

`tools/image.py` lays every byte-exact function over the ROM at its address and compares the whole
image: 0 bytes may differ. `tools/datacheck.py` compares the starting values of variables that the source
defines with the ROM's.

## What the source is

- C a person would write: named fields, loops, calls. Never one statement per instruction.
- A test with nothing in it, marked `/* a test that left no code */`, stands for code that was compiled away.
  It is written only where the ROM's registers show a further read, and changes nothing the game does.
- Bugs of the original are kept and said in the header. Code nothing reaches is written too.
- Each function has the header in [WRITER.md](WRITER.md). `@implements` is set by the grader when
  the function is byte exact and taken away when it is not; until then it is `@draft`.
- No ROM data, no listing and no compiler is in the repository. `setup.sh` takes the ROM from the
  owner's own copy.
