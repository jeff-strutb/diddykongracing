# From the listing to the C: mwccarm 2.0, `-O4 -thumb`

What turns C into this ROM's bytes. Each line was measured on this game.

## The compiler's habits

- `adds rX, rY, 0` (shown as `mov`) is a plain copy. `movs r0, 0x3 / lsls r0, r0, 0x8` is the constant 0x300; a constant that
  is no 8-bit number shifted comes from the pool.
- `x->f34 = 0` with an offset past the reach of the store (31 for bytes, 62 for halves, 124 for words) makes `mov r1, r0 / adds r1,
  0x34 / strb`. It is an ordinary field.
- `return self;` at the end gives `mov r0, r4 / pop`: constructors do that.
- `push {r3, ...}` with an even number of registers only keeps the stack aligned to 8: r3 is not a value.
- A `switch` with a table: `adds r0, r0, r0 / add r0, pc / ldrh r0, [r0, 6] / lsls / asrs / add pc, r0`. A compare before it that
  starts at a value other than 0 subtracts the first case.
- `b.far` in a listing is a `bl` used as a long jump inside a very large function. It is an ordinary branch of the source.
- `FX_MUL(a, b)` is `asrs r1, r0, 0x1f / asrs r3, r2, 0x1f / bl _ll_mul / movs r2, 0x2 / movs r3, 0 / lsls r2, r2, 0xa / adds /
  adcs / lsls r1, r1, 0x14 / lsrs r0, r0, 0xc / orrs`. In ARM code it is `smull / adds 0x800 / adc / lsr 12 / orr lsl 20`.
- Two nops and `bkpt 0` in the code are a breakpoint the original asked for: `asm { nop; nop; bkpt }`.
- Strings and constants of one function lie in its pool in the order of first use.
- The generator of random numbers at `D_027E0C10` (`Random`): `x = x * mul + add` in 64 bits, then the high word times the limit,
  shifted down 32.

## First: the ROM has two settings, `-O4,p` and `-O4,s`

- **How to tell.** A loop whose count is not a constant, or any `while`: `b LTEST / LTOP: ... / LTEST: cmp / blt LTOP` (test once,
  jump to it) is the size setting. `cmp / ble LEND / LTOP: ... / cmp / blt LTOP` (test written twice) is the speed setting. Also size:
  `lsls r0, r4, 0x2 / adds r0, r6, r0` for `&a[i]` on every pass; speed: a pointer that walks (`adds r5, 0x44`).
- **What C.** `#pragma optimize_for_size on` at the top of the file (`off` for the speed part of a mixed file). It gives the size
  code and still puts `static inline` functions in place. `/* @flags -O4,s */` does not: it calls them instead.
- **Where**, by the loops of all listings; the listing marks these functions SIZE (`config/ds/size.csv`), and the rest is speed. Where the
  loops of your function say otherwise, believe the loops and say so in the handover: main 020017A4 to
  02003008, 02009B04 to 0200A050, 0200A9AC to 0200AF40, 0200BC90 to 0200C410, 0200DB0C, 02020798, 0204910C to 0204AAD8, 0204AC80 to 0204D7EC, 0205D928;
  ov2 020E5328 to 020EA0AC, 020EBCE8 to 020ED388, 020EF36C to 020EFB98, 020F7820 to 020FC400; ov7 02101A3C to 02104D14, 02107FE8 to 021082DC.
  Overlays 0, 1, 3 and 4 are speed. The edges lie somewhere before the next loop of the other kind.

## Shapes of loops

- `b LTEST` into a loop with a *constant* count and an unsigned compare (`cmp r4, 0x6 / blo`): `s32 i; i < sizeof(a) / sizeof(a[0])`, a
  signed counter against a `sizeof`. With a `u32` counter or a plain constant there is no jump to the test.
- The test before a loop with a constant count, kept: the counter is an `enum`.
- A counter belongs to its loop: `for (s32 i = 0; ...)` each time, not one `i` for the function. A shared `i` is one variable and
  takes other registers in the second loop.

