# saves: rumble, the saved game, ghosts, controller paks, textures

Files (93 functions, 59 exact; the other 34: equiv 28 EQUAL, 6 THIN, none DIVERGENT):
- `src/saves/rumble.c` 9, 5 exact; `savefile.c` 21, 12; `ghostfile.c` 8, 4; `controllerpak.c` 18, 14
- `src/drawing/textures.c` 29, 19; `texturecommands.c` 2, 1; `textureanimation.c` 6, 4
- `include/save.h`: EEPROM layout, results, `OSPfs`, `OSPfsState`, ghost file, `Rumble`

THIN, reread by hand against the listing, no difference found: rumbleTick, gameUnpack, pakFreeExtension,
pakSaveGhost, pakInit, pakListFiles.

## Not exact, and why
- ghostFileBytes, pakNewGhostFile, pakSaveGhost: the original keeps 4352 in a variable and multiplies at run
  time; ours is folded. The form that stops the folding was not found.
- Schedule only (2 to 4 words): gameUnpack, pakOpen, textureMemory, textureIsInSprite, spriteInfo,
  spriteFrameInfo, timesLoad, timesSave, drawColoured.
- Registers only: ghostChecksum, pakFromText, pakFreeExtension, pakListFiles.
- Frame 8 bytes off: gamePack. rumbleTick has that too, and in ours four paths load gRumbleReset again.
- timesPack: the original jumps around a jump at `if (count >= 48) break;`.
- gameLoad, gameSave, gameErase: when `blocks` and `start` are set. rumbleSet: order of the last stores.
- textureMakeCommands, textureSetTwoLayers, spriteBuildFrame, spriteLoad, textureLoad: registers and frame.

## Facts
- List of loaded things: two words each, reached as `list[slot << 1]`. That form gives the original's code, a
  struct does not (textures, sprites, rumble kinds).
- Loaded `Sprite`: game.h has two names wrong. Offset 0 (`baseTexture`) is the number of FRAMES, offset 2
  (`frames`) the number of TEXTURES. `spr_6` is the first texture's flags & 0x3B. Not renamed: shared.
- In the ROM a sprite is `SpriteHeader` (textures.c): base texture, frames, middle, first texture per frame.
- GameState records: B/A (0x24/0x18) are the lap times and names, D/C (0x3C/0x30) those of the whole race.
- Texture flag 0x8000000 turns fog OFF, 0x400: the file has its lines turned already, 0x40/0x80 clamp S/T.
- Texture ids with 0x8000 come from file 2, others from file 4; sprites file 12, palettes file 14.
- A texture's palette is an offset into gPalettes, 640 bytes for all; textureLoad answers 0 when it is full.
- Ghost: header of 8 bytes, 12 bytes for each node (as in racerghost.c); 4352 bytes of room for each of six.
- Rumble: strength counts squared by a tenth; over 490 always on, under 3.6 off, else on when duty passes 256.

## Bugs of the original, kept
- textureLoad: a wrong number is only remembered as 0, its own place in the table is still read.
- textureMemory: looks whether the PREVIOUS texture was packed before it reads this one's header.
- pakDeleteGhost: frees an address never set when the file's first word is wrong.
- lightCycleUpdate: adds a part of the next brightness, not of the difference.
