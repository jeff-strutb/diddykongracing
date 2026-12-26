# The data of the DS game

`python3 tools/ds/assets.py check` reads every file the way this page says and counts the ones that do not fit; `get NUMBER FILE`
writes one unpacked. What the check covers is marked **checked**, with the count. The rest is what the decompiled code reads, with the source to look in.
Offsets are hexadecimal, and count from the start of the unpacked data unless it says otherwise.

## The card

- `game/assets.bin`: u32 count (2247), u16 numbers, sorted, filled up to 4 bytes, then {u32 offset, u32 size} for each. **checked**
- A file in it: u16 packing in the low three bits (1 Huffman, 2 LZ, 4 run lengths, 0 none; bit 15 set in some), u16 type, u32 size
  unpacked with this head (0: as long as it is). Then the data, or a standard compression head and the packed data. **checked**
  Types: 9A track, 18 model, 0C texture set, 17 and 2E animation, 0 the rest. 2264 and 2265 are the icon and its palette, without a head.
- `game/*.lev` (146): s16 count and numbers of files to load, s16 count and numbers of sound effects. **checked** 197 files are in no list.
- `game/sound_data.sdat` is a standard sound archive with its names.

## Texture set (type 0C, and inside tracks and models): `include/ds/texture.h`

**checked**, 26 alone and all those in tracks and models.

- u16 textures, u16 palettes, then the textures and the palettes one behind the other, each at a multiple of 4.
- Texture, 14 bytes: u32 name, u32 name of its palette, u16 format (as the hardware has it, 0 none), u16 flags, u16, u16 size in 16 bytes, u16 width,
  u16 height; then the picture, unless flag 4000 says there is none. Flags 3 repeat, 4 a matrix of its own, 8 and 4000 belongs to one owner.
- Palette, 8 bytes: u32 name, u16 bytes, u16 flags; then its colours, RGB555.

## Track (type 9A): `include/ds/trackfile.h`

**checked**, 44 of 44.

- 00 blocks, 04 table of the blocks' offsets (which count from that table), 10 rows of bits: which blocks are seen from each, 14 words in a row,
  1C texture set, 20 tree of the blocks by place (s16 axis, s32 line with the high half first, s16 length of the first side; a leaf is minus
  the count, then numbers of blocks).
- Block: u16 batches at 4, u16 corners at 6; offsets in the block: C triangles, 14 corners (s16 x, y, z, 64 to a unit), 18 places on the
  texture (s16 s, t), 1C colours; Vec 24 origin, 30 move, 3C and 48 box and its size, 54 and 60 the same from the origin; 6C batches, 12
  bytes each: u16 first, u16 count, u32 flags, u32.
- Triangle, 14 bytes: s16 texture (>> 1; bit 0 turned round), s16 normal[3], then u32 corners, texture places and colours, each three
  numbers of 10 bits. The top two bits of the corners are the axis along which the normal is longest.

## Model (type 18)

**checked**, 363 of 374. Of the 11 others 4164 to 4167 are in no list of files and have a head that is 4 bytes shorter, an older form.

- u16 flags, joints, parts, nodes at 6, textures at 8, flip books at C; offsets at 1C parts, 20 texture set, 24 names of the textures,
  28 points, 2C flip books (name, offset of a set).
- Part, 10 bytes: u16 corners, u16 triangles, u32 offsets of both from the part's own record, u16 node, u16 flags.
- Corner: s16 x, y, z, with a u16 joint behind if the model has joints. Triangle, 1A bytes: s16 texture, u16 corner[3], u16
  colour[3], s16 place[3][2], 4096 the whole texture.

## Animation (types 17 and 2E): `src/ds/drawing/boneAnim.cpp`

**checked** (head only), 321 of 321.

- 00 flags (low three bits the way of packing, 8000 no sizes), C bones, 10 numbers of the bones above (s16, -1 none), 1C count of frames,
  20 bytes of a frame, 24 the frames, 28 bits of a frame. A frame is place, turn and size of every bone.
