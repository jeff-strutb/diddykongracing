# Second pass, group P05: microphone, sound driver, display lists, frame models, textures, menus of the wish shop, track file and parts

322 functions in 12 sources: 316 byte exact (298 before). `equiv.py`: 316 EXACT, 6 EQUAL. No address name is left, no field that is read has an offset
for a name. Unread ones stay: trackfile.h `f0C` `f24`; wishshop.h `KeyRepeat.f0C`, `f10`, `CardFile`; `Model`, `AnimTimer` in framemodel.cpp.

## Still not exact, all EQUAL
- `keptListFree` (2): the ROM writes `next` before `gKeptFree`, ours after it. `soundRecordingGetGain` (7): registers of the last loop.
- `soundRecordingPack` (12), `soundRecordingUnpack` (16): registers only. No order of the declarations changed them.
- `wishShopUpdatePages` (13): the ROM reads `nextPage` before `page` and reaches the others from the address of `nextPage`.
- `trackDrawMakeList` (74): `want` and the shift share r4 in the ROM; one register is given out differently, and the texture place is worked out later.

## drawListsSendHead (itcm:01FFC924)
The C beside the assembly now reads the counts as the ROM does. `equiv.py` with `DS_NO_ASM` still says DIVERGENT, for one reason: the assembly never sets
the fifth argument of `MI_SendGXCommandAsync` (the callback's), the C gives NULL. The callback does not read it. With four arguments it was EQUAL.

## Facts for others
- The same body, written out in a function or called as an inline, gets its stack places in opposite order. `wishShopUpdateModels` and
  `wishShopBuildPage` therefore repeat the text of `updateModels` and `buildPage`: change both together.
- State constants must not be `const` if they are read again in a loop: a `const` one is taken out of the loop.
- An inline that writes through a pointer keeps `add r0, sp, x / str` only when the pointer is first copied to a local (`s32 *price = priceTo;`).
- A local spilled to the stack is stored earlier when it is `_Bool` than when it is `BOOL`.
- `r0` untouched to the end of a function that seems void: it returns its first argument. `hitMeshSetFresh` does.
- Loops over numbers: declare `at`, `count`, `i` first and set them below; `*at = x; at++;` differs from `*at++ = x;`.

## Suggested names
- config/ds/symbols.d/ov7.csv: the row `ov7:02108C80,wishShopStates` is out of date, the place is `wishStatePagesEnd` (pass2_P05.csv).
- `trackFileGetF08` -> `trackFileGetTextureFlags`: flags of a texture (used by surfaceHit.cpp).
- `trackFileGetF28` -> `trackFileGetPoint`: a loose point of the track (used by wishtrack.cpp).
- `trackDrawGetF2C` -> `trackDrawGetLowest`: the lowest place of the course (used by racerUpdate, frog, coin, trap).
- factory.cpp and drawbridge.cpp declare `hitMeshSetFresh` as void; hub.h has it right.

## Corrections of older handovers
- main01.md: `trackTriangleSetNormal`, `waterPatchFindTop`, `waterPatchGetHeight` are exact now. Track file: 08 texture flags, 28 loose points, 2C lowest place.
- main02.md: `hitMeshSetFresh` is exact. main03.md: `texturesSend`, `textureAdd`, `paletteAdd` are exact. itcm1.md: `drawListsSendTail` is exact.
