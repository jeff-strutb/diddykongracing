# Handover: scoutA (lots ov2-03 and ov3-02)

## Rules

Each was measured: a small C file through the compiler, or a function of mine that became byte exact with it. Where a rule is
only known not to work, it says so.

### First: the ROM has two settings, `-O4,p` and `-O4,s`

- **How to tell.** A loop whose count is not a constant, or any `while`: `b LTEST / LTOP: ... / LTEST: cmp / blt LTOP` (test once,
  jump to it) is the size setting. `cmp / ble LEND / LTOP: ... / cmp / blt LTOP` (test written twice) is the speed setting. Also size:
  `lsls r0, r4, 0x2 / adds r0, r6, r0` for `&a[i]` on every pass; speed: a pointer that walks (`adds r5, 0x44`).
- **What C.** `#pragma optimize_for_size on` at the top of the file (`off` for the speed part of a mixed file). It gives the size
  code and still puts `static inline` functions in place. `/* @flags -O4,s */` does not: it calls them instead.
- **Where**, by the loops of all listings (S = size; the rest is speed): itcm 01FF8BE0 to 01FF94CC, 01FFA748; main 020017A4 to
  02003008, 02009B04 to 0200A050, 0200A9AC to 0200AF40, 0200BC90 to 0200C410, 0200DB0C, 02020798, 020492BC to 0204D398, 0205D928;
  ov2 020E5328 to 020EA0AC, 020EBED0 to 020ECECC, 020EF510, 020F7B7C to 020FC400; ov7 02101E6C to 02104ACC, 02107FE8 to 021082DC.
  Overlays 0, 1, 3 and 4 are speed. The edges lie somewhere before the next loop of the other kind.

### Shapes of loops

- `b LTEST` into a loop with a *constant* count and an unsigned compare (`cmp r4, 0x6 / blo`): `s32 i; i < sizeof(a) / sizeof(a[0])`, a
  signed counter against a `sizeof`. With a `u32` counter or a plain constant there is no jump to the test.
- A counter belongs to its loop: `for (s32 i = 0; ...)` each time, not one `i` for the function. A shared `i` is one variable and
  takes other registers in the second loop.

### Locals, registers, the stack

- Named locals that live on the stack lie from high to low in the order they are declared: the first one declared has the highest
  `[sp, x]`. Read the order of declaration from the slots.
- Two locals set one after the other (`p = -1; q = -1;`, `track = x; i = 0;`): the one *declared* first gets the lower register. Swapped
  registers in a loop: swap the declarations (`s32 i; s32 track = ...;` before `for (i = 0; ...)`). Not general: for values that come
  from calls the order made no difference (three calls kept in r5, r4, r6 either way).
- A named local and a value the compiler keeps by itself get different registers. If a loop is right but the registers of a repeated
  `table[i]` are not, write `table[i]` out each time in place of a local (`resultsStart`, last loop; `trackListSetKind`). The compiler
  also takes global values that a loop does not change out of it by itself: no locals for them.
- `mov r0, r5 / str r0, [sp, n] / adds r0, 0xd4 / str r0, [sp, n]` is the address of an array inside the object, kept over a loop.
- `lsls r2, r4, 0x3` and later `lsls r3, r4, 0x3` again on the same index: the two indexes have different types (`t[i]` and
  `t[(u32) i]`). With one type the shifted value is kept.

### Calls

- Arguments are worked out from right to left, but calls inside them come first. A value read again after the call (`ldr r1, [r4, 0x24]`
  although it was just tested) means the call stood in a statement of its own before: `Racer *r = racers[me()]; push(r, self->boost);`.
- `mov r0, r5 / ldr r1, [r0] / ldr r1, [r1]` or `adds r0, r5, r0 / ldr r1, [r0]`, the object put in r0 first and the table read through r0:
  a virtual call of the C++ original. A C call gives `ldr r1, [r5] / mov r0, r5`. Tried without success: a local pointer, a `static
  inline` with `self`, a `void *`, a table in a local, an inline that returns the object. The same call in a C++ file gives the ROM's
  bytes. So write `self->vt->f(self)`, accept these 4 to 9 halfwords and do not spend time on them. Behaviour is the same.
