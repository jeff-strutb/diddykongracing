/* drawbudget.cpp: how much detail a frame can pay for. Every part that is drawn asks here with its distance to the eye:
   the nearer it is and the less the frame has spent, the better the level it gets. Each level has a price, which is
   added to what the frame has spent; the budgets are emptied at the start of every frame. */
#include "ds.h"
#include "nitro.h"

extern "C" {

typedef struct DrawBudget {
    fx32 textures;                  /* 00: spent on pictures that change */
    fx32 cars;                      /* 04 */
    s32 unused08;                   /* 08: emptied with the others, never read */
    fx32 objects;                   /* 0C */
    fx32 shadows;                   /* 10: read, but never paid into */
    u8 unused14;                    /* 14: only set to 0 */
    u8 objectLevel;                 /* 15: no object is drawn better than this */
    u8 unused16;                    /* 16: only set to 0 */
    s16 frame;                      /* 18 */
} DrawBudget;

typedef struct { s16 every; fx32 price; fx32 distance; fx32 limit; } TextureLevel;
typedef struct { s32 level; fx32 price; fx32 distance; fx32 limit; } CarLevel;
typedef struct { u8 level; fx32 price; fx32 distance; fx32 limit; } ShadowLevel;
typedef struct { fx32 price; fx32 scale; fx32 distance; fx32 limit; } ObjectLevel;

/* A picture that changes: its frame, and the shift of its coordinates. */
typedef struct { s16 frame; s16 shiftS; s16 shiftT; u16 material; } TextureAnim;

extern DrawBudget gDrawBudget;
extern const ShadowLevel gShadowLevels[2];
extern const TextureLevel gTextureLevels[3];
extern const CarLevel gCarLevels[3];
extern const ObjectLevel gObjectLevels[5];

fx32 vecDistanceSquared(const Vec *a, const Vec *b);         /* the distance, squared */
void texFlipGetState(TextureAnim *anim, void *texture);
void texFlipSetFrame(TextureAnim *anim, void *texture, s32 frame);
s32 remainderFast(s32 a, s32 b);

void drawBudgetNextFrame(void);

/* @implements main:020184F8 ds drawBudgetReset */
void drawBudgetReset(void)
{
    gDrawBudget.unused14 = 0;
    gDrawBudget.objectLevel = 0;
    gDrawBudget.unused16 = 0;
    drawBudgetNextFrame();
}

/* @implements main:02018510 ds drawBudgetNextFrame */
void drawBudgetNextFrame(void)
{
    gDrawBudget.textures = 0;
    gDrawBudget.cars = 0;
    gDrawBudget.unused08 = 0;
    gDrawBudget.objects = 0;
    gDrawBudget.shadows = 0;
    gDrawBudget.frame++;
}

static inline u32 numberScatter(u32 id)
{
    return (u32) (((s64) id * 0x5D588B656C078965LL + 0x269EC3) >> 32) >> 1;
}

/* @implements main:0201852C ds drawBudgetIsTurn
   whether the one with this number is up in this frame, when each is up once in so many frames. The number is
   scattered first, so that not all are up in the same one */
BOOL drawBudgetIsTurn(u32 id, s32 every)
{
    u32 scattered = numberScatter(id);

    if (remainderFast(scattered ^ gDrawBudget.frame, every) == 0) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0201856C ds drawBudgetPayTexture
   whether a picture may be changed in this frame */
BOOL drawBudgetPayTexture(const Vec *eye, const Vec *at, u32 id)
{
    fx32 distance = vecDistanceSquared(eye, at);
    s32 level;

    for (level = 2; level > 0; level--) {
        if (distance > gTextureLevels[level - 1].distance || gDrawBudget.textures >= gTextureLevels[level - 1].limit) {
            break;
        }
    }
    if (level != 0 && !drawBudgetIsTurn(id, gTextureLevels[level].every)) {
        return FALSE;
    }
    gDrawBudget.textures += gTextureLevels[level].price;
    return TRUE;
}

/* @implements main:020185D0 ds textureAnimShow
   puts a frame of the picture into its texture if the budget allows; one without a shift always */
void textureAnimShow(TextureAnim *self, void *texture, s32 frame, const Vec *eye, const Vec *at, u32 id)
{
    if (self->shiftS < 0) {
        texFlipSetFrame(self, texture, frame);
        return;
    }
    texFlipGetState(self, texture);
    if (self->frame != frame && drawBudgetPayTexture(eye, at, id)) {
        texFlipSetFrame(self, NULL, frame);
    }
}

/* @implements main:0201860C ds drawBudgetPayCar
   the level of detail for a car: 0 the best, 3 the plainest */
s32 drawBudgetPayCar(const Vec *eye, const Vec *at)
{
    fx32 distance = vecDistanceSquared(eye, at);
    s32 level;

    for (level = 2; level > 0; level--) {
        if (distance > gCarLevels[level - 1].distance || gDrawBudget.cars >= gCarLevels[level - 1].limit) {
            break;
        }
    }
    gDrawBudget.cars += gCarLevels[level].price;
    return gCarLevels[level].level;
}

/* @implements main:02018658 ds drawBudgetPayShadow
   whether a car gets its good shadow. The price goes to the cars and not to the shadows, a mistake of the game: the
   limit for shadows is never reached */
s32 drawBudgetPayShadow(const Vec *eye, const Vec *at)
{
    fx32 distance = vecDistanceSquared(eye, at);
    s32 level;

    for (level = 1; level > 0; level--) {
        if (distance > gShadowLevels[level - 1].distance || gDrawBudget.shadows >= gShadowLevels[level - 1].limit) {
            break;
        }
    }
    gDrawBudget.cars += gShadowLevels[level].price;
    return gShadowLevels[level].level;
}

/* @implements main:020186A4 ds drawBudgetPayObject
   the share of the way at which an object is animated, 0 past the greatest distance */
fx32 drawBudgetPayObject(const Vec *eye, const Vec *at, s32 unused, fx32 farthest)
{
    fx32 distance = vecDistanceSquared(eye, at);
    s32 level = 4;

    if (distance < farthest) {
        for (; level > 0; level--) {
            if (distance > gObjectLevels[level - 1].distance || gDrawBudget.objects >= gObjectLevels[level - 1].limit) {
                break;
            }
        }
    }
    level = gDrawBudget.objectLevel > level ? gDrawBudget.objectLevel : level;
    gDrawBudget.objects += gObjectLevels[level].price;
    return gObjectLevels[level].scale;
}

}
