# Second pass, group P07: bones, scenes, water, item grid, keyboard, text box, cutscenes, net screens, results, track editor

425 functions in 20 sources: 418 byte exact (407 before), 7 drafts. equiv.py: EXACT 418, EQUAL 6, THIN 1. No known difference in behaviour.

## Still not exact
- `boneFileGetFrame`: two registers change places, a `* 3` comes one place early, the loop counter takes its register before the pointers.
- `bonePlayerGetMatrices`, `editorDrawInk`: registers only (the ROM has `self` in r4 in the second).
- `cutscenePlay`: r6 and r7 change places between `button` and `clip`.
- `resultsBuild`: r6 and r7 change places between the title and the jingle, nothing else. THIN (79% ran), the rest seen in the listing.
- `itemGridIsSelectedMarked`: the ROM reads `selected` again on each pass. With `opt_common_subs off` 16 halfwords are left, not used.
- `resultsSort`: the ROM keeps the -1 on the stack and the compared score in r12.

## Facts for others
- A flag of a function's own as `bool x = false;` in place of `BOOL x = FALSE;` puts the store of the zero where the ROM has it. This made
  five functions exact. Try it on `trackScreenUpdate` and wherever a zero is stored one instruction later. One that takes the result
  of a BOOL function stays BOOL, else the compiler turns it into 0 or 1 first.
- States compared with a constant: define the constant in the source and write the plain `self->step != stepX`. In .data they lie in
  reverse of the definitions, the last one stays last; const ones go to .rodata in the order of `tables.py`.
- A global read through a cast to another type counts as touching everything. Declared with its true type its load moves up.
- The type of an argument matters for the order: `u16 colour` made `pictureDrawSquare` exact.
- `wavesStepGrid`: the C beside the assembly now tests at the end of both loops and counts in bytes, as the ROM does (EQUAL, all code ran).
- `tallSceneDraw` stores the height of the eye in the x of its view and never sets the y: so in the ROM.
- Two views, `SceneView` of scene.h and of cutscene.h, are the same object; the second is only what cutscenes use.
- `D_ov2_020FFB54` to `D_ov2_020FFBA4` in resultsscreen.h are used by resultsrows.cpp only, so they kept their names here. By their places:
  54 quit cup, 64 and 6C after the connection is closed, 74 the next board slides in, 84 and 9C quit (all fadeOut but 74, slideIn);
  7C and 8C `resultsDisconnect`; A4 back to control.

## Corrections to older handovers
- ov2C: "the constants must lie in our own object, which lots.py cannot place" no longer holds; trackeditor.cpp defines them all.
  editorsteps.cpp and editortrack.cpp still use `StepBlock` and `STEP_IS` and could compare plainly too.
- `+50` of the results' model is `showVehicleSetDriver`, 0 for the player at this machine.

## Suggested names for shared headers (header, struct, field, name, reason)
- game.h, `Tuning`, `f08`, `body`, `VehicleParts` of showItem.cpp: which of the 14 parts of the model
- game.h, `Tuning`, `f0C`, `colourSet`, the same; race.h `RacerTuning` is this struct too
- game.h, `Tuning`, `f10`, `engine`, the same
- menupage.h, `MenuPlate`, `fD4`, `unusedD4`, `menuPlateInit` sets it to 0; no other use found
