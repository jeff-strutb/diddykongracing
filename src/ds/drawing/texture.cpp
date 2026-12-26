/* texture.cpp: textures and palettes in video memory. Each is known by a name; one that belongs to a single owner has his address
   in the upper half of its key. They are counted: the first user gets the memory, the last one gives it back. What is new waits
   in a ring until video memory may be written. Two tables of buckets find them. */
#include "ds.h"
#include "nitro.h"
#include "vram.h"
#include "texture.h"

extern "C" {

#define MAX_TEXTURES 270
#define MAX_PALETTES 90
#define MAX_SENDS 350

typedef struct {
    const void *src;                /* 0 */
    u16 place, size;                /* 4, 6: in 16 bytes */
    u8 waiting;                     /* 8 */
    u8 kind;                        /* 9: SEND_TEXTURE or SEND_PALETTE */
} TextureSend;
enum { SEND_TEXTURE, SEND_PALETTE };

extern struct {
    s16 firstSend;                  /* 0 */
    s16 palettes;                   /* 2: used so far, those freed since included */
    s16 textures;                   /* 4 */
    s16 nextSend;                   /* 6 */
    u32 atExit[6];                  /* 8 */
    PaletteTable paletteTable;      /* 20 */
    TextureTable textureTable;      /* B4 */
    u32 matricesUsed;               /* 1C8 */
    Mtx44 matrices[8];              /* 1CC */
} gUploads;
extern Palette gPalettes[MAX_PALETTES];
extern TextureSend gUploadRing[MAX_SENDS];
extern Texture gTextures[MAX_TEXTURES];

extern TextureData gNoTexture;      /* no texture */
extern u8 vtTextureTable[], vtPaletteTable[];

s32 bitsHighestFree(u32 bits);        /* the highest bit that is 0; -1 none */

void texturesSend(const void *src, s32 place, s32 size, s32 kind);
s32 textureTakeMatrix(void);
void textureGiveMatrix(s32 matrix);
void textureLeave(Texture *self);
Palette *paletteTake(Palette *self);
void paletteSend(Palette *self);
void paletteLeave(Palette *self);
void textureAdd(TextureData *data, void *owner);
void paletteAdd(PaletteData *data, void *owner);

#define NAME_ONLY(key) ((key) & 0xFFFFFFFFULL)
#define SAME_OWNER(key) ((key) & 0xFFFFFFFF00000000ULL)

/* one that belongs to the owner in the key, or else to all */
static inline Texture *findTexture(u64 key)
{
    Texture *texture = textureTableFind(&gUploads.textureTable, key);

    if (texture == NULL)
        texture = textureTableFind(&gUploads.textureTable, NAME_ONLY(key));
    return texture;
}

static inline Palette *findPalette(u64 key)
{
    Palette *palette = paletteTableFind(&gUploads.paletteTable, key);

    if (palette == NULL)
        palette = paletteTableFind(&gUploads.paletteTable, NAME_ONLY(key));
    return palette;
}

/* the key of a palette for the owner of that texture */
static inline u64 samePalette(Texture *texture, u32 name)
{
    return name | SAME_OWNER(texture->key);
}

static inline u64 textureKey(TextureData *data, void *owner)
{
    u64 key = data->name;

    if (data->flags & TEXTURE_OWN)
        key |= (u64) (u32) owner << 32;
    return key;
}

static inline u64 paletteKey(PaletteData *data, void *owner)
{
    u64 key = data->name;

    if (data->flags & 3)
        key |= (u64) (u32) owner << 32;
    return key;
}

/* @implements main:02016158 ds texturesInit */
void texturesInit(void)
{
    gUploads.nextSend = 0;
    gUploads.firstSend = 0;
    textureTableClear(&gUploads.textureTable);
    paletteTableClear(&gUploads.paletteTable);
    gUploads.textures = 0;
    gUploads.palettes = 0;
    textureAdd(&gNoTexture, NULL);
    gUploads.matricesUsed = ~0xFF;
    for (s32 i = 0; i < 8; i++)
        MTX_Identity44_(&gUploads.matrices[i]);
}

/* @implements main:020161B0 ds texturesSend
   a full ring is not noticed */
void texturesSend(const void *src, s32 place, s32 size, s32 kind)
{
    TextureSend *send = &gUploadRing[gUploads.nextSend];
    s32 next;

    send->src = src;
    send->place = place;
    send->size = size >> 4;
    send->waiting = 1;
    send->kind = kind;
    next = gUploads.nextSend + 1;
    while (next > MAX_SENDS - 1)
        next -= MAX_SENDS;
    gUploads.nextSend = next;
}

/* @implements main:020161F8 ds textureTakeMatrix
   takes one of eight but always says it is the first: the game's mistake */
s32 textureTakeMatrix(void)
{
    s32 matrix = bitsHighestFree(gUploads.matricesUsed);

    if (matrix != -1)
        gUploads.matricesUsed |= 1 << matrix;
    return 0;
}

/* @implements main:02016220 ds textureGiveMatrix */
void textureGiveMatrix(s32 matrix)
{
    gUploads.matricesUsed ^= 1 << matrix;
}

/* @implements main:02016234 ds texturesSetMatrix
   the only one in use into the matrix stack of textures */
void texturesSetMatrix(GXDLInfo *list)
{
    G3B_MtxMode(list, 3);
    G3B_LoadMtx44(list, &gUploads.matrices[0]);
    G3B_StoreMtx(list, 0);
}

/* @implements main:02016254 ds textureDecode
   bits 0 to 2 format, 3 and 4 repeat, 5 to 7 height, 8 to 10 width */
void textureDecode(u16 param, TextureState *state)
{
    s32 bits = param;

    state->format = bits & 7;
    bits >>= 3;
    state->repeat = bits & 3;
    bits >>= 2;
    state->sizeT = bits & 7;
    bits >>= 3;
    state->sizeS = bits & 7;
    state->width = 1 << (state->sizeS + 3);
    state->height = 1 << (state->sizeT + 3);
}

/* @implements main:02016288 ds textureEncode */
s32 textureEncode(TextureData *data)
{
    s32 width = textureLog8(data->width);

    return data->format | ((data->flags & TEXTURE_REPEAT) << 3 | (textureLog8b(data->height) << 5 | width << 8));
}

/* @implements main:020162B0 ds textureInit */
void textureInit(Texture *self, TextureData *data)
{
    self->data = data;
    self->param = textureEncode(data);
    self->users = 0;
    self->image = 0xFFFF;
    self->palette = NULL;
}

/* @implements main:020162D0 ds textureForget
   frees the entry when nobody uses it */
void textureForget(Texture *self)
{
    if (self->users == 0)
        self->data = NULL;
}

/* @implements main:020162E0 ds textureGetState */
void textureGetState(Texture *self, TextureState *state)
{
    textureDecode(self->param, state);
    state->matrix = self->matrix;
    state->address = self->image << 4;
    if (self->palette != NULL)
        state->palette = self->palette->place << 4;
}

/* @implements main:02016308 ds textureTake
   one user more. Full memory is never noticed, for a u16 is compared with -1: the game's mistake */
Texture *textureTake(Texture *self)
{
    self->users++;
    if (self->data->size == 0) {
        self->image = 0;
        self->palette = NULL;
        return self;
    }
    if (self->users == 1) {
        self->matrix = -1;
        if (self->data->flags & TEXTURE_OWN_MATRIX)
            self->matrix = textureTakeMatrix();
        self->image = vramAlloc(VRAM_TEXTURES, self->data->size << 4) >> 4;
        if (self->image == -1)
            self->image = 0;
        if (self->image != -1) {
            if (self->data->palette != 0) {
                self->palette = paletteUse(samePalette(self, self->data->palette));
                if (self->palette == NULL) {
                    vramFree(VRAM_TEXTURES, self->image << 4, self->data->size << 4);
                    self->image = 0xFFFF;
                }
            }
            if (self->image != -1 && !(self->data->flags & TEXTURE_NO_PICTURE))
                texturesSend(self->data + 1, self->image, self->data->size << 4, SEND_TEXTURE);
        }
        if (self->image == -1)
            self->users = 0;
    }
    if (self->image == -1)
        return NULL;
    return self;
}

/* @implements main:020163E4 ds textureLeave
   one user less */
void textureLeave(Texture *self)
{
    self->users--;
    if (self->users == 0) {
        if (self->data->size != 0) {
            if (self->palette != NULL) {
                paletteFree(samePalette(self, self->data->palette));
                self->palette = NULL;
            }
            vramFree(VRAM_TEXTURES, self->image << 4, self->data->size << 4);
            if (self->matrix != -1)
                textureGiveMatrix(self->matrix);
        }
        self->image = 0xFFFF;
    }
}

/* @implements main:0201644C ds textureSetData
   another picture for all its users */
void textureSetData(Texture *self, TextureData *data)
{
    if (self->data != data) {
        s32 users = self->users;

        if (users > 0) {
            self->users = 1;
            textureLeave(self);
        }
        self->data = data;
        self->param = textureEncode(data);
        if (users > 0) {
            self->users = 0;
            textureTake(self);
        }
        self->users = users;
    }
}

/* @implements main:02016484 ds textureSetMatrix */
void textureSetMatrix(Texture *self, const Mtx44 *m)
{
    gUploads.matrices[self->matrix] = *m;
}

/* @implements main:020164A4 ds paletteInit */
void paletteInit(Palette *self, PaletteData *data)
{
    self->data = data;
    self->users = 0;
    self->place = 0xFFFF;
}

/* @implements main:020164B4 ds paletteForget */
void paletteForget(Palette *self)
{
    if (self->users == 0)
        self->data = NULL;
}

/* @implements main:020164C4 ds paletteTake
   with the same mistake as textureTake */
Palette *paletteTake(Palette *self)
{
    self->users++;
    if (self->users == 1) {
        self->place = vramAlloc(VRAM_PALETTES, self->data->size) >> 4;
        if (self->place == -1)
            self->place = 0;
        if (self->place != -1)
            paletteSend(self);
        else
            self->users = 0;
    }
    if (self->place == -1)
        return NULL;
    return self;
}

/* @implements main:02016518 ds paletteSetData */
void paletteSetData(Palette *self, PaletteData *data)
{
    if (self->data != data) {
        s32 users = self->users;

        if (users > 0) {
            self->users = 1;
            paletteLeave(self);
        }
        self->data = data;
        if (users > 0) {
            self->users = 0;
            paletteTake(self);
        }
        self->users = users;
    }
}

/* @implements main:02016548 ds paletteSend */
void paletteSend(Palette *self)
{
    if (self->place != -1)
        texturesSend(self->data + 1, self->place, self->data->size, SEND_PALETTE);
}

/* @implements main:02016564 ds paletteLeave */
void paletteLeave(Palette *self)
{
    self->users--;
    if (self->users == 0) {
        vramFree(VRAM_PALETTES, self->place << 4, self->data->size);
        self->place = 0xFFFF;
    }
}

static inline s32 freeTexture(void)
{
    s32 i;
    s32 index = -1;

    if (gUploads.textures < MAX_TEXTURES) {
        index = gUploads.textures;
        gUploads.textures++;
    } else {
        for (i = 0; i < gUploads.textures; i++) {
            if (gTextures[i].data == NULL) {
                index = i;
                break;
            }
        }
    }
    return index;
}

/* @implements main:02016590 ds textureAdd
   makes a texture known unless its name is already */
void textureAdd(TextureData *data, void *owner)
{
    u64 key = textureKey(data, owner);
    s32 index;

    if (findTexture(key) != NULL)
        return;
    index = freeTexture();
    if (index == -1)
        return;
    textureInit(&gTextures[index], data);
    gTextures[index].key = key;
    textureTableAdd(&gUploads.textureTable, &gTextures[index]);
}

/* @implements main:0201663C ds textureDrop */
void textureDrop(TextureData *data, void *owner)
{
    Texture *texture = findTexture(textureKey(data, owner));

    if (texture != NULL) {
        textureForget(texture);
        if (texture->data == NULL)
            textureTableRemove(&gUploads.textureTable, texture);
    }
}

/* @implements main:02016690 ds textureExists */
BOOL textureExists(u64 key)
{
    if (findTexture(key) != NULL)
        return TRUE;
    return FALSE;
}

/* @implements main:020166C4 ds textureChange */
void textureChange(u64 key, TextureData *data)
{
    textureSetData(findTexture(key), data);
}

/* @implements main:020166F4 ds textureChangePalette
   the palette is looked for among those of all owners only */
void textureChangePalette(u64 key, PaletteData *data)
{
    u32 name = findTexture(key)->data->palette;

    if (name != 0)
        paletteSetData(findPalette(name), data);
}

/* @implements main:02016750 ds textureChangeBoth */
void textureChangeBoth(u64 key, TextureData *data, PaletteData *palette)
{
    data->palette = findTexture(key)->data->palette;
    textureChange(key, data);
    textureChangePalette(key, palette);
}

/* @implements main:02016798 ds textureChangeTo */
void textureChangeTo(u64 key, TextureSet *set, s32 index)
{
    textureChange(key, textureSetGet(set, index));
}

/* @implements main:020167B4 ds textureChangeMatrix */
void textureChangeMatrix(u64 key, const Mtx44 *m)
{
    textureSetMatrix(findTexture(key), m);
}

/* @implements main:020167E4 ds textureSlide */
void textureSlide(u64 key, fx32 s, fx32 t)
{
    Mtx44 m;

    MTX_Identity44_(&m);
    m.m[3][0] = s << 4;
    m.m[3][1] = t << 4;
    textureChangeMatrix(key, &m);
}

static inline s32 freePalette(void)
{
    s32 i;
    s32 index = -1;

    if (gUploads.palettes < MAX_PALETTES) {
        index = gUploads.palettes;
        gUploads.palettes++;
    } else {
        for (i = 0; i < gUploads.palettes; i++) {
            if (gPalettes[i].data == NULL) {
                index = i;
                break;
            }
        }
    }
    return index;
}

/* @implements main:0201680C ds paletteAdd */
void paletteAdd(PaletteData *data, void *owner)
{
    u64 key = paletteKey(data, owner);
    s32 index;

    if (findPalette(key) != NULL)
        return;
    index = freePalette();
    if (index == -1)
        return;
    paletteInit(&gPalettes[index], data);
    gPalettes[index].key = key;
    paletteTableAdd(&gUploads.paletteTable, &gPalettes[index]);
}

/* @implements main:020168B0 ds paletteDrop */
void paletteDrop(PaletteData *data, void *owner)
{
    Palette *palette = findPalette(paletteKey(data, owner));

    if (palette != NULL) {
        paletteForget(palette);
        if (palette->data == NULL)
            paletteTableRemove(&gUploads.paletteTable, palette);
    }
}

/* @implements main:02016900 ds textureSetAdd */
void textureSetAdd(TextureSet *self, void *owner)
{
    s32 textures = self->textures;
    s32 palettes = self->palettes;
    u8 *p = (u8 *) (self + 1);

    while (textures--) {
        TextureData *data = (TextureData *) p;

        textureAdd(data, owner);
        p += sizeof(TextureData);
        if (!(data->flags & TEXTURE_NO_PICTURE))
            p += data->size << 4;
        p = (u8 *) ALIGN4((u32) p);
    }
    while (palettes--) {
        paletteAdd((PaletteData *) p, owner);
        p = (u8 *) ALIGN4((u32) (p + (((PaletteData *) p)->size + sizeof(PaletteData))));
    }
}

/* @implements main:02016970 ds textureSetDrop */
void textureSetDrop(TextureSet *self, void *owner)
{
    s32 textures = self->textures;
    s32 palettes = self->palettes;
    u8 *p = (u8 *) (self + 1);

    while (textures--) {
        TextureData *data = (TextureData *) p;

        textureDrop(data, owner);
        p += sizeof(TextureData);
        if (!(data->flags & TEXTURE_NO_PICTURE))
            p += data->size << 4;
        p = (u8 *) ALIGN4((u32) p);
    }
    while (palettes--) {
        paletteDrop((PaletteData *) p, owner);
        p = (u8 *) ALIGN4((u32) (p + (((PaletteData *) p)->size + sizeof(PaletteData))));
    }
}

static inline u8 *afterTexture(u8 *p)
{
    return (u8 *) ALIGN4((u32) (p + TEXTURE_BYTES((TextureData *) p)));
}

static inline u8 *afterPalette(u8 *p)
{
    return (u8 *) ALIGN4((u32) (p + (((PaletteData *) p)->size + sizeof(PaletteData))));
}

/* @implements main:020169E0 ds textureSetGet
   only for a set where every texture has its picture */
TextureData *textureSetGet(TextureSet *self, s32 index)
{
    u8 *p = (u8 *) (self + 1);

    while (index--)
        p = afterTexture(p);
    return (TextureData *) p;
}

/* @implements main:02016A04 ds textureSetBytes */
s32 textureSetBytes(TextureSet *self)
{
    u8 *p;
    s32 textures = self->textures;
    s32 palettes;

    p = (u8 *) (self + 1);
    palettes = self->palettes;
    while (textures--)
        p = afterTexture(p);
    while (palettes--)
        p = afterPalette(p);
    return p - (u8 *) self;
}

/* @implements main:02016A4C ds textureSetNames */
void textureSetNames(TextureSet *self, u32 (*out)[2])
{
    s32 textures = self->textures;
    u8 *p = (u8 *) (self + 1);

    while (textures--) {
        (*out)[0] = ((TextureData *) p)->name;
        out++;
        p = afterTexture(p);
    }
}

/* @implements main:02016A78 ds textureUse
   one of all owners comes first here */
Texture *textureUse(u64 key)
{
    Texture *texture = findTexture(NAME_ONLY(key));

    if (texture == NULL)
        texture = findTexture(key);
    return textureTake(texture);
}

/* @implements main:02016AC8 ds paletteUse */
Palette *paletteUse(u64 key)
{
    return paletteTake(findPalette(key));
}

/* @implements main:02016AF4 ds textureFree */
void textureFree(u64 key)
{
    textureLeave(findTexture(key));
}

/* @implements main:02016B20 ds paletteFree */
void paletteFree(u64 key)
{
    paletteLeave(findPalette(key));
}

/* from one texture to the next in a set whose textures are all of one size */
static inline s32 textureStep(TextureData *data)
{
    s32 bytes = TEXTURE_BYTES(data);

    bytes = ALIGN4(bytes);
    return bytes;
}

/* @implements main:02016B4C ds texFlipPalette
   the palette in a set whose textures are all of one size */
PaletteData *texFlipPalette(TextureSet *set, TextureData *data)
{
    u32 name = data->palette;
    s32 bytes;
    u8 *p;

    if (name == 0)
        return NULL;
    bytes = textureStep(data);
    p = (u8 *) (set + 1) + set->textures * bytes;
    for (;;) {
        if (((PaletteData *) p)->name == name)
            break;
        p = afterPalette(p);
    }
    return (PaletteData *) p;
}

/* @implements main:02016B88 ds texFlipInit
   together: all pictures lie in video memory at once, else one place there takes one after the other */
void texFlipInit(TexFlip *self, TextureSet *set, BOOL together)
{
    s32 bytes, textures;
    TextureData *data = (TextureData *) (set + 1);

    self->set = set;
    self->image = -1;
    self->palette = -1;
    self->frame = together ? -2 : -1;
    self->param = textureEncode(data);
    if (together)
        textureSetAdd(set, NULL);
    bytes = textureStep(data);
    textures = set->textures;
    while (textures--) {
        if (together) {
            textureUse(data->name);
        } else if (!(data->flags & TEXTURE_LINKED)) {
            if (data->palette != 0)
                data->palette = (u32) texFlipPalette(set, data);
            data->flags |= TEXTURE_LINKED;
        }
        data = (TextureData *) ((u8 *) data + bytes);
    }
}

/* @implements main:02016C10 ds texFlipGetState */
void texFlipGetState(TexFlip *self, TextureState *state)
{
    textureDecode(self->param, state);
    state->palette = self->palette << 4;
    state->address = self->image << 4;
}

/* @implements main:02016C30 ds texFlipSetFrame
   the state may be left out */
void texFlipSetFrame(TexFlip *self, TextureState *state, s32 frame)
{
    TextureData *data = (TextureData *) (self->set + 1);
    PaletteData *palette;

    data = (TextureData *) ((u8 *) data + frame * textureStep(data));
    if (self->frame == -2) {
        Texture *texture = findTexture(data->name);

        if (texture != NULL && state != NULL)
            textureGetState(texture, state);
        return;
    }
    if (self->image == -1)
        self->image = vramAlloc(VRAM_TEXTURES, data->size << 4) >> 4;
    if (self->frame != frame) {
        texturesSend(data + 1, self->image, data->size << 4, SEND_TEXTURE);
        palette = (PaletteData *) data->palette;
        if (palette != NULL) {
            if (self->palette == -1)
                self->palette = vramAlloc(VRAM_PALETTES, palette->size) >> 4;
            texturesSend(palette + 1, self->palette, palette->size, SEND_PALETTE);
        }
        self->frame = frame;
    }
    if (state != NULL)
        texFlipGetState(self, state);
}

/* @implements main:02016CFC ds texFlipFrames */
s32 texFlipFrames(TexFlip *self)
{
    return self->set->textures;
}

/* @implements main:02016D04 ds texFlipDestroy */
void texFlipDestroy(TexFlip *self)
{
    TextureData *data = (TextureData *) (self->set + 1);
    PaletteData *palette = (PaletteData *) data->palette;

    if (self->image != -1) {
        vramFree(VRAM_TEXTURES, self->image << 4, data->size << 4);
        self->image = -1;
    }
    if (self->palette != -1) {
        vramFree(VRAM_PALETTES, self->palette << 4, palette->size);
        self->palette = -1;
    }
}

/* @implements main:02016D44 ds textureLog8
   a size the hardware does not have comes back as it is */
s32 textureLog8(u32 size)
{
    switch (size) {
    case 8:
        return 0;
    case 16:
        return 1;
    case 32:
        return 2;
    case 64:
        return 3;
    case 128:
        return 4;
    case 256:
        return 5;
    case 512:
        return 6;
    case 1024:
        return 7;
    }
    return size;
}

/* @implements main:02016DA0 ds textureLog8b */
s32 textureLog8b(u32 size)
{
    switch (size) {
    case 8:
        return 0;
    case 16:
        return 1;
    case 32:
        return 2;
    case 64:
        return 3;
    case 128:
        return 4;
    case 256:
        return 5;
    case 512:
        return 6;
    case 1024:
        return 7;
    }
    return size;
}

void textureBucketPush(TextureBucket *self, Texture *texture);
void textureBucketTake(TextureBucket *self, Texture *texture);
void textureBucketEmpty(TextureBucket *self);
void paletteBucketPush(PaletteBucket *self, Palette *palette);
void paletteBucketTake(PaletteBucket *self, Palette *palette);
void paletteBucketEmpty(PaletteBucket *self);

/* @implements main:02016DFC ds paletteTableAdd */
void paletteTableAdd(PaletteTable *self, Palette *palette)
{
    paletteBucketPush(&self->buckets[self->hash(palette->key)], palette);
}

/* @implements main:02016E1C ds paletteTableRemove */
void paletteTableRemove(PaletteTable *self, Palette *palette)
{
    paletteBucketTake(&self->buckets[self->hash(palette->key)], palette);
}

/* @implements main:02016E3C ds paletteTableClear */
void paletteTableClear(PaletteTable *self)
{
    for (s32 i = 0; i < self->count; i++)
        paletteBucketEmpty(&self->buckets[i]);
}

/* @implements main:02016E64 ds paletteTableFind */
Palette *paletteTableFind(PaletteTable *self, u64 key)
{
    self->found = self->buckets[self->hash(key)].first;
    self->key = key;
    while (self->found != NULL) {
        if (key == self->found->key)
            return self->found;
        self->found = self->found->next;
    }
    return NULL;
}

/* @implements main:02016EBC ds textureTableAdd */
void textureTableAdd(TextureTable *self, Texture *texture)
{
    textureBucketPush(&self->buckets[self->hash(texture->key)], texture);
}

/* @implements main:02016EDC ds textureTableRemove */
void textureTableRemove(TextureTable *self, Texture *texture)
{
    textureBucketTake(&self->buckets[self->hash(texture->key)], texture);
}

/* @implements main:02016EFC ds textureTableClear */
void textureTableClear(TextureTable *self)
{
    for (s32 i = 0; i < self->count; i++)
        textureBucketEmpty(&self->buckets[i]);
}

/* @implements main:02016F24 ds textureTableFind */
Texture *textureTableFind(TextureTable *self, u64 key)
{
    self->found = self->buckets[self->hash(key)].first;
    self->key = key;
    while (self->found != NULL) {
        if (self->found->key == key)
            return self->found;
        self->found = self->found->next;
    }
    return NULL;
}

/* @implements main:02016F6C ds textureBucketPush */
void textureBucketPush(TextureBucket *self, Texture *texture)
{
    if (self->first != NULL)
        texture->next = self->first;
    else
        self->last = texture;
    self->first = texture;
}

/* @implements main:02016F7C ds textureBucketTake */
void textureBucketTake(TextureBucket *self, Texture *texture)
{
    if (self->first == self->last) {
        self->first = NULL;
        self->last = NULL;
    } else if (self->first == texture) {
        self->first = texture->next;
    } else if (self->last == texture) {
        self->last = self->first;
        while (self->last->next != texture)
            self->last = self->last->next;
        self->last->next = NULL;
    } else {
        Texture *before = self->first;

        while (before->next != texture)
            before = before->next;
        before->next = texture->next;
    }
    texture->next = NULL;
}

/* @implements main:02016FCC ds textureBucketEmpty */
void textureBucketEmpty(TextureBucket *self)
{
    while (self->first != NULL)
        textureBucketTake(self, self->first);
}

/* @implements main:02016FE4 ds paletteBucketPush */
void paletteBucketPush(PaletteBucket *self, Palette *palette)
{
    if (self->first != NULL)
        palette->next = self->first;
    else
        self->last = palette;
    self->first = palette;
}

/* @implements main:02016FF4 ds paletteBucketTake */
void paletteBucketTake(PaletteBucket *self, Palette *palette)
{
    if (self->first == self->last) {
        self->first = NULL;
        self->last = NULL;
    } else if (self->first == palette) {
        self->first = palette->next;
    } else if (self->last == palette) {
        self->last = self->first;
        while (self->last->next != palette)
            self->last = self->last->next;
        self->last->next = NULL;
    } else {
        Palette *before = self->first;

        while (before->next != palette)
            before = before->next;
        before->next = palette->next;
    }
    palette->next = NULL;
}

/* @implements main:02017044 ds paletteBucketEmpty */
void paletteBucketEmpty(PaletteBucket *self)
{
    while (self->first != NULL)
        paletteBucketTake(self, self->first);
}

/* @implements main:0201705C ds paletteTableHash */
s32 paletteTableHash(PaletteTable *self, u64 key)
{
    return (self->count - 1) & (u32) key;
}

/* @implements main:02017068 ds textureTableHash */
s32 textureTableHash(TextureTable *self, u64 key)
{
    return (self->count - 1) & (u32) key;
}

TextureTable *textureTableDestroy(TextureTable *self);
PaletteTable *paletteTableDestroy(PaletteTable *self);

/* @implements main:02017074 ds texturesTableDestroy */
TextureTable *texturesTableDestroy(TextureTable *self)
{
    textureTableDestroy(self);
    return self;
}

/* @implements main:02017080 ds textureInitEmpty */
Texture *textureInitEmpty(Texture *self)
{
    self->next = NULL;
    self->key = -2;
    return self;
}

/* @implements main:02017090 ds palettesTableDestroy */
PaletteTable *palettesTableDestroy(PaletteTable *self)
{
    paletteTableDestroy(self);
    return self;
}

/* @implements main:0201709C ds paletteInitEmpty */
Palette *paletteInitEmpty(Palette *self)
{
    self->next = NULL;
    self->key = -2;
    return self;
}

TextureBucket *textureBucketInit(TextureBucket *self);
TextureBucket *textureBucketDestroy(TextureBucket *self);
PaletteBucket *paletteBucketInit(PaletteBucket *self);
PaletteBucket *paletteBucketDestroy(PaletteBucket *self);

/* @implements main:020170AC ds paletteTableInit */
PaletteTable *paletteTableInit(PaletteTable *self)
{
    *(void **) self = vtPaletteTable;
    __cxa_vec_ctor(self->buckets, 16, sizeof(PaletteBucket), (NitroCtor) paletteBucketInit, (NitroDtor) paletteBucketDestroy);
    self->count = 16;
    return self;
}

/* @implements main:020170E0 ds paletteTableDestroy */
PaletteTable *paletteTableDestroy(PaletteTable *self)
{
    __cxa_vec_cleanup(self->buckets, 16, sizeof(PaletteBucket), (NitroDtor) paletteBucketDestroy);
    return self;
}

/* @implements main:020170F8 ds textureTableInit */
TextureTable *textureTableInit(TextureTable *self)
{
    *(void **) self = vtTextureTable;
    __cxa_vec_ctor(self->buckets, 32, sizeof(TextureBucket), (NitroCtor) textureBucketInit, (NitroDtor) textureBucketDestroy);
    self->count = 32;
    return self;
}

/* @implements main:0201712C ds textureTableDestroy */
TextureTable *textureTableDestroy(TextureTable *self)
{
    __cxa_vec_cleanup(self->buckets, 32, sizeof(TextureBucket), (NitroDtor) textureBucketDestroy);
    return self;
}

/* @implements main:02017144 ds textureBucketInit */
TextureBucket *textureBucketInit(TextureBucket *self)
{
    self->first = NULL;
    self->last = NULL;
    return self;
}

/* @implements main:0201714C ds textureBucketDestroy */
TextureBucket *textureBucketDestroy(TextureBucket *self)
{
    textureBucketEmpty(self);
    return self;
}

/* @implements main:02017158 ds paletteBucketInit */
PaletteBucket *paletteBucketInit(PaletteBucket *self)
{
    self->first = NULL;
    self->last = NULL;
    return self;
}

/* @implements main:02017160 ds paletteBucketDestroy */
PaletteBucket *paletteBucketDestroy(PaletteBucket *self)
{
    paletteBucketEmpty(self);
    return self;
}

}
