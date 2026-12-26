# ov2C: ov2-10 to ov2-13 (177 functions, 27,588 bytes)

All 177 written; 167 exact, the other 10 EQUAL in `equiv.py`. Nothing is left open in behaviour.

## Files (src/ds/menus)

- `mpscreen.cpp` 11 of 13: `MpScreen`, both screens of the menus for several players: text box, wait sign, countdown.
- `menulist.cpp` 27 of 27: `MenuList`, `ArrowPair`, `TextButton`. `mpmenu.cpp` 10 of 10: `MpMenu`. `raceoptions.cpp` 9 of 9.
- `wfcscreen.cpp` 21 of 21: `WfcScreen`, which runs one `WfcPage` at a time. `wfcpages.cpp` 21 of 21: its simple pages.
- `trackeditor.cpp` 26 of 31, `editorsteps.cpp` 18 of 18, `editortrack.cpp` 24 of 27: `TrackEditor`, drawing a track.
- Headers `frontscreen.h`, `trackeditor.h`; names of the data in `config/ds/symbols.d/ov2C.csv`.

## Not exact

- `mpScreenShowText`, `editorShowButtons`: one or two instructions at the start stand in another order.
- `mpScreenShowRows`, `editorDrawInk`: registers only (`self`, the rows; `ink` and `drawn`).
- `editorPulseSigns`, `editorPressClear`, `editorCanLoad`: the ROM copies the zero of each "and" from the outermost one
  on the stack. The compiler does so for `self->step != &TrackEditor::stepX`; written out, it uses one register.
- `editorUpdateLesson`, `editorFollowDots`: the same comparison reads the step's function a second time in the ROM.
- `trackMakeThumbnail`: the piece is loaded before the stack argument, not after.

The real comparison gives the ROM's code, but then the constants must lie in our own object, which `lots.py` cannot place.
Once the data is part of the source, `STEP_IS` and `STEP_IS_NOT` can become plain `==` and `!=`.

## Structures

- `Frontend`: base of the menus. `MpScreen` 4908, `WfcScreen` 4970 (table 02100298), `MpMenu` 4AC, `TrackEditor` 1484
  (table 021006D4). `Method`: function and adjustment, two words; the steps of the editor are such pointers to members.
- Pages of the WFC menu: `WfcMessage` 02100918, `WfcQuestion` 021007B8, `WfcError` 02100C0C.

## Facts

- `func_02040210` (progressGetLastWorld) takes the kind of game as second argument.
- The first word of 02100470 is no step but the number of the arena, -1 at first, counted 0 to 3 in battles for one.
- `src/ds/menus` also has the pages with a connection (`wfcscreens.h`, area ov2D); it declares its own `WfcPage`.

## Formats
- Packed track, 24 bytes (`PackedTrack`, `editorDefaultTrack` 020FEABC, the save of kind 5): count of steps, size, start x and y,
  then three bits a step, direction 0 to 5. It goes to the others in two messages of kind 26, 14 and 10 bytes.
- Message 27: ten points of the pen, x and y; y FC to FF is an order. `raceOptionRows` 02100318: text, x, y, x of value, arrows.
