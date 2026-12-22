# hand: the functions written in assembly

Files: `asm/objects/objshade.s`, `asm/objects/animate.s`, `asm/tracks/collision.s`, `asm/math/mathutil.s`,
`asm/system/inflateblock.s`, `asm/system/entry.s` (57 functions, all byte exact, named, with named labels), and
the same in C under the same stems in `src/objects`, `src/tracks`, `src/math`, `src/system`: 57 of 57 written,
4 of them byte exact, 47 more EQUAL. `mathutil.c` is compiled with `-mips2`, for `sqrt.s`.
## Not EQUAL, and why

- `interruptsOff`, `interruptsRestore` (DIVERGENT): C has no word for the status register, so they call
  `__osDisableInt` and `__osRestoreInt`. The checker sees a call the ROM does not make. In a
  copy of the checker that runs the two library functions, both are EQUAL (303 runs, 100%).
- `debugWatchWrites` (DIVERGENT, unreached): writes WatchLo and WatchHi. The library calls for them are not in
  this ROM, so the C names functions without an address. It was not checked by running.
- `programStart` (DIVERGENT): sets sp and jumps; C calls. With the jump taken as a call, in the copy, .bss is
  cleared alike; what is left is the frame of the next function, which lies on another stack.
- `mathAtan2f` (THIN, 52%): 11 of its 23 instructions, from 0x80070780 on, are a square root nothing reaches.
  `mathSqrtFixed` in `mathutil.c` is that code, untagged (the map has no function there); checked by
  hand, EQUAL (302 runs).
- `hitListMovePoints` (DIVERGENT): only when the hit list starts with a facet. The register for the block's
  planes is then unset in the ROM too; `hitListGather` always puts a block first. With that register and our
  variable both starting at 0, in the copy, it is EQUAL (316 runs, 98%).
## The checker and tools

- An argument made up at random that falls in 0x04000000 to 0x04FFFFFF (physical) is used as a hardware
  address, not made a pointer; then the order of loads and stores counts. Some statements in `mathutil.c` and
  `animate.c` stand in the assembly's order, and `mtxFixedToHalves` stores through `volatile`, for this alone.
- `rom.py` has `BSS_S` 0x800FBF60; `programStart` clears from 0x800EBF60, 0x41490 bytes. So the checker and the
  image take ROM bytes for the first 64 KB of .bss. Not changed.
## Facts for others

- `mtxScaleY(m, factor)` reads one number through a3, left there by `mtxFromTransform`. C callers must leave
  a3 alone between the two calls, as `func_80069484` does.
- Angles go in as s16; `mathSin` and `mathCos` give 16.16, `mathSinf` and `mathCosf` floats. `mathAtan2(x, z)` and
  `mathAtan2f(x, z)` give 0 to 0xFFFF, 0 along z. `randomRange(low, high)` includes both ends.
- `objectAnimate` takes `ModelInstance.vertices[2]` as Vec3s places, not Vertex; `inst_14` is the last animFrame
  (16ths of a frame), `animationFrame` the whole frame. `ObjectModel.mdl_4C` is an s16 list: for each vertex its
  moving place or -1. `animations` is a list of 8 bytes: data, number of frames.
- `ObjectShading.shade_1C` to `shade_20`: the light's direction; `shade_28` ambient and `shade_2C` direct part.
