/* wishscenery.cpp: two things that only stand on a track the player has drawn: the clouds beside it, for it
   lies in the sky, and the gate at the start. */
#include "ds.h"
#include "nitro.h"
#include "courseobject.h"
#include "random.h"

extern "C" {

extern u8 vtWishGateGetFlags[], vtWishGateGetFlagsPart[];         /* the gate and its drawable part */
extern const s16 wishCloudPictures[3];             /* pictures of clouds, the first the biggest */
extern void *gSprites;                        /* the sprites */

#define WISH_PUFFS_MOST 6
#define FULL_TURN 0x100000

#define wishRandom(limit) randomBelow(&gRandom, (u32) (limit))

/* a flat picture that turns to the camera */
typedef struct {
    u8 pad00[0xC];
    fx32 width, height;                         /* 0C, 10 */
    s32 alpha;                                  /* 14: 31 is solid */
} CloudSprite;                                  /* 18 */
typedef struct { CloudSprite sprite; Vec pos; } CloudPuff;              /* 24 */

struct WishCloud : CourseObject {
    CloudPuff puffs[WISH_PUFFS_MOST];           /* 78 */
    s32 count;                                  /* 150 */
};                                              /* 154 */

struct WishSprite {
    virtual void v00();
    virtual void v04();
    virtual void v08();
    virtual void moveTo(fx32 x, fx32 y);        /* +0C */
    virtual void remove();                      /* +10 */
};
/* its record in the course's file */
typedef struct { u8 pad00[0x14]; fx32 angle; } WishGateSetup;
struct WishGate : CourseObject {
    Model model;                                /* 78 */
    u8 pad9C[0xB8];
    Mtx43 mtx;                                  /* 154 */
    WishSprite *mark;                           /* 184: on the map */
};                                              /* 188 */

void billboardLoad(CloudSprite *sprite, void *picture, s32 a);
void billboardDrawTurnedAt(CloudSprite *sprite, void *view, GXDLInfo *list, Vec *pos, s32 a, fx32 b);
void spriteSetPriority(WishSprite *sprite, s32 priority);
void spriteSetSize(WishSprite *sprite, fx32 x, fx32 y, u16 angle);
void spriteSetFrame(WishSprite *sprite, s32 frame);
WishSprite *spriteListAddAt(void *sprites, s32 frames, s32 palette, s32 x, s32 y, s32 screen);
void mapOnScreen(const Vec *pos, s32 *out);

/* @implements ov0:020F5EEC ds wishCloudStart
   a cloud is three to six pictures: a big one above the place, up to four round it and one or two small ones high up */
void wishCloudStart(WishCloud *self) {
    self->count = wishRandom(4) + 3;
    for (s32 i = 0; i < self->count; i++) {
        fx32 size, x, y, z;
        fx32 away, angle;
        s32 picture;

        switch (i) {
        case 0:
            x = self->pos.x;
            y = self->pos.y;
            z = self->pos.z;
            y += 0x5000;
            size = 0x4800;
            picture = 0;
            break;
        case 1:
        case 2:
        case 3:
        case 4:
            size = 0x4000;
            away = wishRandom(0x4000);
            angle = wishRandom(FULL_TURN);
            x = self->pos.x + FX_MulFunc(away + 0x8000, fxSin(angle));
            y = self->pos.y;
            z = self->pos.z + FX_MulFunc(away + 0x8000, fxCos(angle));
            picture = wishRandom(2) + 1;
            break;
        default:
            size = 0x1800;
            away = wishRandom(0x5000);
            angle = wishRandom(FULL_TURN);
            x = self->pos.x + FX_MulFunc(away + 0x5000, fxSin(angle));
            y = self->pos.y + 0x14000 + wishRandom(10);
            z = self->pos.z + FX_MulFunc(away + 0x5000, fxCos(angle));
            picture = wishRandom(2) + 1;
            break;
        }
        billboardLoad(&self->puffs[i].sprite, (void *) assetGet(wishCloudPictures[picture]), 4);
        self->puffs[i].pos.x = x;
        self->puffs[i].pos.y = y;
        self->puffs[i].pos.z = z;
        self->puffs[i].sprite.alpha = 24;
        self->puffs[i].sprite.width = FX_MulFunc(size, self->puffs[i].sprite.width);
        self->puffs[i].sprite.height = FX_MulFunc(size, self->puffs[i].sprite.height);
    }
    solidObjectSetBox(self, &self->pos, 0x19000, 0x19000, 0x19000);
}

/* @implements ov0:020F619C ds wishCloudGetFlags
   0: nothing special about how it is drawn */
s32 wishCloudGetFlags(WishCloud *self) {
    return 0;
}

/* @implements ov0:020F61A0 ds wishCloudDraw */
void wishCloudDraw(WishCloud *self, void *view) {
    GXDLInfo list;

    drawListBegin(&list);
    for (s32 i = 0; i < self->count; i++)
        billboardDrawTurnedAt(&self->puffs[i].sprite, view, &list, &self->puffs[i].pos, 0, FX_ONE);
    drawListEnd(&list);
}

/* @implements ov0:020F61F4 ds wishGateStart */
void wishGateStart(WishGate *self) {
    s32 model;

    switch (gLevel) {
    case 0x8C:
        model = 0x1051;
        break;
    case 0x8D:
        model = 0x1052;
        break;
    case 0x8E:
        model = 0x1050;
        break;
    case 0x8B:
    default:
        model = 0x1030;
        break;
    }
    modelLoad(&self->model, model);
    self->rot.y = ((WishGateSetup *) self->setup)->angle;
    placedGetMtx(self, &self->mtx);
    solidObjectSetBox(self, &self->pos, 0x14000, 0x7000, 0x1151F);
}

/* @implements ov0:020F6274 ds wishGateUpdate */
void wishGateUpdate(WishGate *self) {
}

/* @implements ov0:020F6278 ds wishGateShowOnMap
   a chequered line across the track; there are pictures of it for the ways a piece can lie */
void wishGateShowOnMap(WishGate *self) {
    s32 at[2];
    s32 frame;

    mapOnScreen(&self->pos, at);
    self->mark = spriteListAddAt(gSprites, 0x109E, 0x109F, at[0], at[1], 1);
    spriteSetPriority(self->mark, 2);
    switch (self->rot.y) {
    case 0:
    case 0x80000:
        frame = 7;
        break;
    case 0x2A000:
    case 0xAA000:
        frame = 2;
        break;
    case 0x40000:
    case 0xC0000:
        frame = 1;
        break;
    case 0x56000:
    case 0xD6000:
        frame = 8;
        break;
    default: {
        fx32 angle = fxWrap(self->rot.y, 0, 0x80000);
        if (angle < 0x20000 || angle > 0x60000)
            frame = 8;
        else
            frame = 2;
        break;
    }
    }
    spriteSetFrame(self->mark, frame);
    spriteSetSize(self->mark, 0x2000, 0x2000, 0);
    if (frame == 1)
        self->mark->moveTo(at[0] << 12, (at[1] + 5) << 12);
}

/* @implements ov0:020F6370 ds wishGateGetFlags */
s32 wishGateGetFlags(WishGate *self) {
    return 0;
}

static inline void wishGateEnd(WishGate *self) {
    *(void **) self = vtWishGateGetFlags;
    self->vtDrawable = vtWishGateGetFlagsPart;
    modelDestroy(&self->model);
    if (self->mark) {
        self->mark->remove();
        self->mark = NULL;
    }
    solidObjectDestroy2(self);
}

/* @implements ov0:020F6374 ds wishGateDestroy */
WishGate *wishGateDestroy(WishGate *self) {
    wishGateEnd(self);
    return self;
}

/* @implements ov0:020F63B4 ds wishGateDelete */
WishGate *wishGateDelete(WishGate *self) {
    wishGateEnd(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020F63F8 ds wishCloudUpdate */
void wishCloudUpdate(WishCloud *self) {
}

/* @implements ov0:020F63FC ds wishCloudDestroy */
WishCloud *wishCloudDestroy(WishCloud *self) {
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov0:020F6408 ds wishCloudDelete */
WishCloud *wishCloudDelete(WishCloud *self) {
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020F641C ds wishCloudGetFlagsFromDrawable
   made by the compiler: the second table's part of the cloud is asked, wishCloudGetFlags gets the whole */
asm s32 wishCloudGetFlagsFromDrawable(void *drawable) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =wishCloudGetFlags
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020F6438 ds wishCloudDrawFromDrawable
   made by the compiler, like the one before */
asm void wishCloudDrawFromDrawable(void *drawable, void *view) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =wishCloudDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020F6454 ds wishGateGetFlagsFromDrawable
   made by the compiler, like the one before */
asm s32 wishGateGetFlagsFromDrawable(void *drawable) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =wishGateGetFlags
    push {r2}
    mov r2, r12
    pop {pc}
}

}
