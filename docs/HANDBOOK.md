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

## Measured with probes

`tools/probe.py` shows what the compiler makes of small forms side by side.

- `return gX == 0;`, `return !gX;` and `return gT[i] & 1;` end in a copy: `sltiu t6,v0,1; jr ra; move v0,t6`.
  With the value or the result in a variable the copy is gone and the value sits in v1. The same for a
  function returning u8, where `andi v0,t6,0xff` is the copy.
- `r = p->x + (p->y - p->x) * t; return r;` keeps `p->x` in a high register (f12) as a repeated expression,
  and ends in `mov.s f0,f2`. With `p->x` in a variable of its own the registers are others and the copy is
  gone. In general: a value the ROM holds in a higher register than ours, or that ours has in the
  first free one, was an expression written twice and not a variable; and the other way round.
- A product in f0 or f2 where ours has f4 to f10 is a variable: `f32 level = a * b; f(c * level)`.
- A 64 bit variable, or neighbouring words of a structure or array, share one `lui at` only when the
  variable is **defined** in the file. Drop the `extern` in the file it belongs to (no starting value is
  written; it is in the ROM). With `extern` each word takes a `lui` of its own.

- Two values in one register at different places of a function are often **one variable used twice** (`turn` first holds the start timer, later an angle): the
  second use raises its rank, and every register after it falls into place. Merge them, but keep the homes (`bossDiveUpdate`, `bossRaceEnd`).
- `li rX,const` repeated at the end of every case of a `switch`: the switch has a `default: break;`. Without it the constant is loaded once after the switch.
- `gT[i].a`, `gT[i].b` written as the indexed global each time evaluates the terms of a `|` or a sum in another order than `p = &gT[i]; p->a`: where the ROM loads the
  fields of a colour in the order b, r, g, write the global with its index in each term (`fogDraw`).
- A pointer set at the very top of a function (`fog = &gFogs[view];` before the tests) leaves its code where it is used, but lets the stores keep their order
  and the restores of s0, s1 stay at the end. Set after the tests, stores and restores move up (`fogSet`, `fogChange`).
- A second use of the parameter `entry` through a typed copy (`ByteEntry *e = (ByteEntry *) entry;`) puts it into an a-register after a call; without the copy it is a t-register.
- `x = p->n + 1` and `x = p->n; x++;` give the same instructions but another rank for `x`, and so other registers. When two variables have changed places, try
  this and `now++; *p = now;` for `*p = now + 1`. `bit <<= 6; if (!(m & bit)) m |= bit;` keeps the shifted value in a t6 to t9 register over the branch.
- `entry.id = objectId & 0xFF` into a u8 leaves no instruction but takes one t register more than `entry.id = objectId`; every later t register moves on by one.
- `Object.particleFlags` (0x74) behaves as a **u32**: with s32 its `= 1` shares one constant with every other 1 of the function and the registers go wrong; as u32 the
  1 of `behaviorId == KIND_RACER` or `hitKind = 1` gets an a-register of its own, as in the ROM. Until the header says so: `*(u32 *) &obj->particleFlags = 1;` (`weaponBalloonUpdate`, `shotLoop`).
- `OS_K0_TO_PHYSICAL` as the SDK has it, `((u32) ((char *) (x) - 0x80000000))`, gives the ROM's code where `((u32) (x) + 0x80000000)` takes one more register and a larger frame (two constants 0x80000000 instead of one) as soon as one argument is a local pointer and another a global. Until the shared header has it: `#undef` and define it so in your own .c (`snowDraw`).
- Row fields copied to a global structure: `gA.x = gTable[k].x` keeps both sides apart (loads gathered, stores through one base); through a pointer `row->x` each store takes a `lui at` of its own (`weatherStart`).
- `do { } while (n < 2)` and `while (n < 2) { }` with a known first pass give the same loop but other registers: the `while` form counts one use of `n` more (`levelGetName`).
- `(p->x & 0xF) << 4` stored into an s8 leaves no `andi`, but takes one t register more, as `& 0xFF` does (`levelListInit`).
- `move a0,v0` (or t0) before a call, where ours has the value in a0 from the start: the argument is **converted** on the way, a handle kept as a pointer and passed as s32 or the
  other way round. `void soundPointStop(s32); soundPointStop((s32) door->sound);` (`solidNoisyLoop`, `ttDoorUpdate`).