- A shift done after a call on a value read before it (`ldr r7, [r4] / adds r7, 0x38 / bl / lsls r2, r7, 0xc`): a `static inline`
  that shifts its argument, `static inline void moveTo(Sprite *s, s32 x, s32 y) { s->vt->moveTo(s, x << 12, y << 12); }`.
- `ldr r3, =TABLE / ldm r3!, {r1, r2} / bl f`: a structure of two words passed by value, `f(self, TABLE)`, with
  `typedef struct { void *fn; s32 adj; } Method;`: a C++ pointer to a member. When it is the last call: `bx r3`, no push.
- `lsls r0, r0, 0x10 / asrs r0, r0, 0x10` before a call: the parameter is `s16` and the argument is an `s32`. Two constants without
  the shifts (`ldr r0, =0x11F / b / ldr r0, =0x101`): an `s16` local set by `if` and `else`; `c ? 0x11F : 0x101` has the shifts.

### Tests

- `subs r0, 0x88 / cmp r0, 0x1 / bhi`: `if (x == 0x88 || x == 0x89)`. A `switch` with two cases compares twice.
- `movs r1, 0x1 / b / movs r1, 0x0` then `strb`: `flag = !f()`. `cmp / beq / movs r6, 0x1` before a loop for a value that is stored in
  it: a truth value stored in a C++ `bool`: declare the field `_Bool`.
- `beq L24 / beq L1E` after one compare: `if (p) { if (p) { destroy(p); free(p); } self->p = NULL; }`, with `p` a local: C++ `delete`.

### Other

- `push {r2} / ldr r2, =0xFFFFFC14 / adds r0, r2, r0 / pop {r2} / mov r12, r2 / ldr r2, =f / push {r2} / mov r2, r12 / pop {pc}`: made by the
  compiler for a second base. In C only an `asm` function gives it: see `trackMenuListChoose` in `src/ds/menus/tracklist.c`, exact.
- `x += ` on an `s64` field and `FX_MUL(s64, s32)` give the ROM's `adcs` code. The generator of random numbers calls `_ll_mul`: write
  `r.x = (s64) r.mul * (s64) r.x + r.add` (`mul` first); the `u64` product calls `_ull_mul`, which has no name in the ROM.
- `str r2, [r1, r2]` pairs that copy a vector word by word: `a.x = b.x; a.y = b.y; a.z = b.z;`. A structure copy is `ldm / stm`.

## What the lots hold

- `src/ds/menus/tracklist.c`: the list of tracks in the track menu, at +0x3EC of the menu (`TrackList`, 0x37C). `src/ds/menus/results.c`:
  the start of the results screen. `src/ds/bosses/bossrace.c`: the mode `BossRace` (0x738), the scenes before and after the race,
  the lists of nodes, the files of a boss. `boss.c`: the base class `Boss` (0x210). `walkerboss.c`: the first boss, on four feet. The
  second lot is no menu, so it lies in `src/ds/bosses/`.
- 81 functions; exact 67 after the first diff, 73 after the second, 75 at the end. `equiv.py`: 5 EQUAL, `bossIntroUpdate` THIN; its
  parts that were never reached are byte for byte the ROM's.

## Not exact

- `trackListControl` (4 halfwords), `bossIntroUpdate` (4), `bossRaceTrackBoss` (9): only the virtual call above.
- `resultsStart` (23): the numbers of the two pictures are in r5 and r6 the other way round. Order and place of declaration do nothing.
- `trackListShowTimes` (a few instructions; the count of 285 is what they push along): the ROM makes `self + i * 8` before the first
  label and makes it again for the second name. Cause not found.
- `trackListScroll`: the ROM keeps `palette` in r7 and `frame` on the stack, ours the other way. Four orders of declaration and
  `s16` do nothing. Cause not found.

## Tools and documents

- WRITER.md and HANDBOOK.md know one setting, `-O4,p`. The ranges above need the size pragma.
- STANDARD.md wants C. Every function with a plain virtual call stays inexact for that reason alone: a decision for the integrator.
- The `u64` product calls `_ull_mul`; the ROM has the one routine under the name `_ll_mul`. A second name for that place would help.
- `lots.py diff` writes nothing when `check` before it fails in a chain with `&&`: the old .diff files stay and look like new ones.
- `equiv.py` reports a scratch register that differs at a call (`r3 (not set by ours?)`) as DIVERGENT even when the function called
  takes one argument. Seen once, in `trackListSetKind` before it was exact.
