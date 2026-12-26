/* texture.h: textures and palettes in video memory, shared by name and counted, and the pictures of a flip book. */
#ifndef DS_TEXTURE_H
#define DS_TEXTURE_H
#include "ds.h"
#include "nitro.h"

/* A palette in a file: 8 bytes, then the colours. */
typedef struct PaletteData {
    u32 name;                       /* 0 */
    u16 size;                       /* 4: bytes of colours */
    u16 flags;                      /* 6: 3 a palette of its owner alone */
} PaletteData;

/* A texture in a file: 0x14 bytes, then the picture unless TEXTURE_NO_PICTURE. */
typedef struct TextureData {
    u32 name;                       /* 0 */
    u32 palette;                    /* 4: its name; 0 none. In a flip book's set it becomes the address of the PaletteData */
    u16 format;                     /* 8 */
    u16 flags;                      /* A */
    u8 padC[0x2];
    u16 size;                       /* E: of the picture, in 16 bytes */
    u16 width, height;              /* 10, 12: 8 to 1024 */
} TextureData;
#define TEXTURE_REPEAT 0x3
#define TEXTURE_OWN_MATRIX 0x4
#define TEXTURE_OWN 0x4008          /* belongs to one owner: his address is part of its key */
#define TEXTURE_NO_PICTURE 0x4000
#define TEXTURE_LINKED 0x8000       /* palette is an address by now */

/* Textures and palettes as they lie in a file, one behind the other, each at a multiple of 4. */
typedef struct TextureSet { u16 textures, palettes; } TextureSet;
#define ALIGN4(x) (((x) + 3) & ~3)
#define TEXTURE_FIRST(set) ((TextureData *) ((set) + 1))
#define TEXTURE_BYTES(t) (((t)->size << 4) + sizeof(TextureData))

typedef struct Palette {
    struct Palette *next;           /* 0: in its bucket */
    u64 key;                        /* 4 */
    PaletteData *data;              /* C: 0 free */
    u16 place;                      /* 10: in video memory, in 16 bytes */
    s16 users;                      /* 12 */
} Palette;

typedef struct Texture {
    struct Texture *next;           /* 0: in its bucket */
    u64 key;                        /* 4: the name, and the owner in the upper word */
    TextureData *data;              /* C: 0 free */
    Palette *palette;               /* 10 */
    u16 image;                      /* 14: in video memory, in 16 bytes */
    u16 param;                      /* 16: see textureEncode */
    s8 matrix;                      /* 18: its texture matrix; -1 none */
    s16 users;                      /* 1A */
} Texture;

/* What the drawing needs to know of a texture. */
typedef struct TextureState {
    s32 format;                     /* 0 */
    s32 sizeS, sizeT;               /* 4, 8: 0 for 8, 7 for 1024 */
    s32 repeat;                     /* C */
    s32 width, height;              /* 10, 14 */
    u32 address;                    /* 18 */
    u32 palette;                    /* 1C */
    s32 matrix;                     /* 20 */
} TextureState;

/* A flip book: one place in video memory that shows one texture of a set after the other. */
typedef struct TexFlip {
    s16 frame;                      /* 0: -1 none yet, -2 all of the set lie in video memory at once */
    s16 image, palette;             /* 2, 4: places in 16 bytes; -1 none */
    u16 param;                      /* 6 */
    TextureSet *set;                /* 8 */
    s32 texture;                    /* C: the texture of the model it stands for */
} TexFlip;

typedef struct PaletteBucket { Palette *first, *last; } PaletteBucket;
typedef struct TextureBucket { Texture *first, *last; } TextureBucket;
struct PaletteTable {
    virtual s32 hash(u64 key);
    PaletteBucket buckets[16];      /* 4 */
    s32 count;                      /* 84: of the buckets */
    Palette *found;                 /* 88 */
    u64 key;                        /* 8C */
};
struct TextureTable {
    virtual s32 hash(u64 key);
    TextureBucket buckets[32];      /* 4 */
    s32 count;                      /* 104 */
    Texture *found;                 /* 108 */
    u64 key;                        /* 10C */
};

extern "C" {
void paletteTableAdd(PaletteTable *self, Palette *palette);
void paletteTableRemove(PaletteTable *self, Palette *palette);
void paletteTableClear(PaletteTable *self);
Palette *paletteTableFind(PaletteTable *self, u64 key);
void textureTableAdd(TextureTable *self, Texture *texture);
void textureTableRemove(TextureTable *self, Texture *texture);
void textureTableClear(TextureTable *self);
Texture *textureTableFind(TextureTable *self, u64 key);

void textureDecode(u16 param, TextureState *state);
s32 textureEncode(TextureData *data);
void textureGetState(Texture *self, TextureState *state);
Texture *textureUse(u64 key);
void textureFree(u64 key);
Palette *paletteUse(u64 key);
void paletteFree(u64 key);
void textureChangeTo(u64 key, TextureSet *set, s32 index);
void textureSetAdd(TextureSet *self, void *owner);
void textureSetDrop(TextureSet *self, void *owner);
TextureData *textureSetGet(TextureSet *self, s32 index);
s32 textureLog8(u32 size);
s32 textureLog8b(u32 size);
void texFlipInit(TexFlip *self, TextureSet *set, BOOL together);
void texFlipSetFrame(TexFlip *self, TextureState *state, s32 frame);
s32 texFlipFrames(TexFlip *self);
}
#endif