- `lb a0; andi t,a0,0xff; move a0,t`: the parameter is a u16 and the argument `(u8) p->s8field`; with an s32 or u8 parameter the `lb`, `andi` or both go away.
- A small local used as a mask in a loop (`light->mask & mask`) that the ROM holds in a register and saves once before the loop is a u8, not an s32 (`objectSetLights`).
- The same number spelled in two ways (`1.0f` at the top, `1 / length` in a loop) makes two constants with a register each; spelled alike it is one, live over both places, which can push a float variable into memory or out of it (`waveTrianglesIn`).
- A loop written on one line, `for (j = 0; j <= n; j++) { t[k++] = c[j]; }`, leaves the counters' steps in the order written; with the body on a line of its own the step of the `for` line comes first (`wavesMakeEdges`).
- `y + (s16) (f * g)` stored into an s16 leaves no shift in the ROM but takes one t register more than `(s32)`; every later t register moves on (`waveTrianglesIn`).
- **Homes go by the order of appearance over all blocks**, and every display list macro has a hidden pointer in a block of its own that takes a word. Homes that begin 4 bytes lower for each macro
  before them prove locals declared inside a block after those macros (`hudDrawStart`: two `hudColour`, then the block with `pitch`, `racers`, `count`): move the declarations there, do not add unused ones at the top.
