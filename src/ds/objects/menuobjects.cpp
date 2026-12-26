/* menuobjects.cpp: things that stand in the menus' lists of objects: a sign that slides in from the left, a figure that
   blinks now and then, the trophy that turns in the results, and the start and the end of the figure whose picture slides
   (its drawing is in screenFigure.cpp, with the figure that uses the last function here). */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

/* kind 0x12C, vtMenuSign, size 0x50 */
typedef struct {
    u8 pad00[0xA0];
    void *sprite;                               /* A0 */
} SignPicture;                                  /* MenuIcon of menupage.h */
struct MenuSign : WorldObject {
    SignPicture *picture;                       /* 48 */
    fx32 targetX;                               /* 4C */
};
#define SIGN_OUT -0x48000

/* walks through the frames of a picture and counts how often it went round */
typedef struct {
    u16 running, f02;
    u16 rounds;                                 /* 04 */
    u16 count;
    fx32 frame, speed;
} FrameWalker;

/* kind 0x13A, vtMenuFigure and 020FFD28, size 0x19C */
struct MenuFigure : VisibleObject {
    ObjectModel model;                          /* 78 */
    u8 anim[0xB8];                              /* 9C */
    u8 pad154[0x34];
    s32 blinkWait;                              /* 188: frames until it blinks, below 0 */
    FrameWalker blink;                          /* 18C */
};

/* kind 0x142, vtResultsTrophy and 020FFD70, size 0x1AC */
struct TrophyModel : VisibleObject {
    ObjectModel model;                          /* 78 */
    u8 pad9C[0xE8];
    s32 turnOrder;                              /* 184: ScreenModel of object.h */
};

typedef struct {
    u8 pad00[0x3C];
    s32 angle;                                  /* 3C */
    u8 pad40[0x8A];
    u8 active;                                  /* CA */
    u8 padCB;
    Vec from, to;                               /* CC, D8: the two ends of the line that leaves the trail */
    Vec moved;                                  /* E4 */
} FigureTrail;

/* kind 0xB, vtSlidingFigure and 020FFDFC, size 0x188; and kind 0xC0 of screenFigure.cpp, the same with more behind it */
struct SlidingFigure : VisibleObject {
    ObjectModel model;                          /* 78 */
    u8 anim[0xB8];                              /* 9C */
    Mtx43 matrix;                               /* 154 */
    fx32 slide;                                 /* 184 */
    u8 pad188[0x24];
    FigureTrail *trail;                         /* 1AC */
    Mtx43 before;                               /* 1B0 */
};

extern u8 vtMenuFigure[], vtMenuFigurePart[], vtResultsTrophy[], vtResultsTrophyPart[], vtSlidingFigure[], vtSlidingFigurePart[];
extern void *gSprites;                        /* sprites */

void solidObjectGetAreas(void);
void screenModelDraw(void);
void vecGetAngles(Vec *way, s32 *angle, s32 a, s32 b);
void animStateInit(FrameWalker *self, s32 count);
fx32 animStateGetPos(FrameWalker *self);
void animStateUpdate(FrameWalker *self, s32 frames, fx32 speed);
void animPlayerInit(void *anim);
void animPlayerStartFile(void *anim, s32 file, s32 blend, s32 a, s32 how, fx32 speed);
void animPlayerUpdateSame(void *anim);
void mtx43GetRow(const Mtx43 *matrix, Vec *to, s32 row);
s32 modelFlipFrames(ObjectModel *model, s32 material);                          /* the frames of its picture */
void modelSetFlip(ObjectModel *model, s32 material, s32 frame);
void modelGetPointAt(ObjectModel *model, s32 point, const Mtx43 *matrix, Vec *to);
void spriteListSetOrder(void *sprites, void *sprite, s32 depth, s32 priority);
s32 objGetPriority(void);
void menuIconSetPicture(SignPicture *self, s32 frame, s32 palette, s32 screen);
fx32 fxApproach(fx32 value, fx32 target, fx32 part);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
void placedSetRot(void *self, fx32 x, fx32 y, fx32 z);

static inline s32 walkerRounds(FrameWalker *self) { return self->rounds; }

static inline u32 figureRandom(u32 limit)
{
    gRandom.x = gRandom.add + (s64) gRandom.mul * (s64) gRandom.x;
    return (s64) (gRandom.x >> 32) * limit >> 32;
}

/* @implements ov2:020EA488 ds menuSignStart */
void menuSignStart(MenuSign *self)
{
    self->picture = (SignPicture *) objectListMakeOwn(gObjects, 0x127, 4, SIGN_OUT, 0x32000, 0);
    menuIconSetPicture(self->picture, 0x11DC, 0x11E0, 0);
    void *sprite = self->picture->sprite;
    spriteListSetOrder(gSprites, sprite, 0x50, objGetPriority());
}

/* @implements ov2:020EA4E4 ds menuSignCome */
void menuSignCome(MenuSign *self)
{
    self->targetX = 0x82000;
}

/* @implements ov2:020EA4EC ds menuSignGo */
void menuSignGo(MenuSign *self)
{
    self->targetX = SIGN_OUT;
}

/* @implements ov2:020EA4F8 ds menuSignUpdate */
void menuSignUpdate(MenuSign *self)
{
    self->pos.x = fxApproach(self->pos.x, self->targetX - 1, 0x333);
    placedSetPos(self->picture, self->pos.x, 0x32000, 0);
}

/* @implements ov2:020EA520 ds menuSignDestroy */
MenuSign *menuSignDestroy(MenuSign *self)
{
    objectDestroy2(self);
    return self;
}

