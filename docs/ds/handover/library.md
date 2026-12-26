# library

Files: `include/ds/nitro.h` (prototypes, structures, registers, inline forms), `config/ds/symbols.d/library.csv` (589 names).
No source: the library itself is not written. All 366 library functions the game calls have a name, and all but the
compiler's operators a prototype.

## Names

- A public name means the code showed it: what it does, its arguments, its neighbours. A name with `lib` in front only
  describes: `libLowestBitIndex` in main; `libDwcGetLoginResultWord`, `libDwcStartReporting`, `libDwcCancelMatching`,
  `libDwcCanCancelMatching`, `libDwcClearConnectBlock`, `libDwcGetMatchState` in overlay 5.
- Less sure of the exact spelling than of the job: `DWC_CloseAllConnectionsHard`, `DWC_GetFriendStatusDataSC`, `DWC_StartUtility`.
- The listings show calls into overlay 5 as bare addresses (`bl 0x0212D1BC`). The 49 the game uses have rows and prototypes.

## Facts others need

- The game's own `operator new` is `func_0201FDFC(size)`, its delete `func_0201FE2C`: game code, not the library's.
- Arithmetic is never called by name: write the operator. `_s32_div_f` is `/` and `%`, `_ll_mul` a signed 64-bit product,
  `_fmul`, `_fadd`, `_fflt` and so on are `float`. Unsigned 64-bit products ask for `_ull_mul`, which the ROM has no name for:
  cast both sides to `s64`.
- `FX_MUL` (ds.h) is the inline product, `FX_MulFunc` the call. Both occur in the game; look at the listing.
- `__register_global_object(object, dtor, link)` follows the constructor of a global with a destructor; `link` is 0xC bytes in
  the bss. `__cxa_vec_new(count, size, 8, ctor, dtor)` is `new T[count]`, `__cxa_vec_delete` its `delete[]`.
- Loads take the byte offset second and the size third: `GX_LoadBGPltt(src, offset, size)`. `MIi_Cpu...` copies are
  (src, dst, size), clears (data, dst, size); `MI_CpuFill8` alone is (dst, data, size).
- `FS_OpenFileFast` takes its `FSFileID` by value: r1 and r2.
- `FX_Mul32x64c` and the other 64-bit arguments take the next registers, with no gap for an even one.
- `D_0208DE00` is `FX_SinCosTable_`: index `(angle >> 4) * 2` sine, one further cosine, 65536 to a turn.
- Seen inline: `PAD_Read`, `PAD_DetectFold`, `OS_EnableIrq`, `OS_DisableIrq` (with their unused read), `GX_SetVisiblePlane`,
  `G3X_...` settings, `MATH_Rand32`, `MATH_Rand16`. If one gives other code than the ROM, write the register access out.
- `CARDi_RequestStreamCommand` is called with 6, 1, 0 to read, and with 7, 10, 2 to write and check: macros are there.

## Structures

`FSFile` 48, `FSOverlayInfo` 2C, `OSThread` C0, `OSMutex` 18, `OSOwnerInfo` 50, `GXDLInfo` 14, `NNSSndArc` 90, `MICAutoParam` 1C,
`VIBPulseState` 3C, `WMParentParam` 40, `WMScanParam` 10, `WMBssDesc` C0, `MBUserInfo` 16, `DWCFriendData` C, `DWCUserData` 40.
Fields named by offset (`f1A`) have no known use. `WMPortRecvCallback` is laid out only as far as the game reads.