- `if (p)` and `if (p != NULL)`, `while (s[i])` and `while (s[i] != '\0')` differ: with the compare a value that is also a repeated expression gets one more register and a `move` (`nameTrim`, `menuSpriteDraw`).
- An inner loop that ends in `slti at,j,n` and not in `bne`: its counter is **used again after the loop** for something else (`trophyRankingsSetUp`). An array whose neighbouring elements share one `lui at` is defined in the file.
- Pointers kept for each of several elements (`va = &vertices[a]; vb = ...`, all set before the tests) and `c + vertices` written in every term give the same instructions but other registers (`edgeIsSame`). The other way round, a local `batch` or `triangle` pointer the ROM does not show costs words: `batches[b].x`, `triangles[t].v[k]` written out each time (`modelFindEdge`, `modelFindNeighbours`).
- Loads of a row's fields go in the order of the statements: start, vertexStart, end. A parameter changed in place (`scaleY *= scale;`) loads straight into the register of the product; a local copy takes one more (`matrixDrawPair`). `index = a + b; index += 10;` ranks `index` higher than one sum (`screensUpdate`).
- Buffer addresses summed through a constant index held in a variable (`players = 3;` then `gGfxCounts[players]`) are stored through a `lui at` of their own; with the literal `[3]` they share a base register (`buffersInit`). A size rounded up with `if (n & 255) { n = (n & ~255) + 256; }` is not folded to a constant, `(n + 255) & ~255` is (`ghostFileBytes`).
- A `b` around nothing after a branch, or a value set to 0 before the test, is an else arm: `if (flip) { s = w; } else { s = 0; }` (`texturesDrawScaled`). `case 2:` and `default:` with the same body written twice, and a constant set after the switch and not before it, give the ROM's code in `gameLoad`, `gameSave` and `gameErase`.
- `gT[first + count - 1]` written out in a loop becomes two shifts (`first * 4` and `count * 4`, one kept over the loop). Where the ROM adds first and shifts once, there is an index variable: `index = first + count - 1; gT[index]` (`actorPlace`, 901 words to 144 with the order of the sums).
- Two pointers set one after the other are loaded in the reverse order, and the one set last is the one that goes to memory when registers run out: change the two statements about (`modelLight`). A race time, a list place or a flag that sits in the register of an earlier value is that same variable again (`usable` in `nodeFindWay`, `vehicle` in `timesUpdateRecords`).
- An index written out as `(i << 1) + n` everywhere, with no variable for `i << 1`, is another code than `k = i << 1; k + n`: other registers and two words less (`transitionIrisBegin`). A list of eight bytes for each column is `list[column << 3]`; `column * 8` gives a stepped pointer in place of the shift in each pass (`swellsUpdate`'s file: `swellMove`, `swellAdd`, `swellRemove`).
- `gA = 0; if (c) { gA += 2; }` leaves `li t,2` and no load, but gives `gA` one use more and takes one t register more than `gA = 2` (`transitionBegin`). Two counters set in one `for (pass = 0, index = p->index; ...)` take their registers in that order (`swellMove`).
- A copying loop the ROM ends by **count** (`bne i,6`) while its pointer walks, and ours ends by address: the table is read with a running index of its own, `t[next]`, `t[next + 1]`, `t[next + 2]`, `next += 3`, not with `t[i]` (`fishInit`).
- `b` to the very next instruction, or the same store in a branch's delay slot and after it: `if (c) { x = A; } else { x = 0; } x = 0;` (`lightAddFromMap`). A value held in a t6 to t9 register over several statements is a variable changed in place: `m <<= 4; n <<= 4; p->a += m; p->b += n;`, `bosses |= 0x800;` (`animatorLoop`, `trophyCabinetLoop`).
- Two compiler temporaries too many in the frame: a call's result inside an expression. `speed = nodePathMove(...); frame += speed * 1.5;` takes them away (`timekeeperLoop`, `wardenLoop`, `objectSetLights`).
- Forms that made menu functions fit: `scale = 1.0f; scale += step / 20.0f;` puts the 1.0 first in the `add.s`, `1.0f + step / 20.0f` puts it second; `bne s2,v0` instead of `bne v0,s2` after a call: the result went into a variable first; `row = first + j` in the loop, not `row++` at its end, computes `row + 1` fresh and steps `row` in place; `y = 30; ... y += 18;` with a call between keeps the `addiu`; `case 5: g = t; break;` all on one line gives `lui g; lui t; addiu t; addiu g`.
- A sum added up in a register over a loop, stored after it and loaded again before the next loop, came in probes only from a `static s32` declared inside the function; extern, defined in the file, file static, array and structure all store in every pass (`romChecksumPrint`). `t[i * 3 + 1]` of a flat table multiplies by 3 and then shifts, `t[i][1]` of `t[][3]` multiplies by 12 (`trackSetUpDraw`).
- A cast on a value stored into an s16 leaves no instruction but moves the t registers on: `(u16)` by one, `(s16)` on a shifted integer by two (`carFly`, 105 words to 10). A function declared `u8` turns `f() != CONST` in a loop into `beq CONST,v0` with no `andi`; with `s32` it is `beq v0,CONST` (`levelGetType`, `racerFindTarget`).
- `frames = updateRateF;` at the top is moved down to its use past a call that stands inside an expression; with the call in a statement of its own (`angle = mathAtan2(dx, dz);`) the conversion stays at the top and is kept over the call (`cameraUpdateFixed`). Two statements on one source line (a macro) keep the order of their stores, on two lines the first is moved ahead (`racerUseItem`).
- Correction to the line on `levelGetType` above: the loop with `beq CONST,v0` is in `racerDropBananas`, not `racerFindTarget`.
- Squares of differences written out, `sqrtf((x1 - x) * (x1 - x) + ...)`, evaluate the last term first and take no homes; three difference variables do neither (`lineNearest`). `f32 point[3]` passed as `(Vec3f *) point` puts `point[0]` before `trans->x` in the sum, `Vec3f point` puts it after (`boostShow`). A clearing loop unrolled in the ROM and not in ours, or the other way round: use the function's other counter, `j` for `i` (`vehicleSoundNew`, `racersSpawn`).
- A value the ROM addresses with a new `lui` at each load and each store, where every `extern` form shares one, was a `static` inside the function (0x800DC6A0 in `audioFrameDone`, 0x800DC6D8 in `vehicleSoundNew`). `value = p->n; value |= K;` gives `ori t6` before a branch (`objectMapLoad`).
- A word too many or too few **between** two homes: the unused locals stand between those two in the declaration, not at the end (`hudDrawBalloons`: `balloons`, two words, `time`). An address pair in the wrong registers in a copying loop: write `t[order[i]]` out each time, without a local for the index (`ghostMenuSort`).
- Two outer passes that end in `li at,2; bne` with the counter's `sw zero` early were a `do { ... pass++; } while (pass < 2);` and not a `for` (`nameEntryDraw`). A value set and then changed before it is used again must be read from its table each time, not from a local, or a flag made from it is worked out again at each use (`creditsLoop`).
- `(1 - x)` and `1.0f - x` are different constants to the compiler and do not share a register; `x <= 0`, `x = 0` and an integer sum that comes to 0 share the one zero (`wavePatchPlain`). `(n + 1) << 1` stays whole, `(n + 1) * 2` is spread out to `n * 2 + 2` (`wavesDraw`). `#define OS_K0_TO_PHYSICAL(x) ((u32) ((char *) (x) - 0x80000000))` keeps the constant in one register over a function (`wavesDraw`, `particleBuildTrail`).
- An array inside a local structure: `noted = dump.history; noted[i] = ...` gives it a base of its own and keeps the counter of the loop (`crashSaveFault`). The nops after an endless loop fill up to the next 32 bytes of the file, so their number says nothing about the source.
- Homes 8 or 12 bytes apart between two known locals, in several s8 or s32 of one function, place each unused word exactly: declare it between those two (`hoverUpdate`: all homes and the frame right). An s16 in the gap in front of an s32 costs no room (`racerAiPlan`). A result kept in the same register as another local over the function was that local (`hoverUpdateCamera`: the sideways slide is `amount`).
- `x = f(); x -= y;` moves the shift behind the reloads, where one statement does not (`butterflyUpdate`). `ptr = (T *) &obj->prop0;` as the first statement keeps the address in a register, set later it is folded into the offsets (`trapUpdate`). A loop with its bound read from a field in the condition is not unrolled, with the bound in a local it is (`musicFadeInit`).
- Homes of a compiler's own spilled values follow the order in which the expressions first appear. A register that a loop's counter has, seen earlier in the same function as `mflo t0` in the middle of the temporaries' row, is the same local used before for something else: `j = trail[i].age * 5;` and then a flat table `colours[j]`, `colours[j + 1]` (`titleDrawCast`). A long list filled from a global table: read the table's address into a local and define the arrays in the file with their sizes (`menuLoadText`).
- Four neighbouring words cleared as `lui at; sw; sw; lui at; sw; sw` were one array defined in the file and `for (i = 0; i < 4; i++) { gV[i] = NULL; }` on one line; with the body on its own line the first two stores change places (`menuOpen`). A constant loop is unrolled only when its counter is not used by a later loop (`menuInit`). A shift as part of the assignment (`glow = blink << 3`) counts fewer uses than `glow = blink; glow <<= 3;` and can exchange two saved registers (`audioOptionsDraw`).
- `a | 0x100 | 8` goes straight into the variable's register where `a | 0x108` takes an `ori` into a temporary and a `move` (`objectDrawSprite`). A pointer whose fields are read once each, written out as the full expression every time (`obj->vertices[model->attachPoints[k]].x`), gives the same loads, takes a word off the frame and raises the rank of `model` (`objectDrawModel`).
- A quotient that the ROM keeps in one register while ours works it out again at each later use was stored back into a variable already used: `dist = (radius - dist) / dist; dist /= 2;` (`objectCollideModelBalls`). A second value in an older local (`j` as loop counter, later as the pressed buttons) shows as one home fewer (`objectsTick`).
- Two counters set to 0 before one loop come out in the order of the `for` header: `for (i = 0, waters = 0; ...)` puts `i` first where `waters = 0;` on the line above does not (`surfaceFindWater`). `distance = 0;` with an int 0 keeps its own `mtc1 zero` next to a shared `0.0f` (`shadowsUpdate`).
- Values worked out once from floats and stored in s16 fields are s16 locals: each conversion then keeps its own `cfc1`/`ctc1` (`voidAddWall`). A field read once and compared shows in `v0` when it went through a local (`playerIndex` in `shadowsUpdate`). An unused s64 local declared last takes room on the frame, an unused word there does not (`blockInView`).
- `x = -1.0f;` before a test and `x -= y` after it loads the constant at the start of the block; `x = -1.0f - y` in one line loads it late (planeUpdate, sinking in water).
- `if (c) { a = i * 6; } else { a = i << 2; }` leaves a `b` to the next instruction with the shift moved up; the default first and `if (c) a = i * 6;` does not (planeUpdate, turning on the ground).
- `(f32) x * (f32) p->y` on values that are f32 already leaves no instruction, but puts the variable first in the `mul.s` (`seqpSetTempo`). `((u16) a << 16) | (u16) b` takes one t register more than `(a << 16) | (u16) b` (`boostBuildCone`). `x = y = z = 0.0f;` counts one use of the constant instead of three, takes a hidden place in the frame, and can exchange it with another float register (`fishLoop`).
- `default: break;` as the last arm of a switch shows in the ROM as a `b` at the end of the arm before it, and changes the registers after the switch (`soundHandleEvent`). A running index set to 0 and stepped by 3 keeps a register before the loop although no instruction is left: use a later variable for it (`butterflyInit`: `maskU`). `bytes = (u8 *) p; ... *bytes++ = 0;` sets the pointer before the counter, `bytes[j]` after it (`vehicleSoundNew`).
- `total = 7;` directly before `x / total` with x an f32 is folded to `7.0f` (`lui at; mtc1`); set earlier, with a call between, the division gives `li t6,7; mtc1; cvt.s.w` (`racerAiPlan`).
- Two stores exchanged after `if (x > n) { x = n; flags |= m; }`: both statements on one source line give the ROM's order (`racerDriveIntoDoor`).
- Whether a constant loop is unrolled by 2 can hang on one test in its body: `if (racer->floatTime)` counts as smaller than `if (racer->floatTime != 0)` and gives the same code otherwise (`carUpdateWheels`). A field copied to a local and stored in two others, written out each time instead (`racer->cameraYawLag = racer->bodyYaw; racer->heading += racer->bodyYaw;`), raises the field's rank and gives it the earlier register (`carDrive`).
- `angle = (s16) f(...) - y;` and `+= (u16) (...)` instead of `(s16)` differ by whole steps of the temporaries' row and in no instruction (`racerCollideWheels`). `n >>= 1; n = 40 - n;` frees its temporaries in the other order than `n = 40 - (n >> 1);` (`racerUpdateLoop`).
- Registers of a function without calls go to variables and repeated expressions in the order they first appear, not by weight. Two registers in turn: compute the later value earlier in the source (`tableSize = count * sizeof(MemorySlot);` as the first statement of `memNewPool`, which leaves the code where it was) or give the repeated `*from` a local set after the counter, `for (i = 0, letter = *from; ...)` (`pakFromText`).
- A filling loop whose pointer steps come after the last store ends in `i++;` on a line of its own: `while (i < most) { ...; i++; }` and not `for` (`pakListFiles`). `(u8 *) times + (a * 12 + b * 4) * 2` keeps the sum whole and is still unrolled; `times + (a * 12 + b * 4)` is spread out, with `<< 1` the second pass works it out anew (`gameStateLoadTimes`). `size = (s16) (n * 12) + 8` takes one t register more (`ghostChecksum`); `&data[N] + (i << 3)` adds the N last (`timesLoad`).
- One variable for two short jobs is one live range. In `objectDestroy` the sounds that die at once sit in v0 and the ones kept over calls in s0: two locals (6 words to exact). In `checkpointsInit` the reverse: the next index and the id of the other loops are one variable, which then goes before the flag (11 words to exact).
- `move t2,t3` after a quotient that nothing reads (`textWriteNumber`): `times = n / p; n -= times * p; digit = times + '0';`, the character last. `end += tab - end % tab` puts `end` first in the `addu` (`fontTextWidth`). `-(s16) x` stored into an s16 leaves no shift but moves the t registers on (`transitionIrisUpdate`), and `place = i; ... place--;` ranks `place` above `i` where `place = i - 1` does not (`postRaceDraw`).
- A flag `x == K` that the ROM works out by `xor` with K in a register while the switch after it compares with K again: write the expression out in the flag (`(script[at] & MASK) == K`) and not the variable that the switch uses. An element pointer that starts at the array itself has its count set in the `for` header too, `for (next = i, count = 0; ...)` (`creditsLoop`).
- Buffer pointers set one from the other: `p[1] = (T *) ((u8 *) p[0] + size);` with the size in a local is stored through a `lui at` of its own and loaded again by the next line; with the size as an expression or a constant in the line the stores share a base register and nothing is loaded again (`menuPanelsAlloc`, `trackSelectInit`). The compiler's homes of such sizes give the order in which they were set.
- A sum passed to a call that the ROM keeps in a colour register and not in a t6 to t9 one can be a local that also has another job: `chosen = height + half; screenSetBox(..., chosen);`, where a local of its own takes a word more on the frame (`trackSetUpInput`). `x &= MASK;` on the parameter, then `t[x]` and `gX = x`, keeps the masked value in a temporary, `gX = x & MASK` written twice takes `v0` (`saveOptionsOpenMessage`).
- Values taken from one word go in the order in which the ROM's registers count: `height = SCREEN_HEIGHT(size); width = SCREEN_WIDTH(size);` both at the top of the function, also when the `andi` for the height stands far below (`screenSetBox`, `cameraScissor`). `x1 = ...; y1 = ...;` as two statements on one line come out last one first.
- `lh`/`lbu` into a register with every later t register one or two on: the field was read with a mask that is not needed (`texture->width & 0xFF` of a u8). A parameter copied before its first other use (`dlist = cmd; texture->cmd = cmd;`) gives `move`, after it a new load from the stack (`textureMakeCommands`). A variable has one live range over all its uses, so one local used for two jobs moves others up in the order (`textureLoad`: `offset` later is the place of the commands).
- An index written `n * 2` into 16 byte elements takes one temporary more than `n << 1` or a two sided array, though both end in the same single shift: the ring moves on by one from there (`wavesUpdate`, `wavesDraw`: `gWaveFlatTriangles` is a flat array of four). `behind[i] ^ behind[next]` keeps the order of its two operands (`voidAddBox`).
- A loop over two arrays compares the pointer into the one read first when both are written out each time; with a local pointer for the source it compares the other one. A counter used again by a later loop is cleared in front of the earlier loops instead of inside them (`wavesInit`).
- A conversion named at the top of the function and used in a loop (`zi = z;` before the loop, not inside it) gets its register earlier than the values of the loop (`blockAt`). A loop counter used again for a value read in a later loop saves the register the ROM does not spend (`blockFindCells`: `i = vertex->x`). `~(u8) (1 << n)` takes one t register more than `(u8) ~(1 << n)` (`blockSetVisible`). `leastX = p.x; mostX = p.x;` written as two statements loads into the first and copies to the second, a chained assignment does the reverse (`shadowBoxTouches`).
- Which of two starting values comes first follows from where they stand: `for (j = 0, index = i * N; ...)` numbers the counter before the running index (`shadowSetHeights`), and `m = 0;` on a line of its own before `for (; ...)` moves the address work of the loop's surroundings into the delay slot of the entry test (`shadowCutBlock`). `points[k] = count++;` puts the counter's store before the array's, two statements put it after. A global array reached through a local pointer set before the loops (`heights = gSurfaceHeights;`) makes the compiler read other globals again after each store, the array by its own name does not (`surfaceHeightsAt`). `index = count++;` before the stores leaves the copy in a register of its own (`blockBuildPlanes`).
- Elements written out in a sorting loop (`gActorKeys[i]`, `gActorKeys[i + 1]->entry`), with one local only for the exchange, gave the ROM's registers where two locals `other`, `next` moved every register by one; `objectFree((Object *) obj->data.i)` gives the `move a0,v1` before the call (`cutsceneInit`, 317 words to 0).
- `value *= 32;` in a statement of its own keeps the product in a t register over the next branch, `value * 32` written twice gives it a register of its own (`wardenLoop`). `((Row *) table)[i].field` and `((s32 *) table)[i * 2 + 1]` give the same instructions but turn the t registers (`actorUpdate`, about 250 words).
- **A `lui` of its own at each word of a global, after calls too**, came from a pointer or index set in an earlier block and known to the compiler: `thread = &gCrashSavedThread;` and then `thread->context.a0` (`crashPrint`), or `i = 0;` before the first test and then `gMtxBuffers[i] = ...`, whose value is read back from memory instead of being kept (`buffersMake`). A pointer set in the same block changes nothing.
- A word loaded from its home at the start of a block, well before its use, into a high register, with the masked value in t6: the variable is changed in place, `answer &= MENU_NUMBER;` (`menuFrame`).
- A loop over the racers that reads `other = racers[n]->data.racer;` and writes `racers[n]` out again at each assignment gave the ROM's loads and frame; an `Object *` local for the entry did not (`racerUpdateComputer`).
- A row index changed in place, `i = racer->aiSkill - 2; i <<= 2;`, kept its register, where the one expression `(racer->aiSkill - 2) << 2` gave it another and turned all that followed (`racerAiPlan`).
- A difference kept in a local (`dx = x - startX;`) and first used after a later branch is worked out at the use, not where it stands. When the same local is also loaded from memory elsewhere in the loop it stays in place (`modelPushCorners`). `u32 again` next to `s32 inside` gives its 1 a `li` of its own in place of a `move` from the shared one.
- A size turned into words in place before the copying loop (`size >>= 2; for (; i < size; i++)`) gives the shifted count a register from the t ring and keeps the size's own register for the loop; `i < size >> 2` in the test did not (`objectSpawn`).
- A loop entered with no test, followed by a `b` to the very next instruction, is `do { } while` inside an `if` that has an `else` arm; the same loop with the else value set before the `if` has no such `b` (`racersSpawn`).
- A bit field of `u8` gives each `|=` one t register more than the same field of `u32`, with the same instructions otherwise (`trackPanelsDraw`). A loop over a field's content that holds it in a local for its own test only, and reads the field again in the body (`for (c = p->x; c != NULL; c = p->x) { if (p->x != &h)`), keeps a parameter in its argument register between calls (`menuElementsDraw`).
- A value goes to a saved register once its loads and stores round calls cost more than a quarter of the function's basic blocks: one block more (`y = c ? 12 : 0;` for `y = 0; if (c)`) took s0 out of `fileSelectLoop`. `for (i = 0; i < n; i++, place += 2)` with `t[place]` gives the pointers' step order that `t[place + i * 2]` does not (`trackSetUpDraw`); a pointer set in the `for` header stands behind the loop's constant, set before a `while` ahead of it (`menuDrawNumber`).
- The ROM's .rodata still holds 161 message texts of the test version that no code reads, in source order (0x800E4980 to 0x800E9260: sound, audio lines, objects, track heights, checkpoints, models, camera, level, memory, saves, scheduler, video, textures, sprites, menu items, lens flare, particles, printing, waves). The printing is compiled away, but the test around a text still adds blocks and uses when registers are given out. Write it with `testPrint` of testprint.h: `if (depth >= MAX) { testPrint("text\n"); }`. Only where such a text is in the ROM (`matrixPush`, `matrixPop`, `spriteLoad`).
- `x <<= 16; x >>= 16;` on an s32 gives `sll t,x,16; sra s,t,16`; an s16 variable or an `(s16)` cast gives `sll s,x,16; sra t,s,16` with a later `move s,t` when the value is kept over a call.
- An index kept in a variable of its own (`d = a + b; table[d]`) gives `addu rd,table,d`; the sum written inside the brackets gives `addu rd,sum,table`.
- A variable passed directly as an argument is never given the result register, nor another caller-saved one than its argument register: with that taken it goes to f20/s0 even where f14 to f18 are free (planeUpdate: `lift = ...; part = sqrtf(lift);` put `lift` in f20 and gave the missing 8 bytes of frame).
- The order of a sum of two products decides the float temporaries of everything after it: `[i + 1] * part + [i] * (1.0 - part)`, the car's form, took hoverUpdate from 395 words of f6/f8 swaps to exact.
- Two loops over the same array with the same index variable share the live range of `&array[i]`; another index variable for the second loop parts them and changes which register goes first (`hudReset`).
- An unused text in the ROM means a test whose printing was compiled away: the empty `if` still counts as a use and as blocks. In `menuTextureLoad` the range test of 0x800E8250 puts `texture` in a3 with a save at every call.
- `x = 255; x -= (s32) (255 * d / n);` loads the 255.0f before `d` is worked out, `x = 255 - (s32) (...)` after it, however the product is ordered (shadowBuildMesh, exact).
- An empty printing test after a value is taken from a table can end what is known of the globals read before it: in levelLoad the test of "BossLev problem" makes the header and its race type be read again.
- Short differences kept in `s16` locals, not `s32`, turn the ring of temporaries in a loop the compiler unrolls: objectScrollTexture went from 4 words to exact.
- A table filled through one word pointer (`*word++ = ...` four times a row) steps that pointer before the source pointer; `table[i].field` steps it after (boostBuildCone, exact).
- In a function without calls the registers go out in the order in which variables and expressions first appear. `slot = gT[i].slots; ... slot = &gT[i].slots[next];`, with no local for the table, puts `slot` before the table and gives `addu rd,table,offset` (`memWalkSlots`). A wrong `void` prototype shows the other way too: `s32 rcpStart()` keeps v0 busy after the call and moved two values on to v1 and a3 (`gameFrame`).
- `gBits |= (u8) (1 << n); gBits2 &= ~(u8) (1 << n);` leaves no `andi` but takes the shifted bit from the t ring, where `1 << n` written twice gets a register of its own (`rumbleSet`). An argument read from an array element through a local (`size = offsets[14]; f(size)`) takes one t register more than `f(offsets[14])` (`gameStateInit`). A function whose parameter is never read stores it (`sw a0,0(sp)`): where the ROM has only `jr ra; nop` there was no parameter.
- The spelling of a constant decides which uses share a register: `0` and `0.0f`, `8` and `8.0f` are held apart. If the ROM loads zero again where ours holds it, or the reverse, look at how the uses before it are spelled (planeUpdate).
- `& 0xFFFF` on a value that goes into an s16 leaves no instruction but takes one step of the temporaries: `racer->heading -= temp & 0xFFFF;` (carDriveComputer, planeUpdate).
- A callee-saved register is refused (`split`, the value goes to memory between calls) when its cost, which grows by 0.25 with each basic block of the function, is not below what the range saves: one arm less, such as an `else` after a `return`, can decide it (`soundHandleEvent`). `if (n >= 3) { return; }` in place of `if (n < 3) { ... }` around the rest of a function brought the ROM's temporaries (`vehicleSoundsUpdate`).
- A value worked out and scaled in two statements, `volume = MAX(...); volume = (volume * master) >> 8;`, shares one register, where one expression uses two (`soundHandleEvent`). A float turned into an s32 local once, then used, gives stores of a global their own `lui at` (`racerUpdateCamera`).
- A frame that is some words too large with equal code is often a local too many: the size read back into the variable of the width (`width = videoGetSize(); height = width >> 16 ...; width &= 0xFFFF;`, `backgroundDrawChecker`), or a pointer rounded down in place in place of a second number (`textureLoad`). Two copies of one count become one when the `u16` is used itself in the products and in the loop's test (`textureLoad`).
- `(table + i)->x` and `table[i].x` can put the two loads of a sum in another order, and `if (...) { return a; } else { ...; return b; }` holds one basic block more than the same without `else`, with no instruction; that block can turn a saved register back into loads and stores round the calls (`fileSelectLoop`). Tests that stand ahead of each body are `if` / `else if`, not a `switch` (`optionsLoop`).
- `sll t,zero,3` and a zero kept in an s register over a call come from products with a constant 0 (`sprites * SPRITE_OWN`), one that stands in two sums and another one in the indices; a variable set to 0 is folded away. `n * 1` in a sum keeps `n` as the first operand of the `addu`, and `(u8 *) p + n * sizeof(T)` loads `p` before the index where `&p[n]` loads it after (`particlesInit`, 410 words to exact).
- Eight words of a table all read before the first use, some into f20 to f26, are a loop of four over that table which the compiler unrolled whole (`rainDrawLayer`). `x >>= 8;` as a statement in the body and not in the `for` header puts its store behind the loop's address work (`wavesDraw`, exact).
- Line breaks count in switch arms: with `call(...); break;` on one line, a constant loaded again after the call comes after the addresses loaded again (ROM); with `break;` on its own line it comes before them (`racerUpdateComputer`, 33 words to exact).
- A local used once is put into its place of use when its value comes from locals only, but stays in its register when the expression reads memory: `side = (x - p[0].x) * ...; if (side >= 0.0f)` with the fields written out keeps `side` in f12, with x0, z0 in locals it goes. The order of the two factors in the second product then set the temporaries (`shadowFindGround`, 99 words to exact).
- A counter taken from a variable that already did another job, with no local of its own, takes that variable's register: `for (cell = 1; ...)` after `cell` was the block (`shadowShadeObject`, 203 words to exact), `for (distance = 0; ...)` after the distance (`trackObjectInView`, 184 to 12).
- `now = obj->animFrame >> 4;` in one statement has one definition less than `now = obj->animFrame; now >>= 4;` and so another priority (`objectStepNoise`, exact); a parameter masked in place, `user &= 3;`, instead of a new local for `user & 3` lets the zero set beside it go into the delay slot of the test before (`nodeNext`, exact).
- A count the ROM keeps loading and storing in the frame, with an odd unused word beside the locals, had its address taken: `found = &count; ... if (*found != 0)` (`nodesInit`, 263 words to exact). Where `default:` stands in a switch, first or last, moves the registers of the values set in it; `shift = 4; mask = 4095;` on one line sets the order of the two stores; a second counter belongs in the `for` header, `j++, k++` (`modelMirror`, 196 words to exact).
- A plane read as four numbers out of a flat `f32 *`, `planes[(number << 2) + 1]`, holds the plane's number in a v or a register that no instruction shows, while its value passes through a t register (`blockHeightsAt`, exact). A comparison of two tests has the second operand first, `bne t,side`, when the first test is written out again in it in place of `side`; `packed += SIZE - size;` adds first and then subtracts, `packed + SIZE - size` the other way round (`trackLoadLevel`, exact).
- A local pointer to a global array, set at the top of the function before its first tests, decides whether the limit or the walker of an unrolled loop is set up first (`surfaceFindWater`, exact; the fill loop of `surfaceHeightsAt`).
- A function in which the compiler spills one of its own temporaries is generated twice, and the t6 to t9 row of the final code starts where the first run ended: then every t register is off from the first line although the cause is one register somewhere later (`flareDraw`). Two products added to a third with the ROM's last one first: write it first, `z * line.z + (x * line.x + y * line.y)`.
- -1 stored to a `u32` field is another constant than -1 stored to an `s32` field beside it, so the ROM's two registers for one value show the types (`wavesMeasureDepths`). `frame <<= 3;` in a statement of its own before the index gives `frame` the uses that win it v0 (`particleDraw`).
- `n++` twice (or `*p++` for every read) in place of `n += 2` or `p[0]`, `p[1]`, `p += 2` gives the same instructions but counts more uses and raises the variable's rank (`creditsLoop`, exact); a counter used again for a second job far away ranks lower, so give that job its own variable (`magicCodesLoop`, exact). A call written inside the argument, not kept in a local first, puts its `move` behind that of the next value (`creditsLoop`).
- `switch` takes a hidden word of the frame below the locals, also for a plain variable. A spilled value 4 bytes too low with a switch in the function means one local too many above it, and locals of a block that follows a display list macro belong inside that block (`hudDrawTimeTrial`, exact). `f > -(a * b)` and `-(a * b) < f` exchange the operands of the product.
- An address of a global passed as argument and used again in the next one: `start = (MemorySlot *) (s32) gBssEnd;` works it out in its place, without the `(s32)` it is loaded at the top of the block (`memInit`). A sum that goes straight into an argument register, without `move a1,v0`: the same u32 sum in both calls, `(u32) data + fullSize - size` (`romLoadPacked`).
- A parameter the ROM keeps in its home over calls while ours has it in s0: it was copied to a local at once, `count = players; gBuffersFor = count;`, and the local is used from there on (`buffersMake`, 166 words to exact).
- `angle = turn & 0xFFFF;` into an s16 drops the `andi` but leaves a `move` of the turn before it is narrowed in place; `angle = turn` narrows straight from the turn (`snowMakeSway`, 24 words to exact). `(a - ANGLE(b)) & 0xFFFF` stored into an s16 leaves nothing but sets the t registers after the division (`hudDrawAll`).
- `*from == CONST` written out in the test puts the constant first in the branch; through a variable (`letter = *from`) the variable comes first. Set the variable only where it is stored (`textPutNumber`).
- `(T *) ((s32) memory + n * sizeof(X))` puts the base first in the `addu` where `(T *) (memory + n * sizeof(X))` puts the offset first; in a sum of several blocks only the first one needed it (`lightsInit`, exact).
- `if (A && B) { continue; } ...` in place of `if (!A || !B) { ... }` around the rest of a loop holds one basic block more: it turned two saved registers and let a value into a register inside the loop (`racersSpawn`, 920 to 1124 words equal when lined up).
- A counter whose loop is over, used again for a value in the next lines (`x = 0x82 << i;` after `for (x ...)`), keeps that loop from being unrolled (`trackSelectInit`, 220 words to exact); one variable for both counters of a function and for the value between them settled s0 against s1 (`pauseMenuDraw`, exact).
- `a = b = "~"` counts two uses of the address and puts its `lui` in v0; `b = "~"; ... a = b;` with the copy last in the block leaves one use and a t register (`pakListDraw`, exact). An unsigned local keeps `(x - 26) + 8` from being folded (`pauseMenuDraw`).
- A long straight run is cut into blocks: a new one begins after the statement at which about 20 reads of locals have been counted (`p->x = local` counts two). Values are loaded again there. When the ROM cuts earlier than ours, a constant stood in a local set before an earlier `if` (`z = 20; alpha = 255;`: `skyDrawColours`, 53 to exact); when it cuts later, a pointer to the row saves reads (`blockBuildPlanes`)