## Locals, registers, the stack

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

## Calls

- Arguments are worked out from right to left, but calls inside them come first. A value read again after the call (`ldr r1, [r4, 0x24]`
  although it was just tested) means the call stood in a statement of its own before: `Racer *r = racers[me()]; push(r, self->boost);`.
- `mov r0, r5 / ldr r1, [r0] / ldr r1, [r1, x] / blx r1`, the object put in r0 first and the table read through r0: a virtual call. Write
  it as one (`self->draw(x)`, see WRITER.md); a call through a table of pointers gives `ldr r1, [r5] / mov r0, r5` instead.
- A shift done after a call on a value read before it (`ldr r7, [r4] / adds r7, 0x38 / bl / lsls r2, r7, 0xc`): a `static inline`
  that shifts its argument, `static inline void moveTo(Sprite *s, s32 x, s32 y) { s->vt->moveTo(s, x << 12, y << 12); }`.
- `ldr r3, =TABLE / ldm r3!, {r1, r2} / bl f`: a structure of two words passed by value, `f(self, TABLE)`, with
  `typedef struct { void *fn; s32 adj; } Method;`: a C++ pointer to a member. When it is the last call: `bx r3`, no push.
- `lsls r0, r0, 0x10 / asrs r0, r0, 0x10` before a call: the parameter is `s16` and the argument is an `s32`. Two constants without
  the shifts (`ldr r0, =0x11F / b / ldr r0, =0x101`): an `s16` local set by `if` and `else`; `c ? 0x11F : 0x101` has the shifts.

- A call to `divideS32` or `remainderS32` is a call the source makes by name; `/` and `%` give `_s32_div_f`. The listing says which.

- One table read through two constants, "start of the file's tables + offset" and its own address: declare both, the block as
  `extern const struct { u8 before[0x60]; Kind kinds[1]; } D_START;` and the table itself, and read the first entry through the block:
  see `hudFindKind` in `src/ds/racing/hud.cpp`, exact.
