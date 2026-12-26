# main11: 02049E88 to 02050C28 (lots main-43 to main-46)

192 functions, 187 exact, 5 not:
- `menus/itemgrid.cpp` 21 (1 not exact), `menus/cornerbutton.cpp` 8, `menus/savedviewer.cpp` 34, `racing/startboost.cpp` 6
- `menus/iconpainter.cpp` 18, `menus/scribblepad.cpp` 8, `menus/statuspanel.cpp` 3, `menus/keyboard.cpp` 19, `menus/cornersign.cpp` 8
- `racing/nametags.cpp` 21, `objects/missileword.cpp` 1, `menus/pausemenu.cpp` 30 (2), `menus/lever.cpp` 5
- `menus/voicerecorderopen.cpp` 10 (2): the first part of `voicerecorder.cpp`

## Not exact

- `itemGridIsSelectedMarked`: the ROM reads the chosen number again in each pass, ours keeps it. EQUAL.
- `pauseMenuUpdate`, `pauseMenuOpen`, `voiceRecorderIsDeleting`: compares of states read "start of this file's tables + offset",
  which the compiler does only for tables defined in the file. EQUAL.
- `voiceRecorderUpdate`: the same cause. `equiv.py` says DIVERGENT for what is left in r0 at the end: it counts that for any function
  reached by pointer. This one gives no result; run in scratch without that test it was EQUAL, all code reached.

## Structures

- `itemgrid.h` ItemGrid (vt 02099ACC), GridCell 14, GridTab C. `savedviewer.cpp` SavedViewer 118. `paintpad.h` PaintCanvas 48.
- `keyboard.h` Keyboard (vt 02099C7C). `statuspanel.h` StatusPanel 8C. `pausemenu.cpp` PauseMenu 11C (vt 02099FBC).
- `nametags.cpp` NameTag 38, eight at 020D25F0; the scene item that draws their lines is at 020D25C8 (table 02099E90).
- Lever 64 (vt 02099FE8), StartBoost 24, CornerButton (vt 02099B04), CornerSign (vt 02099E64), IconPainter (vt 02099B78).

## Facts for others

- The size setting is by file: `cornerbutton.cpp` (0204AADC to 0204AC7C) is speed though the listing says SIZE, and
  `iconpainter.cpp` is size to its end at 0204D7EC, past the listed 0204D398. Each is exact only that way.
- A compare of states that copies the state to the stack first: `STATE != getState(self)`, a `static inline` that returns it by value.
- Tables declared `extern` without `const` keep a load behind a store to the stack (`iconPainterSetUp`, `nameTagSetPlace`).
- `menuparts.h` and `menupage.h` both define Sprite: only one of them in a file.
- `makePicture` of ItemGrid is called with three arguments; its type in `itemgrid.h` and `itemgridopen.cpp` still has a fourth.
- The game's own mistakes, kept: `savedViewerSetChosen` stores a new icon as the billboard too; `pauseMenuInit` clears 10 bytes
  where two lists of 10 pointers stand.
- `func_0204F0D4` sets one word of a missile to 0; what the word is for is not known.

## Formats

- `savedKinds` 0208D098, 6 of 12 bytes: s32 kind of file, s16 title, u8 can be chosen, u8 can send all, u8 can send.
- `keyboardLetters` 02099C9C, 36 of 12: u16 letter, s32 x, s32 y; `keyboardButtons` 02099C50, 3 of 12: s32 text, s32 x, s32 y.
- `iconPainter...Places`: s32 x, s32 y; 3 sizes, 5 tools, 15 colours. `nameTagPlaces` 02099EA8: 7 of s32 x, s32 y from the racer.
