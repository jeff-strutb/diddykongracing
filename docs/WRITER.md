# Writing a lot

A lot is one listing, `build/lots/LOT.txt`: about 2,000 instructions of neighbouring functions, with
names, callers and constants worked in. Its writer reads it and writes every function in it, in full.
The ROM's own code is the only source. No other decompilation is read or fetched.

## The order of work

1. Read the whole lot. See what the code is for: its strings, its callers, what it calls, which
   functions are one shape repeated. Work out the structures first.
2. Write the source, `src/AREA/PURPOSE.c`: all the lot's functions in the ROM's order. The file is
   named for what it does, never for an address or the lot (`src/menus/trophyscreen.c`). When a lot
   holds two subjects, write two files. Nothing is compiled while writing.
3. `python3 tools/lots.py check FILE...` when it is all written. It compiles only, and lists functions
   left out and names it cannot place. Fix those until it is quiet.
4. `python3 tools/lots.py diff FILE...` **once**. It grades and writes `build/lots/BASENAME.diff`: each
   function not yet exact, the ROM against ours, lined up (`=` runs that agree, `r` the same
   instruction with another register or place, `-` only in the ROM, `+` only in ours).
5. The second round. Read the whole diff. First look for differences in **behaviour**: a missing or
   added store, load, call or branch, a compare turned round, a signed load for an unsigned one, a
   constant. Those must all be right. Then name the cause of the other differences from the
   [handbook](HANDBOOK.md). Correct all functions together in the source, check, and grade once more.
6. The behaviour check: `python3 tools/equiv.py FILE...`. For every function not byte exact it runs the
   ROM's code and ours from the same made-up states and says where they part: a word of memory, a
   call's argument, a result, with the ROM address and our offset (`+1C`, counted from the function's
   start) that wrote it and the values that led there. Read all its lines, correct all the
   functions together, run it again. This one may be repeated until no line says DIVERGENT. `THIN`
   means nothing differed but under 90% of the code ran: read those parts again against the listing
   (`equiv.py -v FILE ADDR` names the addresses never reached). A difference only an impossible
   state can show (an index far outside its table writing over another variable) may stay, with a
   line in the handover saying why.
7. Matching, for what is not byte exact after that. Write the corrections of **all** the open functions of
   a set first, large ones too: read every diff, name the cause of each from the handbook, correct it in
   the source. Then grade once with `lots.py diff FILE...`, make one correction pass over what is left,
   grade a last time, and write down what stays open and why. A function that got worse goes back to its
   better form. Not allowed: changing one thing and grading, over and over; generated variants;
   permuters; sweeps of flags. A test around `testPrint` ([testprint.h](../include/testprint.h)) needs its
   text in the ROM. A test with nothing in it, `if (x != 0);`, stands for code that was compiled away. It is
   allowed where the ROM's registers show it: the value it reads and its place are worked out first, from
   the ranks and blocks of the register trace, and it is marked `/* a test that left no code */`. It must
   read what is read there anyway and change nothing. It is not a thing to try in different places.

Behaviour comes first. A function that behaves exactly but is not byte exact still counts for M1; one
that is nearly the same bytes but does something else counts for nothing.

## The header above each function

    /* @draft 0x80071140 us memFree
       WHAT IT DOES: frees memory, at once or after the free delay
       HOW: by gFreeDelay
       WAITS: no
       entry: the memory; exit: nothing */

One tag to a function, with its address in capitals. Say "(unreached)" when the listing shows no
caller and no table holds it. `python3 tools/lots.py tag FILE...` turns `@draft` into `@implements` where exact.

## Names

- Name your own functions for what they do, in the style of `memFree`, `racerUpdateHover`. Where you
  cannot tell yet, keep `func_XXXXXXXX`; a wrong name is worse.
- A function outside your files is always called `func_XXXXXXXX`, even if you know its name, unless
  the listing itself shows a name. The rename pass puts the names in everywhere at the end.
- A global you can explain: use the name and add a row `0xADDR,name,evidence` to your own
  `config/us/symbols.d/WRITER.csv` (header row `addr,name,evidence`, no commas inside a field).
  Otherwise `D_XXXXXXXX`. Every name must be unique in the program: give it its subject's prefix.
- A field in a shared header called by its offset (`racer_1D6`, `obj_28`): keep that spelling in the
  code, and when you can explain it add a row `racer_1D6,name,evidence` to
  `config/us/fields.d/WRITER.csv` (header row `field,name,evidence`).

## Shared headers

`include/ultra.h`, `gbi.h`, `game.h`, `racer.h` belong to everybody. Several people write at the same
time, so: re-read the lines, change only the lines you must (split a pad, correct a type the listing
proves), in one small edit, keep all sizes, and never rename or reformat. When a field is a different
type in one kind of use only, cast at the use. A structure of your own subject goes into a header of
your own, `include/SUBJECT.h`, written before the functions so that others can use it. Look there
first (`ls include`); if what you need is not there yet, declare a small view of it in your own file.
Write only in your own files otherwise. Never delete or move a file you did not write.

## C rules

- C89 for IDO 5.3: declarations at the top of a block, `//` allowed. Compiled `-O2 -mips1 -G 0`.
- Globals and functions are declared `extern` / by prototype in the file that uses them; nothing in
  .data or .bss is defined. A variable the ROM shows to be `static` inside its function is
  written so, with its address behind it: `static s32 sum; /* at 0x800E1E14 */`. No `static` functions. Constant tables and strings in .rodata: strings
  and float literals are written in the code; a table is declared `extern`.
- `switch` where the ROM has a jump table (the listing prints its targets) or a compare tree.
- Never `goto` for a loop, no inline assembly, no `int unused[...]` except where the frame proves it.
- The game's bugs stay, with a line in the header.

## The handover

`docs/handover/WRITER.md`, at the end, at most 40 lines: files written, functions exact and not, what
is still wrong in each with its cause, structures found, and facts other areas need. All text in
the repository is plain: no tool, vendor or model names, no long dashes.
`python3 tools/common/provcheck.py FILE...` must pass on what you wrote.
