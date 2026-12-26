# The standard for the Nintendo DS game

The program is Diddy Kong Racing DS (USA, `AWDE`), `orig/ds/dkrds.nds`, SHA1
`bc1c8994e2ae67f7e30c28516dc9717eda790df9`. What counts and how it is proven is the same as for the
Nintendo 64 game ([docs/STANDARD.md](../STANDARD.md)); this page says what differs.

## What counts

The game's own code: 6,788 functions, 799,022 bytes, listed in `config/ds/functions.csv`. It lies in the main
program up to `0205E4A4`, in the fast memory (ITCM) up to `01FFF824`, and in overlays 0 to 4 and 7. Behind it lie
Nintendo's DWC, NitroSystem and Nitro SDK and the compiler's library, and overlay 5 is Nintendo's Wi-Fi library
with GameSpy's: nothing in them calls the game. They are named where the game calls them and are not counted.
Overlay 6 has no code. `config/ds/files.csv` gives each boundary with its evidence, and `tools/ds/rom.py map` finds
the functions again.

Overlays 0 to 4 share one address range and 5 to 7 another, so a place is written with its module:
`ov2:020E2200`.

## M1 and M2

- **M1**: the function's C is written and certified: *byte exact* (`tools/ds/grade.py`: compiled, laid at the
  ROM's address with every relocation resolved, every byte the ROM's, its constants included) or *behaviour exact*
  (`tools/ds/equiv.py`: the ROM's code and the compiled C run from the same made-up states with no difference, and
  at least 90% of the ROM's instructions ran).
- **M2**: byte exact and fully symbolic: no `func_`, `D_`, `vt_` address and no field called after its offset in it.
- **Assembly**: what the ROM has as hand-written code is an `asm` function here, with C beside it: `#ifndef DS_NO_ASM`, the assembly,
  `#else`, the C. It counts for M2 only when `equiv.py` finds that C equal
  (`DKRDS_DEFINE=DS_NO_ASM python3 tools/ds/equiv.py -v FILE PLACE`). The 28 bytes the compiler itself puts before a virtual function are
  `asm` too and need no C. Where a function only means something for certain arguments (a copy by words: a size that is a multiple
  of 4), `config/ds/takes.csv` names the register and the reason, and the check makes up only such arguments. It has one row.

Both are counted in bytes of the ROM's code.

## The compiler

Metrowerks CodeWarrior for Nintendo DS, `mwccarm` 2.0, `-O4,p -thumb -proc arm946e -enum int -char signed
-interworking`, in `tools/toolchains/mwccarm`, run by `tools/toolchains/wibo`. Neither is in the repository.
The game's questions about surfaces (`surfaceTest.cpp`, `surfacefilters.cpp`) were built with an earlier version, 1.2: a comment
`/* @compiler 1.2/sp4 */` in the source says so and the tools follow it.

The game was C++. The source here is C in its shape: one free function for each function of the ROM, with the object as
the first parameter `self`. It is compiled as C++ for one reason: a virtual call only gives the ROM's code when it is written
as one, so the structures declare their virtual functions. None is defined; the function in the table is a free function
like the others. A constructor sets the table and returns `self`. Where the original compiler made several copies of one
constructor or destructor, each copy is a function here. Parts of the ROM were compiled for size and not for speed:
`config/ds/size.csv`, and a pragma in the source.
