# From the listing to the C: IDO 5.3, `-O2 -mips1`

What turns C into this ROM's words. The first part was measured on this game, the second on another
IDO 5.3 game of the same years and holds here unless marked.

## This game

- The code is `-O2 -mips1 -G 0 -non_shared -Wab,-r4300_mul`: a load is followed by a `nop` when its
  value is wanted at once. Those `nop`s say nothing about the source.
- **Operand order of an address.** `slots[i].f` gives `addu rd,base,offset`. A pointer set from
  `&slots[i]`, or `(i + slots)->f`, gives `addu rd,offset,base`. Match the ROM's order by choosing.
- **A copy after the address** (`addu v0,..` then `move a1,v0`) is a pointer variable whose first use
  is through the expression. No copy: every use is the same expression, `slots[i].f`, or the
  pointer is only used in one block.
- **A strict compare stays strict**: `sltu at,a,b; beqz` skips when `a >= b`, so the body runs on
  `a < b`. Read each compare; do not write the test that seems sensible.
- `for (i = 0; i < n; i++)` over `table[i]` becomes `blez n` and a walking pointer compared with the
  end by `sltu`. A pointer loop in the source has the `sltu` before the loop too.
- A small constant loop is unrolled by 4 only when its counter is used for nothing else afterwards.
- A counter in a global read again on each pass (`lw` inside the loop) was written as the global.
  Writing a global table's index out each time (`gT[gN].x`) loads `gN` again after a loop; when
  the ROM keeps the address across the loop, a pointer variable holds it.
- `x * 20` for a structure's size is `li 20; multu`; a sum of shifts means a power of two nearby.
- Stack homes go down from the top of the frame in the order of declaration. A value kept at a lower
  place than ours has locals declared before it.
- Interrupt masks, sound handles and other values live only across calls sit in the frame; they are
  ordinary locals.

## Frame and declarations

- Every local has a home, from `sp + frame - 4` down in declaration order, used or not; locals of
  inner blocks lie below. Each display-list macro takes a slot for its pointer. Compiler temporaries
  (values saved over calls) go below the locals. Arguments past the first four are at `sp + 16`.
- One word too many with all homes right: a call inside another call's arguments, or `?:` inside a
  comparison. Put it in a local.

## The front end

- Assignments evaluate the last term first: write the natural order of the formula.
  `x += e`, `x = x + e` and `x = e + x` all differ; `+=` loads `x` last.
- A comparison loads its left operand first.
- Float literals are kept apart by spelling; `x * 2.0f` becomes `add.s`; `/ 256.0` becomes a multiply.
  An unsuffixed `0.5` is a double: `cvt.d.s`, `mul.d`, `cvt.s.d` in the ROM say so.
- Prototypes decide registers. A function declared `int` that is really `void` keeps v0 busy after the
  call; an argument too many claims a register. Check prototypes first when v0/v1 or a-registers
  are exchanged. `f32` parameters need a prototype or they are passed as doubles.
- `lb`/`lh` signed, `lbu`/`lhu` unsigned. `sll 16; sra 16` narrows to s16, `sll 24; sra 24` to s8,
  `andi 0xff` to u8. IDO narrows an s16 or s8 parameter on entry.

## Variables and registers

- One variable is one live range. Two unrelated values in one home are one variable; one value in two
  registers may be two.
- v0, v1, a0 to a3, t0 to t5, s0 to s8, f0, f2, f12 to f18 hold variables and repeated expressions. t6 to
  t9 and f4 to f10 are taken in turn for passing values. A value the ROM keeps in a variable's
  register where ours has a passing one is a named local we left out (or an expression used twice).
- Reading a field again after a call or a store through a pointer: the source wrote the field again.
  Held in a register over it: a local.
- A store through a pointer may change any global; a store into an indexed global table does not.
- A local whose address is taken lives in memory.

## Loops and branches

- The first arm of an `if` is laid out first, so the sense of the first branch shows the source's.
- `i << 2` keeps the counter, `i * 4` makes a walking offset.
- `do { } while` has no test before; `for` and `while` have it unless the first pass is certain.
- A loop unrolled by 4 has a rest loop first (`andi n,3`), unless the count is constant.
- `switch` with 5 or more near cases gives a jump table; with fewer, a chain of `beq` ahead of all bodies.
- Unlikely branches do not exist in this code (`-mips1`), except in the hand-written files.

## Order of instructions

- The scheduler breaks ties by source line, the lowest first. A display-list macro is one line; two
  statements on one line are one line. Write one statement to a line.
- `x++` on a display-list pointer inside the macro: `gfx = (*dlist)++`, stored before the words.

## Very large functions

Above the optimiser's limit a function is compiled without global optimisation: every variable is
loaded and stored in its home on each use, `register` locals get s0, s1 and so on in order.

## Found while writing the areas

- The compiler turns `x / 8.0f` into a multiplication and leaves `x / 8` alone, also for a float `x`.
  Where the ROM divides or multiplies by a whole number, write the integer: `/ 64`, `* 2`, `scale /= 64`.
- `(angle & 0x3F) << 10`, `(s16) y + 36`, and `& 0xFF` on a field that is a u8 already leave traces in the
  ROM. Write them where the listing shows the `andi` or the shifts.
- A list of pairs of words reached as `list[slot << 1]` gives other code than an array of structures.
- `OS_K0_TO_PHYSICAL` of a fixed display list adds at run time. Where the ROM has a linked constant, add to
  the address as a pointer, so that the linker does it.
- The end of a buffer that touches the next variable is the buffer plus its size. Written as the next
  variable, the compiler shares one register between the two.
- Neighbouring variables that share one `lui` in the ROM were defined in that file; with `extern`
  declarations the two loads cannot be shared (`titleInit`, `joypadResetMap`, `schedYield`).
- Whether a loop is unrolled hangs on what its body looks like to the compiler, and is the most frequent
  reason a long function has another length than the ROM's.