/* @implements ov2:020EA52C ds menuSignDelete */
MenuSign *menuSignDelete(MenuSign *self)
{
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EA540 ds menuFigureStart
   puts it up at the bottom right of the scene with its one animation */
void menuFigureStart(MenuFigure *self)
{
    modelLoad(&self->model, 0x5EC);
    animPlayerInit(self->anim);
    animPlayerStartFile(self->anim, 0x5EF, 0, 0, 4, 0x19A);
    self->seen |= 4;
    self->pos.x = 0x20000;
    self->pos.y = 0xB0000;
    self->pos.z = -0x1000;
    self->scale.x = 0x199A;
    self->scale.y = 0x199A;
    self->scale.z = 0x199A;
    self->rot.x = -0xA000;
    self->rot.y = 0x80000;
    self->rot.z = 0;
    animStateInit(&self->blink, modelFlipFrames(&self->model, 0));
}

/* @implements ov2:020EA5D0 ds menuFigureUpdate
   it blinks twice, then waits up to 110 frames */
void menuFigureUpdate(MenuFigure *self)
{
    animPlayerUpdateSame(self->anim);
    if (self->blinkWait < 0) {
        self->blinkWait++;
        return;
    }
    animStateUpdate(&self->blink, 4, 0xB33);
    modelSetFlip(&self->model, 0, animStateGetPos(&self->blink) >> 12);
    if (walkerRounds(&self->blink) >= 2) {
        self->blink.rounds = 0;
        self->blinkWait = -figureRandom(110);
    }
}

/* @implements ov2:020EA654 ds menuFigureDestroy */
MenuFigure *menuFigureDestroy(MenuFigure *self)
{
    *(void **) self = vtMenuFigure;
    self->vtDrawable = vtMenuFigurePart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov2:020EA67C ds menuFigureDelete */
MenuFigure *menuFigureDelete(MenuFigure *self)
{
    *(void **) self = vtMenuFigure;
    self->vtDrawable = vtMenuFigurePart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EA6A8 ds visiblePartGetBox
   from the part at 0x48 to the whole object, for the table of the part: the compiler's step */
asm void visiblePartGetBox(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =solidObjectGetAreas
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov2:020EA6C4 ds visiblePartDraw */
asm void visiblePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =screenModelDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov2:020EA6E0 ds resultsTrophyDestroy */
TrophyModel *resultsTrophyDestroy(TrophyModel *self)
{
    *(void **) self = vtResultsTrophy;
    self->vtDrawable = vtResultsTrophyPart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov2:020EA708 ds resultsTrophyDelete */
TrophyModel *resultsTrophyDelete(TrophyModel *self)
{
    *(void **) self = vtResultsTrophy;
    self->vtDrawable = vtResultsTrophyPart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EA734 ds resultsTrophyStart */
void resultsTrophyStart(TrophyModel *self)
{
    self->seen |= 4;
    solidObjectSetBox(self, &self->pos, 0x2800, 0x2800, 0x2800);
    placedSetScale(self, 0x1C3, 0x1C3, 0x1C3);
    placedSetRot(self, 0xA000, 0x80000, 0);
    self->turnOrder = 2;
}

/* @implements ov2:020EA788 ds resultsTrophySetModel */
void resultsTrophySetModel(TrophyModel *self, s32 file)
{
    modelLoad(&self->model, file);
}

/* @implements ov2:020EA794 ds resultsTrophyScale */
void resultsTrophyScale(TrophyModel *self, fx32 by)
{
    fx32 scale = FX_MulFunc(by, self->scale.x);
    placedSetScale(self, scale, scale, scale);
}

/* @implements ov2:020EA7B0 ds resultsTrophyUpdate
   turns a little each frame */
void resultsTrophyUpdate(TrophyModel *self)
{
    self->rot.y += 0x2000;
}

/* @implements ov2:020EA7BC ds slidingFigureStart */
void slidingFigureStart(SlidingFigure *self)
{
    modelLoad(&self->model, 0x5FA);
}

/* @implements ov2:020EA7CC ds slidingFigureUpdate */
void slidingFigureUpdate(SlidingFigure *self)
{
    placedGetMtx(self, &self->matrix);
}

/* @implements ov2:020EA7DC ds slidingFigureDestroy */
SlidingFigure *slidingFigureDestroy(SlidingFigure *self)
{
    *(void **) self = vtSlidingFigure;
    self->vtDrawable = vtSlidingFigurePart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov2:020EA804 ds slidingFigureDelete */
SlidingFigure *slidingFigureDelete(SlidingFigure *self)
{
    *(void **) self = vtSlidingFigure;
    self->vtDrawable = vtSlidingFigurePart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EA830 ds screenFigureLeaveTrail
   called for every bone of the arriving figure: from the first one's matrix it tells the trail where its two ends are,
   which way they look and how far they moved */
void screenFigureLeaveTrail(s32 bone, const Mtx43 *matrix, SlidingFigure *self)
{
    if (bone == 0) {
        Mtx43 now;
        Vec here, last, moved, way;
        s32 angle;
        FigureTrail *trail;
        MTX_Concat43(matrix, &self->matrix, &now);
        mtx43GetRow(&now, &here, 3);
        mtx43GetRow(&self->before, &last, 3);
        VEC_Subtract(&here, &last, &moved);
        self->trail->active = TRUE;
        modelGetPointAt(&self->model, 0, &now, &self->trail->from);
        modelGetPointAt(&self->model, 1, &now, &self->trail->to);
        way.x = now.m[2][0];
        way.y = 0;
        way.z = now.m[2][2];
        vecGetAngles(&way, &angle, 0, 0);
        self->trail->angle = angle;
        trail = self->trail;
        trail->moved.x = moved.x;
        trail->moved.y = moved.y;
        trail->moved.z = moved.z;
        self->before = now;
    }
}

}
