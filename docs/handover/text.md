# text: lots transition, textbox, font

72 functions, 0x800C01D8 to 0x800C5F60, all written; none is missing or cut short.

| File | Functions | Exact |
|---|---|---|
| `src/drawing/transition.c` | 19 | 14 |
| `src/drawing/font.c` | 37 | 31 |
| `src/menus/textbox.c` | 16 | 11 |

Behaviour check on the 16 not exact: 15 EQUAL, 1 THIN, none DIVERGENT.

- THIN transitionFadeUpdate, 85%. Not run: from 0x800C0944, the compiler's own code for a float
  above 0x7FFFFFFF made unsigned; the alpha is held to 0..255 just before, so it cannot be reached.

What keeps the rest from exact

- Same length, registers or order: transitionBegin, fontDrawText, fontTextWidth, textWindowMoveText,
  subtitlesDraw, subtitlesNext, textboxShow, textboxDraw.
- Length: transitionFadeUpdate, transitionShapeBegin, transitionIrisBegin, transitionIrisUpdate,
  textWriteNumber (the ROM copies each quotient), textWindowDraw, textPutNumber, textboxCommand.

Structures: `include/font.h` has FontGlyph, Font (0x400 bytes), TextWindow (40 bytes) and the
prototypes. Transition (8 bytes) is in transition.c: type, r, g, b, u16 duration, u16 hold. Type:
0x80 uncovers the screen, 0x40 a fade that goes back, low bits the kind (0 fade, 1 sides, 2 ends,
3 iris, 4 ragged, 5 slanted, 6 colour to colour).

Facts for other areas
- WindowText (menu.h): `order` is also the number written for '~' in the text. The list is drawn from
  the highest order down, and of equal ones the last added first; the header's comment says the lowest.
- Callers of func_800C01D8 pass a Transition; the state at 0x800E31AC is 0 none, 1 runs, -1 over.
  Hold 0xFFFF stays until the next one.
- func_800C4440's flags: 1 right, 2 bottom, 4 middle across, 8 middle down.
- func_800C31EC takes a text's number; texts of the other languages come 85 apart in file 7's index.
  An entry with its top byte set is a subtitle file. A number out of range turns the page instead.
- func_80067F2C is called with two arguments. func_8009CFEC(3) has the menu call textboxDraw.
- OS_K0_TO_PHYSICAL of a fixed list adds at run time, the ROM does not (`lui 0xE`): LIST_ADDRESS in font.c.
- Bugs kept: textFillRect does not draw a rectangle that starts left of or above the screen;
  transitionColourUpdate's hold is unsigned and wraps; fontLetterTexture can return nothing.
- D_8012A78C is set to -1 by textboxInit and read by nothing.
