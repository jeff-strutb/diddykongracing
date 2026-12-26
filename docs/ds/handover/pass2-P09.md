# Second pass, group P09: sounds, object lists, sprites, texts, results, the hub

347 functions in 13 sources: 334 byte exact (323 before), the other 13 EQUAL in `equiv.py`. No address name is left in them.
`objCopyMoved` is the ROM's own assembly and has C beside it, EQUAL too. The four `textSpriteFlow...` in asm are 28-byte thunks.

## Not exact, and what differs (halfwords)
- Registers or stack places only: `soundPauseGroup` 8 (r4, r5 changed over), `resultsStart` 14 (r5, r6), `textFromNumber64` 10 (slots of count and
  digit), `spriteDraw` 17 (slot of the outside condition), `spritePutSmall` 26 (slot of d), `spritePutTurned` 20 (tiles and shift).
- Order: `soundEmitterHear` 6 (two zeros), `objListsInit` 4 (when an address is loaded), `spritePutPlain` 30, `spritePartSet` 47 (after the arc tangent of lean).
- What is kept on the stack: `gameTextInitInsert` 54 (letters), `spriteFileMake` 53 (tiles in r7, obj on the stack), `textSpritePutCell` 139.
- Compiler sp1 and sp1p2 give the same 13 (tried when 17 were left); it is not the version.

## Facts for others
- The ROM's stack is some bytes larger and nothing uses them: a local array is dropped, unless its address goes into a pointer that is tested.
  `Mtx44 room[2]; Mtx44 *first = room; if (first) ...` keeps the room and makes no code (`spriteBaseSet`; `racerPutBack` of main09 looks alike).
- A letter read again at the top of a loop: the head of the loop reads it through an inline, the body reads `*text` (`textCountBreaks`, `textAfterBreak`).
- The order of two declarations decided part of the registers in `resultsStart` (23 to 14); `a = b = -1;` in place of two lines changed nothing.
- Values saved and put back later: s32 locals, not s16 (`spriteDrawAt`, `spriteDrawSizedAt`).
- `row = 0;` before the values worked out ahead of a loop, and `for (; row ...)`, places its zero first (`pictureMenuInit`).
- `(y & 7) * 8` as an s32 of its own before the u16 sum: `tilePixel`. `randomBelow` is right for a limit in a variable too: `soundPlaceUpdate`.
- Constants put in one by one (4, then 0x10000) come from an inline with a local: `id = 4 | x; id |= 1 << 16; return id;` (`soundPlayAtFull`).
- Fields called `unread` are only written in src/ds. For Sprite +1E and TextFlow +57 all code was searched for the offset: by its name every reader found belongs to
  another object, but `ov5:0211F370` and `ov5:0211F610` read a +57 and are not known yet. The other `unread` fields were only searched for in src/ds.

## Wrong in files that are not mine
- objlists.h, line 32, declares `D_027E00A4, D_027E00B0`; `shared.csv` calls them `objTileShiftMain, objTileShiftSub`. My two sources declare
  those themselves; when the header is mended their own lines can go.
- `Results` of results.h and `ResultsScreen` of resultsscreen.h are the same object. The names agree now; one of them could go.

## Names for headers that are not mine
- frontscreen.h: `fA0` and `padA1` of the wireless screen (A0, A1): only ever put to 1 in src/ds, no reader found. `connectionLost`, `connecting` fit where they are set.
- game.h: `GameProgress`, `f10E`, `vehicle`, for each adventure; `progressGetF10E` and `progressSetF10E` then `progressGetVehicle`, `progressSetVehicle`: the hub puts it into `gVehicle`.
- hub.h: `HubStart`, `f18` `heading`, `f1C` `isComputer`, `f28` `buttons`, `f2C` `control`: `RacerSetup` of racercore.h, the same record, calls them so.
- hub.h: `HubPlayer`, `f50`, `drawFully`, and `fD4`, `stop`: `+50` and `+D4` of the racer in race.h. racerbase.h calls `+D4` `updateSound`, arena.h `raceOver`: one of them is wrong.
- hub.h: `HubLevel`, `f0E`, `sky`: touchrace.h calls it so, and both give it to `trackInit`.
- hub.h: `Hub`, `f028`, `backdrop`: it goes to `bgSetInit`, `bgSetClear` and `bgSetDestroy`.
- hub.h: `HubPlace`, `f14`, `value`, and `f18`, `size`: for a start f14 is its number, for a door its row; f18 is the size of an area. No one name fits all kinds.
