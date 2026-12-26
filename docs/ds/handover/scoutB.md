# Handover: scoutB (lots itcm-02 and main-24)

## Files

- `src/ds/math/fxVector.cpp` (itcm 01FFB12C to 01FFBBC8, 26 functions, all exact): steps toward a value, matrices from angles, the
  hardware divider. Ten are the game's own hand-written assembly and stay `asm`, with C beside them under `DS_NO_ASM`.
- `src/ds/math/placed.cpp` (01FFB060, 10, all exact), `areaTree.cpp` (01FF9E18, 6, all exact), `waterPatch.cpp` (01FFA2D0, 8, 7 exact).
- `src/ds/racing/car.cpp` (main-24, 32 functions, 29 exact), `include/ds/racer.h` (`Racer`, 0x105C bytes of it known; the car derives from it).
- 82 functions: exact 66 after the first diff, 75 after the second, 78 at the end. The other four are EQUAL in `equiv.py`.

## Not exact

- `carDrive` (30 halfwords of 1,990): two spilled locals have each other's stack slot (14 and 10), two loads stand one or two places off,
  two scratch registers are swapped at the last test. `carUpdateSound` (4): one product goes through r3 where the ROM has r2.
  `carChooseEngine` (5): the high word of a random number is made zero two instructions early.
  `patchDraw` (1 instruction): the ROM loads `texture.format` a second time for the palette call.

## Compiler version

Default is 2.0/sp1p5. All files with every version, 82 functions: base 76, sp1 78, sp1p2 78, sp1p5 78, sp1p6 78, sp1p7 78, sp2 78,
sp2p2 77, sp2p3 77, sp2p4 77. `base` loses `patchFadeHeights` and `searchU16`; sp2p2 and later lose `patchFadeHeights`, and `carDrive`
goes from 30 to 566 halfwords. sp1p6, sp1p7 and sp2 have the same 78, but `carUpdateSound` is 17 off, not 4. So sp1, sp1p2
and sp1p5 fit best and cannot be told apart by these files. (Run with car.c and the others as C; the `.cpp` files were only graded with the default.)

## Rules

Measured by a small file through the compiler or by a function that became exact. Where only a try failed, it says so.

### ARM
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

### Copies and stack
- Vector copies: `ldm r6!, {r0, r1} / stm r3! / ldr / str` in a C++ file is a declaration with its value, `Vec v = self->velocity;`. The
  assignment `v = self->velocity;` copies word by word there. In a C file both give `ldm / stm`.
- Locals whose address is taken lie from the top down as declared, function level first, then those of inner blocks. Spilled plain
  locals mostly follow the same order. `x = a || b;` gets its slot late; `x = TRUE; if (...) x = FALSE;` gets it in the order of declaration.

### Truth values
- `movs r0, 1` first, then the tests, then `movs r0, 0`: `x = TRUE; if (!(...)) x = FALSE;`. Tests first, then `movs 1 / b / movs 0`: `x = a && b;`.
- `movs r1, 0 / ... / mov r1, r0 / cmp r1, 0 / bne`, half of a condition made into a value: `half = a && b; if (!half && !(c && d)) x = FALSE;`, or a
  `static inline BOOL` that is tested. A C++ `bool` inline gives no such value.

### Arithmetic and registers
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

## Facts for others

- Angles: 0x100000 is a turn. itcm 01FFC288 sine, 01FFC2C0 cosine, 01FFC2F8 cosine returned and sine stored, 01FFC350 angle of a
  direction, 01FFBFDC normalises and returns the length, 01FFBB10 scales a vector, 01FFB23C steps, 01FFB20C approaches, 01FFB160 between
  two values, 01FFB258 divides. main 0200FEC4 clamps. main 0201DCC8, DD28, DD9C, DE20, DE70: a sound plays, stop, volume, side, pitch.
- The car has two tables, 02096D4C and 02096D78 at +0x48; the first entry of the second is a thunk made by the compiler.
- Names in `scoutB.csv`: gCarEngines, gCarEngineUsed, gCarWheels.

## Tools and documents

- `patchDraw` is marked SIZE, but it is speed: its counting loop is tested twice. Under the size pragma it came out 34 halfwords short,
  without it 2. Its other loops jump to the test because their conditions have two parts. A `while (a && b)` is no proof of the size setting.
- The diff counts halfwords by position, so one missing instruction reads as 1,002 of 1,164. The count of lines says more.
- `_ull_mul` and `_ll_mul` are one routine in the ROM and only the second has a name, so unsigned 64-bit products need a cast to `s64`.
