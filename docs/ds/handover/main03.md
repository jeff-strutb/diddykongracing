# main03: lots main-10 to main-13

Files under `src/ds/`: `tracks/hitMesh`; `drawing/` model, sprite, objlists, textsprite, text, texture, vram, drawOrder; `system/` touch,
listener, pad. Headers: `model.h`, `sprite.h`, `objlists.h`, `text.h`, `textsprite.h`, `texture.h`, `vram.h`, `listener.h`.

394 functions, all written: 372 exact, the other 22 EQUAL in `equiv.py`. No known difference in behaviour. Not exact:

- `modelDrawJoints`, `spriteDraw`, `spritePutSmall`, `textFromNumber64`: the same code with values in other stack places.
- `modelMeasureJoints`, `modelMeasurePlain`, `texturesSend`, `textureAdd`, `paletteAdd`, `spritePutPlain`, `spritePutTurned`,
  `gameTextWrap`: registers.
- `spriteDrawAt`, `spriteDrawSizedAt`, `objListsInit`, `touchLineIsHit`: the order of two or three lines.
- `textSpritePutCell`, `spriteFileMake`: which arguments stay in registers. `gameTextInitInsert`: the same kind.
- `textCountBreaks`, `textAfterBreak`: the ROM reads the letter again after the test of the loop, which ours keeps.
- `gameTextCut`: our code has all of the ROM's. The listing ends the function 4 bytes too early, at the end no path reaches, and
  called those bytes 02015A0C; they belong to `gameTextCut` and the function map now says so.

## Facts others need

- A sprite's hardware objects are written into one of two lists and copied in the next blank; `self->objs` keeps where they went, so an
  unchanged sprite only moves the old ones (`objRepeat`). Flag 0x4000 has them made anew.
- Textures and palettes are found by a 64-bit key: the name, and the owner's address above it for those of one owner. They are counted.
- `listener.h`: whoever takes key and touch events; `touch.h` does not exist, the readings are in `touch.cpp`.
- Mistakes of the game, kept: `touchLineIsHit` takes the right end's x for its y in its second test, `textureTake` and `paletteTake` never
  notice full memory (a u16 against -1), a texture matrix is always given out as the first, `modelFileFlip` gives the first name for
  every index, the count of a sprite file's biggest frame uses the frames of one animation for all, `gameTextInitInsert`
  looks for XXXXX at the place written to.

## Formats

- Model file: 0 flags, 2 joints, 4 parts, 6 nodes, 8 textures, C flip books, then offsets at 1C parts, 20 texture set, 24 names of
  textures, 28 points, 2C flip books (name, offset of a set). A part is 0x10: vertices, faces, their offsets, node, flags. A
  vertex is three s16, with a fourth for the joint if there are joints; a face 0x1A: texture, 3 vertices, 3 colours, 3 pairs s and t.
- Texture set: u16 textures, u16 palettes; then each texture, 0x14 bytes (name, palette's name, format, flags, C, size in 16 bytes,
  width, height) and its picture; then each palette, 8 bytes (name, bytes, flags) and its colours. Each starts at a multiple of 4.
- Sprite file: u16 file of the palette, animations, 256 colours or not, tiles of the biggest frame, at 8 the offsets of the animations.
  An animation: frames, at 4 for each frame 8 bytes (picture, objects, number of objects, bytes). An object: 8 bytes (x, y, tiles, shape).
- Text files 030A to 030F, one for each language, by `gameLanguage`. Letters are 16 bits: 000A new line, 000C new page, F001 to F00A pictures.
- A font (`gFonts`): sorted codes, glyphs (picture, width), count, file of the pictures, file of the palette, letter for the missing ones.