- A state compared with a constant (`str rA, [sp] / str rB, [sp, 4]`, and the constant's first word read as "start of the file's tables +
  offset"): the file must define its state constants itself. `python3 tools/ds/tables.py ov1:020F70C8 12 Frog` prints them in the order
  the compiler needs; the class gets the state functions as members of the same name, and a small inline returns the state in the class's
  own type. Then `K == thingState(self)` or `thingState(self) == K`: they give different code and the ROM has both. A constant must not
  be cast to another class's type (it would be filled in at run time). Example: `src/ds/objects/frog.cpp`, exact.
  Where several source files share one table of states, or it holds other things too, use `STATE_IS` and `STATE_DIFFERS` of
  `include/ds/arena.h`: the table declared as one `MethodBlock` under another name than its single constants. Example:
  `src/ds/objects/arenaEgg.cpp`, exact.

- A random number below a limit known at compile time: `randomBelow(n)` of `random.h`. `MATH_Rand32` of `nitro.h` is right only for a
  limit held in a variable.

- Under the size setting an inline called from an inline becomes a real call: `#pragma always_inline on` stops that.
- `thingThink(self->list[i])` in a loop, where `thingThink` is an inline: the compiler can step the pointer by 2 instead of 4, which is
  wrong code. Pass `self->list[i]` through one more `static inline`. `equiv.py` says "off the alignment".

## Tests

- `subs r0, 0x88 / cmp r0, 0x1 / bhi`: `if (x == 0x88 || x == 0x89)`. A `switch` with two cases compares twice.
- `movs r1, 0x1 / b / movs r1, 0x0` then `strb`: `flag = !f()`. `cmp / beq / movs r6, 0x1` before a loop for a value that is stored in
  it: a truth value stored in a C++ `bool`: declare the field `_Bool`.
- `beq L24 / beq L1E` after one compare: `if (p) { if (p) { destroy(p); free(p); } self->p = NULL; }`, with `p` a local: C++ `delete`.

## Other

- `push {r2} / ldr r2, =0xFFFFFC14 / adds r0, r2, r0 / pop {r2} / mov r12, r2 / ldr r2, =f / push {r2} / mov r2, r12 / pop {pc}`: made by the
  compiler for a second base. In C only an `asm` function gives it: see `trackMenuListChoose` in `src/ds/menus/tracklist.c`, exact.
- `x += ` on an `s64` field and `FX_MUL(s64, s32)` give the ROM's `adcs` code. The generator of random numbers calls `_ll_mul`: write
  `r.x = (s64) r.mul * (s64) r.x + r.add` (`mul` first); the `u64` product calls `_ull_mul`, which has no name in the ROM.
- `str r2, [r1, r2]` pairs that copy a vector word by word: `a.x = b.x; a.y = b.y; a.z = b.z;`. A structure copy is `ldm / stm`.

## ARM code
- `smull lo, hi, a, b / adds lo, 2048 / adc / lsr 12 / orr lsl 20`: `FX_MUL(a, b)`. Without `adds/adc`: `(fx32) ((s64) a * b >> 12)`; in Thumb that
  is `_ll_mul / lsls r1, 0x14 / lsrs r0, 0xc / orrs`. By a constant power of two it is shifts, by 7 or 42 `umull / mla / mla`.
- `umull / mla / mla / adds hi, -2147483648 / adc`: `((s64) s * v->x + 0x80000000LL) >> 32`.
- Conditional execution (`ldreq, cmpeq, movne, poplt`) needs no flag or pragma, only plain C. Separate `poplt / popgt` with r0 already
  0: `if (a) return n; if (b) return n;`; one `if (a || b) return 0;` makes a common block instead.
- `movgt / movle` with a value worked out again later (`eye->x - max.x` in a maximum, then in an absolute value): write the expression out both
  times. With named locals the function was 70 of 134 halfwords off, without them exact.
- Hand-written code: `push {r4, r5}` without lr, `pop` then `bx lr`, `eors / movmi`, `add r0, r0, r2, lsr 12`. Write `asm`. One `asm` block inside a C
  function switches off its conditional execution, so make the whole function `asm`; there is no intrinsic for `clz`.
- A store that comes after other stores the source should follow (`out[3]` after eight array stores): the source has it there.

## Copies and stack
- Vector copies: `ldm r6!, {r0, r1} / stm r3! / ldr / str` in a C++ file is a declaration with its value, `Vec v = self->velocity;`. The
  assignment `v = self->velocity;` copies word by word there. In a C file both give `ldm / stm`.
- Locals whose address is taken lie from the top down as declared, function level first, then those of inner blocks. Spilled plain
  locals mostly follow the same order. `x = a || b;` gets its slot late; `x = TRUE; if (...) x = FALSE;` gets it in the order of declaration.

## Truth values
- `movs r0, 1` first, then the tests, then `movs r0, 0`: `x = TRUE; if (!(...)) x = FALSE;`. Tests first, then `movs 1 / b / movs 0`: `x = a && b;`.
- `movs r1, 0 / ... / mov r1, r0 / cmp r1, 0 / bne`, half of a condition made into a value: `half = a && b; if (!half && !(c && d)) x = FALSE;`, or a
  `static inline BOOL` that is tested. A C++ `bool` inline gives no such value.

## Arithmetic and registers
- `asrs s, x, 31 / eors / subs`: `s32 s = x >> 31; (x ^ s) - s`. `x < 0 ? -x : x` gives `cmp / bge / rsbs`.
- `mov r1, r0 / muls r1, r4, r1 / asrs r0, r1, 0xc`: the product of a local, or of the parameter of a `static inline`. Without the copy
  (`muls r0, r4, r0`): the product stands directly on the call, `f(x) * y >> 12`.
- `lsls r6, r6, 0xc` before the calls that follow a choice of 3 or 1: `r = c ? 0x3000 : 0x1000`. `(c ? 3 : 1) << 12` shifts after them.
- `adds r1, r2, r0` with the operands turned round: writing `b + a` for `a + b` does nothing for two locals on the stack.
  `t = b; t += a; a = t;` does.
- A field loaded before a call and compared after it: a local of its own, `s32 player = self->player; if (player == f())`.
- Callee-saved registers follow the order of declaration (three cases: `patchCutRows`, `patchFadeHeights`, `areaTreeFindCorners`).
- An `lsl 16 / asr 16` moved out of a loop, for an argument that is an `s16`: the variable is `s32`.
- A result nobody uses can be the game's own mistake: `FX_MulFunc(angle, -1)` in `carDrive` is thrown away. Do not assign it.

## Found in the second pass

- An integer type that is not quite the same keeps a copy. `s32` is `int`; a local or a parameter of a `static inline` that is `long`, `u32` or an `enum`
  keeps a register of its own where an `s32` is replaced by the value it was given.
- A state compared alone in an `if` reads the state's function a second time before the test for NULL; one of several joined by `&&` does not.
- The words `0x34, 1` in a state constant are a pointer to a virtual function: declare it in the struct whose constant it is, not virtual again.
- A constant that nothing reads must still be defined when it lies between two others, and so must tables of numbers between them.
- `Vec v = { 0, 0, 0 };` stays in the code where a `vecSet` on a local is folded away.
- Two loops with one counter declared before both give other registers than a counter for each loop. Both occur in the ROM.
- A local flag declared `bool` in place of `BOOL` changes when it is stored and which register it has; three functions became exact by it.

## Found in the third pass: the last hundred functions

What made them exact, the most frequent first. Each has been tried on real functions; none is a rule for every place.

- **Flags as `bool`, small numbers as `u8`, `u16` or `s16`**, for locals and above all for the function's own PARAMETERS. Compare them with the
  prototypes in the files that call it: a parameter's type explains reloads and spills and leaves no other trace.
- **A copy that stays**: a local that is `long`, or of an `enum` type, is not replaced by the value it was given.
- **The sides of a compare or a sum in the wrong order**: hand one of them through a `static inline` that takes or returns an `enum`. The library's
  inlines for registers of the screen do take enums.
- **A field read again where ours keeps it**: read it through a `static inline` with a pointer to `const`, as a member function that is `const` would.
- **An inline that changes its own parameter** (`x >>= 8; return x;`, `p += n; return p;`): the value is kept and moved out of a loop, where
  `return x >> 8;` is put in place each time.
- **`b` to the next instruction, or a constant formed anew after an if**: the last statement stands in both arms, and the compiler joined them.
- **`*p = x; p++;` and `*p++ = x;`** give other registers in the whole function. So do `i++, left--` in the head of a loop and in its body.
- **Declarations**: C style at the top of the function, even for what is set much later; one counter for all branches or one for each; the value in
  the declaration or in a statement of its own.
- **One variable used twice** (a sum, then the mean of it), or one expression split in two statements.
- **Two stores in the wrong order, or a load past a store**: neighbouring globals are one struct. **An address loaded twice, too early or too late**: the
  file defines that table itself, so write its rows there in place of `extern`.
- **Bytes of the frame that nothing uses**: a local is a larger struct than it seems; read the function that fills it.
- Two neighbouring words set together can be one `s64`. A constant pointer is not folded into an address, a constant integer is.
- Another version of the compiler: `surfaceTest.cpp` and `surfacefilters.cpp` are exact with 1.2/sp4 and with no 2.0.

## More tools

- `tools/ds/field.py LIST.csv [--write]` renames fields of structures (`header,struct,field,new`): the compiler finds the uses, and nothing
  is written unless every object stays the same.
- `tools/ds/assets.py check | list | get NUMBER FILE` reads the cartridge's files.
- `tools/ds/search/search.py PLACE` looks for the wording by itself: it rewords the function's C at random, compiles many at once and goes on from the
  nearest. `attempt()` in it scores wordings written by hand, some 400 a second: all combinations of four to seven small choices take a minute, and
  found more than the random search did. The head of the file says how to use both. A wording may change the meaning, so a result counts only
  when it is byte exact, and then as the plain C it stands for.
