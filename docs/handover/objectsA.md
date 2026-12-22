# objectsA: 0x8000B020 to 0x80014B50, lots objects01 to objects05

All 94 functions are written: 61 byte exact (`@implements`), 33 `@draft`. Nothing is left unwritten.
Behaviour check of the 33: EQUAL 30, THIN 2, DIVERGENT 1; no real difference known.

Files in `src/objects/`, exact of all: boosteffects 3/6, objectsetup 7/11, racerspawn 14/16,
mapentries 5/10, objectspawn 7/11, objectfree 3/5, objecttick 8/12, objectdraw 12/18,
objectbatches 2/5. Shared by them: `include/objectparts.h`.

## The lines of the behaviour check that stay

- racersSpawn (8000CC7C), DIVERGENT: in that run gRacerCount is 17, but the arrays of starting places
  have room for 8, so both builds read other stack words behind them. 89% ran before it; the parts
  not reached were read against the listing.
- objectSpawn (8000EA54), THIN, 86%, and mapRemoveEntry (8000E5EC), THIN, 88%: the parts not reached
  were read against the listing and are the same.

## Not exact

Mostly registers and stack places. racersSpawn (1293 words) has a frame 8 bytes too big.

## Structures
- An object is one piece of memory: Object, its models' pointers, the kind's data, shading (48 bytes,
  8 for a sprite), shadow 16, water effect 20, interaction 40, collision 268, attached parts 0x2C,
  emitters 32 each, lights' pointers. It is built in gObjectScratch and then moved.
- An entry in the list of objects may be a particle: flag 0x8000 in trans.flags. Test it first.
- Object header: hdr_24 points to light entries of 24 bytes; particleEntries are pairs of words.
- A model's textures are records of 8 bytes (ModelTexture). BoostEffect (0x80) is asset 20.
- Racer 0x10 to 0x20 and 0x178 are sounds stopped with func_8000488C, 0x24 and 0x17C with func_800096F8.

## Shared header changed
`game.h`: hdr_0 s32; hdr_3A to 3D u8; hdr_5B to 5F u8; hdr_72, 73 u8; hdr_74, 75 s8, hdr_76 s8[2];
  AttachPoints is 10 objects and then `s8 *partIndices`.

## Bugs of the game, kept
- objectMapLoad does not free the table of offsets for an empty map.
- mapOfObject takes byte sizes as entries of 8. mapRemoveEntry may leave its map number unset.
- objectMove checks only the far side in x against the new place, the others against the old one.
- objectSpawn: kind 100 reuses the variable with the sort of model.
- objectDrawBatches writes the magnet's list at the global pointer, which is then written over.
