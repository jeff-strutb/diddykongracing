# Handover: ov2B (lots ov2-06 to ov2-09, 020EA8E8 to 020F0BC4)

163 functions, all written and named; 155 exact (19,862 of 25,378 bytes). `equiv.py`: EXACT 155, EQUAL 7, THIN 1, none divergent.

## Files
- `src/ds/objects/screenFigure.cpp` (10, 9 exact): the figure on a menu that comes in, stands and plays one of six idles by chance.
- `src/ds/objects/showItem.cpp` (51, 47): wares of the shop and the car, hovercraft and plane of the menus, with driver, parts, flames.
- `src/ds/menus/netJoin.cpp` (23, all): JOIN GAME: the rooms that are heard, the players in one, the trade of friend codes and pictures.
- `netTrack.cpp` (10, 9), `netVehicle.cpp` (9, 8), `netCharacter.cpp` (13, all): the choices of a game with others.
- `trackVehicle.cpp` (8, all): the vehicle page of the track menu for one player (the rest of it is in `trackmenu.cpp`).
- `playersPanel.cpp` (29, 28): the panel with the players. `netScreenBase.cpp` (10, all): base of these screens.
- `include/ds/netscreens.h`: structures and messages of all of them.

## Not exact (behaviour equal)
- `trackScreenUpdate`, `vehicleScreenUpdate`: one pair of instructions at the start changes places (the zero is stored one later).
  `trackScreenUpdate` is the THIN one; its parts that were not reached are the same instructions as the ROM's.
- `screenFigureUpdate`: a load and a store change places. `showPlaneDrawWheels`: an address is formed two instructions late.
- `showHoverDrawFlame`, `showPlaneDrawFlame`: the zero for `part.frame` is made later and in r0, not r1.
- `playersPanelReadOwn`: the player's character is loaded at the end; the ROM loads it after the first of the three tunings.
- `showItemShowText`: the pointer to member is compared the other way round.

## Structures
- `NetScreen` (4908, 02100258) is `MpScreen` of frontscreen.h; where that has a scene at 44 stands the `PlayersPanel` (4C, 02100238).
  On it: `JoinScreen` (02100108), its `JoinRow` (021000F8), `TrackScreen` (4970, 02100128), `VehicleScreen` (4954, 02100160), `CharacterScreen` (49B0, 021001C0).
- `PanelRow` (58, 02100220), `RoomInfo` (C0), `ShowItem` (19C) with `ShowVehicle` (2A0) and three vehicles on it.

## Formats
- Messages: first byte kind, 40 loses nothing, 80 the host passes it on. 7 back {way}; D track {track, locked, chosen}; E character (bits 0-2
  player, 3-6 character, 7 driven by the game, 8 final); F vehicle {vehicle, chosen}; 16 friend code {code 12 bytes, player}; 20 room
  {options 4, 0, game}; 23 picture {bits 0-2 player, 3-7 part; 16 bytes}, 32 parts.
- 22, 14 bytes: player 3 bits, vehicle 3, then for car, hovercraft, plane: three factors of 13, body 4, f10 2, f0C 2; character 4.
- Pictures: flames 1108 to 110A, D62, DF4; plane wheels 501; idle animations 601 and from 85B; faces D_0208CB28 {picture, palette}.

## For others
- All of 020EBCE8 to 020ED388 and 020EF36C to 020EFB98 has the size setting (only `roomInfoCopy` fits speed), not just the marked functions.
- `x ? A : B` with two enum values gives `movs 0 / b / movs 1`, where the constants 0 and 1 are turned round.
- A compare whose left side the ROM loads first (`table[i] != sprite->cell`): read the right side through a `static inline`.
- `D_020D0D00`, `D_020D0DA0`, `D_020D0E40` are `sent[3][8]` of game.h.