- 0: whole. 1: numbers of the widths at 2A, 2C and 2E. 2: numbers of entries (widths 2C, 30, 34) in tables of places, turns and sizes
  (38, 3C, 40, from the frames on; widths of a number 2A, 2E, 32); size 0 stands for one.

## Film (type 0): `src/ds/drawing/framemodel.cpp`

**checked**, 61: every piece unpacks to its exact length.

- s16 parts, frames a second, frames, bones, props, bone of the camera, frames in a piece, 0; then offsets of parts, props, pieces and
  numbers of the bones above.
- Piece: u32 size, then LZ, and in that run lengths; the next piece follows. Every other word has its bytes turned round. The order is
  bone, number (place, turn, size), frame; the first frame is whole and the later ones are what is added.

## Sprite (type 0): `include/ds/sprite.h`

**checked**, 595.

- u16 file of the palette, u8 animations, u8 256 colours, u16 tiles of the biggest frame, at 8 the offset of each animation.
- Animation: u8 frames, u16 tiles at 2, at 4 for each frame u16 place of the picture, of the objects, count of objects, bytes.
- Object, 8 bytes: s16 x, y from the one before it, u8 tiles, u8 shape.

## Things placed on a course (type 0): `src/ds/objects/spawner.cpp`, `include/ds/spline.h`

**checked**, 62 to the last byte; 5 more (97, 1295, 5055 to 5057) have links that point at no record.

- s32 count, then the records: s16 kind, s16 place of its links (from the first record, 0 none), s16 range (1: not made by the spawner), s16 group (0
  none), s32 x, y, z, 4096 to a unit as in the boxes of the track's blocks, then the kind's own values. `objectRecordSizes` has the length for each kind.
- Behind them the links: s16 count before, s16 count after, then the places of those records (from the first record).
- Kinds (hexadecimal): 37 point of a path (18: 1 the first, 2 the last), 6A point of the camera, 6D and 70 items linked to a path, 69 base
  or nest, 74 egg, 75 place of a coin, C1 start of an arena, C3 gate, 5B candle, 73 Taj, A5 token, 48 to 4A walls for the cannon.

## Texts (type 0): `src/ds/drawing/text.cpp`

**checked**, 5: files 030A to 030E, one for each language. u32 count, u32 numbers, sorted, u32 offsets, letters of 16 bits; 000A new line, 000C new page,
F001 to F00A pictures. A font (`gFonts`) has sorted codes, glyphs {picture, width}, and a letter for the missing ones.

## Backgrounds: `include/ds/background.h`

Characters (count, data), blocks (count, 4 by 4 u16 each), map (width, height, numbers of blocks). The table of backgrounds has 44 bytes for each: file of
the palette and four layers (used, files of the screen and of the tiles).

## A drawn track

First byte the count of pieces (at most 85), then in memory slope, x and y of the first cell; from byte 4 a direction of three bits for each
piece. The sum of the four bytes begins the random numbers for the scenery.

## Files on the save chip: `src/ds/saves/`

- 00 sum of the data's bytes, 02 sum of the next 14 bytes, 04 kind, 08 number, 0C "DRKF", 10 serial (-1 deleted, grows with every file),
  the data from 18. Each kind has its own stretch of places of one size. Sizes by kind 1 to 8: 220, 2EE0, 4FC, 4FC, 24, 800, 328, DC8.
- 1 icon, 2 voice (8 bit signed, 8000 a second, 2 seconds), 5 drawn track, 6 billboard, 7 a game (three at most), 8 what all games share: language,
  records, friends.

## Between the players

First byte the kind of the message; 40 loses nothing, 80 the host passes it on. 7 back, D track {track, locked, chosen}, E character (bits 0-2 player,
3-6 character, 7 driven by the game, 8 final), F vehicle, 16 friend code, 20 room, 23 a piece of a picture, 26 a drawn track in two parts of
14 and 10 bytes, 27 ten points of the pen.

More about single screens, tables and numbers of files stands under `## Formats` in `docs/ds/handover/`.
