# ov2D: ov2-14 to ov2-17 (153 functions, 30,036 bytes)

All 153 written; 151 exact, the other 2 EQUAL in `equiv.py`. No difference in behaviour is known.

## Files (src/ds/menus)

- `wfcConnect.cpp` 10 of 10: main page of the WFC menu, connecting, disconnecting, the menu while online.
- `wfcMatch.cpp` 9 of 10: options of a game with strangers or friends, looking for players.
- `wfcFriendCode.cpp` 18 of 18: own code, typing a code, names. `wfcRoster.cpp` 11 of 11: list of friends, erasing one.
- `wfcPageEnds.cpp` 41 of 41: the small ends of all these pages. `cornerCursor.cpp` 6 of 6.
- `frontMenu.cpp` 30 of 31: `FrontPages`, the icons in a ring. `characterSelect.cpp` 19 of 19.
- `menuOverlayStart.cpp` 7 of 7: static constructors of the overlay.
- Headers `wfcscreens.h`, `frontpages.h`; second names for the link in `config/ds/symbols.d/ov2D.csv`.

## Not exact

- `iconRingPos`: the ROM keeps the radius in a register and the angle on the stack; ours the other way round.
- `strangerOptionsUpdate`: "not left" is worked out twice in ours, and 1 and -1 are made in the other order.

## For the integrator

- `FrontPages` (`frontpages.h`) and `FrontMenu` (`frontmenu.h`, another writer) are the same object: merge them.
- SIZE begins at 020F7820 (`wfcMainMenuUpdate`), not at 020F7B7C.
- Four files need `#pragma always_inline on`: under SIZE an inline called from an inline is otherwise a real call.

## Structures

- `FrontPages` 106C (table 02100CD0), `MenuCharacter` 200 (02100D4C, second 02100D78, listener 02100D3C), `CornerCursor` 14.
- Pages of the WFC menu: tables 02100738 to 02100C0C, base `WfcPage` 021009D8. Their statics are one block from 02100FE4.

## Formats

- `FrontSheet` 020FEBDC, 10 of 5C bytes: count u8, first icon s8, back s32, next s32[5] (-1 leaves), titles s16[5], icons
  s32[5], badges s32[5] (1 one card, 2 several), help s16[5]. Icon n is picture 11A5 + n, colours 11A6.
- `D_ov2_02100CB0[count]`: angles of the ring. 02100C28: 14 pointers to members, the functions of the pages.
- Character grid 02100D8C, 13 of 1C bytes: character, kind of object, x, y, z, left, top, width, height.
- Unlock bits, progress +508: 1 coins, 2 mirror, 4 tokens, 8 to 40 arenas, 80 to 400 characters 9 to 12, 800 and 1000 wish.
- Picture of a friend: file id FFE0 + friend, 220 bytes.
