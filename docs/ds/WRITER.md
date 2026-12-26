# Writing a lot of the DS game

A lot is one listing, `build/ds/lots/LOT.txt`: about 7,000 bytes of neighbouring functions with labels, callers and
constants worked in. Its writer reads it and writes every function in it, in full. The ROM's own code is the only
source: no other decompilation of this game is read or fetched, nothing is looked up on the internet.

## The order of work

1. Read the whole lot (in parts, if it is long). See what the code is for: strings, tables of functions, callers,
   what it calls, one shape repeated. Work out the structures first.
2. Write the source, `src/ds/AREA/PURPOSE.cpp`: the lot's functions in the ROM's order, all of them. AREA is one of
   system, drawing, audio, objects, racing, bosses, tracks, menus, effects, math, saves, net: the one that fits. See that the file does
   not exist yet. The file is named
   for what it does, never for an address or a lot. Two subjects in a lot make two files. Nothing is compiled while
   writing.
3. `python3 tools/ds/lots.py check FILE...` when all your lots are written: it compiles only, and lists functions left
   out and names it cannot place. Fix those until it is quiet.
4. `python3 tools/ds/lots.py diff FILE...` **once**. It writes `build/ds/lots/BASENAME.diff`: each function not yet
   exact, the ROM left and ours right (`=` runs that agree, `r` the same instruction with another register, `!` another
   instruction, `-` only in the ROM, `+` only in ours).
5. Read the [handbook](HANDBOOK.md) again: it grows while you write. Read the whole diff. First what changes **behaviour**: a missing store, load, call or branch, a compare turned round,
   a signed load for an unsigned one, a constant. Then name the cause of the other differences from the
   [handbook](HANDBOOK.md). Correct **all** functions together, then check and diff once more.
6. `python3 tools/ds/equiv.py FILE...` for what is not byte exact: it runs the ROM's code and ours from the same states
   and says where they part. Read all its lines, correct all the functions together, run it again, until nothing is
   DIVERGENT. A THIN function: read the parts it never reached against the listing again.
7. One more matching pass over all that is still not exact, all corrections first, then one `diff`. Then
   `python3 tools/ds/lots.py tag FILE...` and the handover. A function that got worse goes back to its better form.

Not allowed: change one thing, grade, change one thing, grade. No generated variants, no permuters, no sweeps of flags.
Never leave a function out: a missing function is the worst outcome, wrong behaviour the next. No stubs, no empty bodies
that the ROM does not have, no "TODO".

## The header above each function

    /* @draft ov2:020E5878 ds raceHudDrawPositions
       the eight racers' faces along the course bar; hidden while the start lights run */

The place with its module and eight capital digits, `ds`, the function's name, then one to three lines that say what it does
where the name does not already. One tag to a function. `lots.py tag` turns `@draft` into `@implements` where exact.
A file begins with a comment of a few lines: what it holds and how it works.

`docs/ds/FORMATS.md` holds what is known of the data files. If your code reads one, check it and put what the code shows
into your handover under `## Formats`: files the game loads by number, layouts, prices, tables.

## Names

- Name your own functions for what they do: the subject first, then the verb (`kartUpdateBoost`, `menuListScroll`).
  Every function gets a real name when you can say what it does; keep `func_ov2_020E5878` (or `func_0200ED20` in main and
  itcm) only where you truly cannot tell. A wrong name is worse than none. Every name must be unique in the program, so
  give it its subject's prefix. Constructors `kartInit`, destructors `kartDestroy`, `kartDelete` for the copy that also
  frees, a second identical copy `kartInit2`.
- A function outside your files is called by the name the listing shows, `func_0200ED20`, even if you know better. The
  rename pass puts names in everywhere at the end.
- A global, table of functions or constant table you can explain: use your name for it and add a row
  `MODULE:ADDR,name,evidence` to your own `config/ds/symbols.d/WRITER.csv` (header row `place,name,evidence`, no commas
  inside a field). Otherwise `D_020D0C48`, `D_ov2_020FF4B0`, `vt_02098BC0` as in the listing.
- Main and ITCM code sometimes uses an address in an overlay ("in ov0 or ov1 ..."): call it by the overlay it must be,
  worked out from what stands there (`rom.py list ov1:ADDR`, `rom.py words ov1:ADDR 8`), `func_ov1_...`, `D_ov1_...`.
- A field you can explain gets a name; otherwise `f1A`, after its offset in hexadecimal.

## C

- A source is a `.cpp` file, compiled as C++ because the game was C++, and written as C: free functions, one for each of the
  ROM's, the object first as `self`. The file begins with its `#include`s, then `extern "C" {` ... `}` round everything else, so that
  every name is a plain name. `#include "ds.h"` (types, `FX_MUL`, `Vec`), `#include "nitro.h"` (the library the game calls).
  Fixed point is `fx32`, 4096 is one. No classes with function bodies, no templates, no `new`; conversions from `void *` need a cast.
- **Virtual calls are the one thing taken from C++**, since only they give the ROM's code. The structure of an object declares its
  virtual functions first, in the order of its table, with the types the code shows, and none is ever defined:

      struct Racer {
          virtual void destroy();                 /* +00 */
          virtual void free();                    /* +04 */
          virtual void update(s32 ticks);         /* +08 */
          s32 state;                              /* 0x04: the table's address is at 0x00 */
      };
      struct Car : Racer { s32 gear; };

  and it is called as `self->update(ticks)`. The function that stands in the table is a free function, `void carUpdate(Car *self,
  s32 ticks)`. A constructor sets the table with `*(void **) self = vt_02098BC0;` (`extern u8 vt_02098BC0[];`) and returns
  `self`. Only a call the ROM makes through the object's table is a virtual call; a pointer to a function kept in a field
  is an ordinary pointer.
- A function marked SIZE in the listing stands under `#pragma optimize_for_size on` (`off` again for the others): see the handbook.
- When another object matters in one place only, declare a small view of it in your own file. A field's offset is said in a comment.
- Structures that others may want go into a header of your own, `include/ds/SUBJECT.h`; look there before you make one
  (`ls include/ds`). Never edit a header or source you did not write, and never move or delete one. `ds.h` and `nitro.h`
  belong to the integrator: something missing there is declared in your file.
- `extern` for all globals and tables, never defined. Strings are written in the code. Constant tables are `extern`.
- ARM functions (the listing says ARM) stand between `#pragma thumb off` and `#pragma thumb on`.
- `switch` where the ROM has a table or a tree of compares. No `goto` for a loop, no inline assembly but for a breakpoint
  (`asm { nop; nop; bkpt }` as the handbook shows) and for functions that C cannot say.
- The game's mistakes are kept, with a line in the header.

## Working at the same time as others

Your files are your own: your sources, your headers, `config/ds/symbols.d/WRITER.csv`, `docs/ds/handover/WRITER.md`.
Nothing else is written. No git command that changes anything. Scratch files in the folder your brief names. All text is
plain: no tool, vendor or model names, no credits, no long dashes. `python3 tools/common/provcheck.py FILE...` must pass.

## The handover

`docs/ds/handover/WRITER.md`, at most 40 lines: the files and what they hold, functions exact and not, what is still
different in each with its cause, structures found (name, size, table of functions), facts other areas need.
