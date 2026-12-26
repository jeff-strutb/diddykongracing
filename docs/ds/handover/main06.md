# main06: 02025D84 to 0202E964 (lots main-22, main-23, main-25, main-26)

317 functions, 305 exact, 10 EQUAL in `equiv.py`, 2 still reported DIVERGENT (below), none THIN:
- `objects/`: `snowball` 17, `spaceship` 13, `treefall` 25, `bubble` 16, `windmill` 6, `coin` 25, `trap` 16, `missile` 39, `flatprop` 7,
  `mine` 9, `shotinit` 6
- `racing/`: `startplay` 38 (stylus or microphone before the start), `carsetup` 14, `speeddrag` 1, `hovercraftsetup` 16, `hovercraftdrive` 32
- `effects/`: `streaks` 17, `marktrail` 7, `bubblepop` 4, `ribbon` 4; `audio/soundplace` 4; `menus/itemname` 1

## Reported DIVERGENT
- `bubbleTake`: the message it sends has two spare bits and two bytes of filling that neither the ROM nor we set; the checker sees them.
- `bubbleMessage`: returns nothing; what is left in r0 differs.
- In both, the code after the compare of the state is the ROM's, instruction for instruction, with the same places on the stack.
  That is read from the listing; the checker itself does not pass them.

## Not exact, EQUAL
- `spaceshipCall`, and the two above: the ROM reads a state as "start of the table + offset", as for tables defined in the same file.
- `bubbleStepHold` 54 halfwords: a pointer to the racer's place is kept. `flatPropStart` 179: other registers for the file and textures.
- `groundFind` 9, `startPlayFindLevel` 9, `soundPlaceUpdate` 8, `markTrailDraw` 4: registers or stack places only.
- `streaksDrawAll` 33: we get -(a + b) for the ROM's -a - b. `hovercraftUpdateTrail` 443: two loads of a zero missing, all behind it moves.
- `hovercraftHop` 106: the ROM works out "stands" before it looks at the hop time.

## Structures
- `worldobject.h`: WorldObject, VisibleObject 78, Emitter, ObjectPath, `objectRandom`. Not together with `courseobject.h` or `pickup.h`:
  they declare the same functions in other ways. `marktrail.h`: MarkPoint 14, MarkTrail 1A0. `startplay.h`: StartPlay and its three kinds.
- `hovercraftview.h`: Hovercraft 904, a Racer (`racerbase.h`) with its own part from 8B0; vtables 02097174 and 020971A0.
- ShotBody 144 (`shotinit.cpp`), vtables 02097398 and 020973C4; FlatProp vtables 02097280 and 020972AC.

## For others
- `racing/startboost.cpp` was written by two of us; the one there now is main11's. Mine is `startplay.cpp`, its names `startPlay...`.
- `hovercraft.cpp` (02030560 on) is another vehicle than `hovercraftdrive.cpp`; one of the two `hover` names may want changing.
- `shot.cpp` calls 0202E818, 0202E90C, 0202E938, 0202E964: now `shotInit`, `shotDestroyBase`, `shotStartSound`, `shotStopSound`.
- `Racer` in `racerbase.h`: 5CC is `Vec wheelPos[4]`, 5FC is `Vec16 wheelNormal[4]`; as real arrays they give the ROM's loops.
- A hovercraft that is boosted neither drives nor brakes by its own engine. Its top speed is set twice, the second time without the track's share.

## Formats
- Flat pictures by object kind: 2F 895, 30 897, 31 896, 32 898, 33 89F, 34 8A0, 5B 475 with frames B38 (torch), 53 870 with frames 997 (jet),
  8B 47A, 8E 387, BA 44D. The jet's size is the word at 14 of its setup.
- Hovercraft: model 56F, texture DCD, fan D62; parts 5, 6, 7 have the fans 1108, 1109, 110A. Table 02097CD4: five kinds of ground, 18 each.
