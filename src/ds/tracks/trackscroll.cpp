/* trackscroll.cpp: the beginning that all tracks share: which of the five textures that move are on this track, and
   their moving: water, falls, clouds and the like. A texture is known by the hash of its name. */
#include "ds.h"
#include "nitro.h"

extern "C" {

/* The hashes come as signed numbers and are widened to 64 bits. */
#define TEXTURE_A ((s32) 0xD2F4379C)
#define TEXTURE_B ((s32) 0xC0FC452E)
#define TEXTURE_C ((s32) 0x6E7174A6)
#define TEXTURE_D ((s32) 0x47EFE4DF)
#define TEXTURE_E ((s32) 0xEDBEB8DA)
#define TEXTURE_EMBLEM ((s32) 0x802DB846)

/* The start of a track; the rest is that of its kind. */
typedef struct {
    u8 pad0[0x18];
    fx32 scrollA;                   /* 18 */
    fx32 scrollBC;                  /* 1C */
    fx32 scrollD;                   /* 20 */
    fx32 scrollE;                   /* 24 */
    u8 waitBC;                      /* 28: frames until B or C moves on */
    _Bool hasA : 1;                  /* 29 */
    _Bool hasB : 1;
    _Bool hasC : 1;
    _Bool hasD : 1;
    _Bool hasE : 1;
} TrackScroll;

typedef struct { u8 pad0[0xE]; u16 offset; } TexturePicture;

void *assetFind(s32 file);
void *assetGet(s32 file);
void trackPartsInit(TrackScroll *self, s32 a, s32 b, s32 c, s32 d);
_Bool textureExists(s64 texture);
void textureChangeBoth(s64 texture, void *picture, void *palette);
void textureSlide(s64 texture, fx32 x, fx32 y);
void textureSetAdd(void *textures, s32 a);
TexturePicture *textureSetGet(void *textures, s32 which);
void *objectNew(u32 size);
BOOL freezeIsOn(void);
void *bossRaceInit(void *self);

void trackScrollInit(TrackScroll *self);

/* @implements main:02048150 ds bossRaceMake
   The function of vtBossRaceMaker. */
void *bossRaceMake(void *maker)
{
    void *race = objectNew(0x738);

    if (race != NULL) {
        race = bossRaceInit(race);
    }
    return race;
}

/* @implements main:02048168 ds trackInit */
TrackScroll *trackInit(TrackScroll *self, s32 a, s32 b, s32 c, s32 d)
{
    trackPartsInit(self, a, b, c, d);
    trackScrollInit(self);
    return self;
}

/* @implements main:02048180 ds trackScrollInit
   Finds the textures, and puts the player's own emblem in the place of the one on the track. */
void trackScrollInit(TrackScroll *self)
{
    void *textures = assetFind(0x81B);
    void *emblem;

    if (textures != NULL) {
        textureSetAdd(textures, 0);
    }
    self->hasA = textureExists(TEXTURE_A);
    self->scrollA = 0;
    self->hasD = textureExists(TEXTURE_D);
    self->scrollD = 0;
    self->hasB = textureExists(TEXTURE_B);
    self->hasC = textureExists(TEXTURE_C);
    self->waitBC = 0;
    self->scrollBC = 0;
    self->hasE = textureExists(TEXTURE_E);
    self->scrollE = 0;
    emblem = assetFind(0x10FF);
    if (emblem != NULL && textureExists(TEXTURE_EMBLEM)) {
        TexturePicture *picture = textureSetGet(emblem, 0);
        u32 offset = picture->offset;

        MI_CpuCopy16(assetGet(0x61E), (u8 *) picture + offset + 8, 0x20);
        textureChangeBoth(TEXTURE_EMBLEM, picture, (u8 *) picture + offset);
    }
}

/* @implements main:020482B4 ds trackScrollUpdate */
void trackScrollUpdate(TrackScroll *self)
{
    if (freezeIsOn()) {
        return;
    }
    if (self->hasA) {
        textureSlide(TEXTURE_A, 0, self->scrollA);
        self->scrollA = (self->scrollA - 0x3800) & 0x1FFFF;
    }
    if (self->hasE) {
        textureSlide(TEXTURE_E, 0, self->scrollE);
        self->scrollE = (self->scrollE - 0x800) & 0x1FFFF;
    }
    if (self->hasD) {
        textureSlide(TEXTURE_D, 0, self->scrollD);
        self->scrollD = (self->scrollD - 0x2800) & 0x1FFFF;
    }
    if (self->hasB || self->hasC) {
        textureSlide(self->hasB ? TEXTURE_B : TEXTURE_C, self->scrollBC, 0);
        if (self->waitBC == 0) {
            self->scrollBC = (self->scrollBC + 0x10000) & 0x3FFFF;
            self->waitBC = 7;
        } else {
            self->waitBC--;
        }
    }
}

}
