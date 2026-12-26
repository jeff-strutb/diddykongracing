# main02: lots main-06 to main-09, 423 functions

401 exact, 21 equal in all runs (two of them THIN), 1 reported DIVERGENT without effect (wirelessHostSteps). Nothing is missing or a stub.

- `src/ds/net/`: `internet.cpp` (line, login, friends, matches; `gInet`, 28D4 bytes), `downloadplay.cpp` (sending the program to
  consoles without a card), `wireless.cpp` (play in one room; `gWireless`, 20EC bytes), `messages.cpp` (queues, packets, barrier, clock).
- `src/ds/system/`: `assets.cpp` (packs of files from assets.bin), `errorscreen.cpp`.
- `src/ds/objects/`: `object`, `spawner`, `objectlist` (and the table by key), `spriteobject`, `modelobject`, `touchobject`.
- `src/ds/math/`: `box`, `fxMath`, `crossings`, `numbers`, `matrix`, `votes.c`. `src/ds/drawing/billboardModel.cpp`, `src/ds/tracks/hitMeshBuild.cpp`.
- Headers `netmessage.h`, `wireless.h`, `assets.h`, `object.h`.

Kept as `func_...`, purpose unknown: 0200DEE8, 0200E668, 0200E66C, 0200E6AC.

## Not exact, and why
- wirelessHost, HostSteps, ScanSteps; downloadStart, Update, StartSteps; assetFileOpen, FileRead, FileClose: the ROM's file defines the
  global itself. Then `&object` and its fields get separate pool words. With `Wireless gWireless;` in place of `extern` the sizes of the
  three wireless functions are the ROM's, but grade.py cannot place `.bss` and finds no address. If it learns to, drop the `extern`.
- wirelessHostSteps DIVERGENT: r2 at the call of WM_SetParentParameter is a leftover; that function takes two arguments and does not read it.
- assetPackRead: registers and two sums in another order; the unreached part (pack too big, counts what is missing) read against the listing.
- wirelessAddPlayer, RemovePlayer: the two halves of an if stand the other way round. objectListFindNext: a compare with its sides swapped.
- netPacketsAdd, assetListRemove, spawnerMeasure, mostChosen: registers. netMessagesPacketIn, touchObjectCheck, assetExtrasAdd, inetAlloc,
  hitMeshSetFresh: order of instructions or a value kept elsewhere.

## The compiler
- The marks SIZE at 0200A9AC to 0200AF40 and 0200BC90 to 0200C594 are not size: `#pragma optimization_level 2` with
  `#pragma opt_common_subs off`; internet.cpp and wireless.cpp have opt_common_subs off throughout (optimization_level sets it back).
- assetPackUnpack: `#pragma opt_strength_reduction off`.
- `movs r0, 0` first and one way out: `BOOL is = FALSE; do { if (!a) break; if (!b) break; is = TRUE; } while (0); return is;`.
- `asrs / eors / subs` is `(x ^ (x >> 31)) - (x >> 31)`. A field read before a call in the same sum: an inline function that returns it.

## Formats
- `*.lev`: s16 count, then so many s16 numbers of files in assets.bin.
- `assets.bin`: u32 count; u16 numbers, sorted, filled up to 4 bytes; then {u32 offset, u32 size} for each. A file: 8 bytes of head, the
  first u16 its packing (1 Huffman, 2 LZ, 4 run length, 0 none), at 4 its unpacked size with the head (0: as long as it is).
- Placements: s32 count, then records: s16 kind; s16 of the kind's own; s16 range (1: not for the spawner); s16 group (0 none); s32 x, y, z
  in whole units; then the kind's own values. func_0205D744 gives a record's length by its kind.
