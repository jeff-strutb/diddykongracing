/* pathflapper.cpp: a flat picture, half seen through, that goes along one of the level's paths and shows three frames to
   and fro like something that flaps its wings. */
#include "actor.h"

#define FLAP_FRAMES 5                           /* each picture stays that long */
#define FLAPPER_SPEED 0x19A

struct PathFlapper : Solid {
    Billboard picture;                          /* 78 */
    u8 pad90[0x14];
    TextureAnim frames;                         /* A4 */
    u16 age;                                    /* B0 */
    u8 padB2[2];
    PathMover path;                             /* B4 */
    fx32 distance;                              /* E8 */
};

extern "C" {

extern u8 vtPathFlapper[], vtPathFlapperPart[];
extern Random16 gRandom16;

void billboardSetAlpha(s32 alpha);
void spriteObjectDestroy2(void *self);
s32 divideS32(s32 a, s32 b);

void pathFlapperDraw(PathFlapper *self, void *view);

static inline void flapperVecSet(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline void pathFlapperScale(PathFlapper *self, fx32 by)
{
    self->picture.width = FX_MulFunc(self->picture.width, by);
    self->picture.height = FX_MulFunc(self->picture.height, by);
}

static inline void pathFlapperSetBox(PathFlapper *self)
{
    Vec middle;
    flapperVecSet(&middle, self->pos.x, (self->picture.height >> 1) + self->pos.y, self->pos.z);
    solidObjectSetBox(self, &middle, self->picture.width, self->picture.height, self->picture.width);
}

/* @implements ov0:020E7FDC ds pathFlapperStart
   the record: 14 the path, 18 its size */
void pathFlapperStart(PathFlapper *self)
{
    texFlipInit(&self->frames, assetGet(0x923), 0);
    billboardLoad(&self->picture, assetGet(0x454), 4);
    splineStartAtId(&self->path, self->setup[5], gSetups, 6);
    pathFlapperScale(self, self->setup[6]);
    self->age = MATH_Rand16(&gRandom16, 4);
    pathFlapperSetBox(self);
}

/* @implements ov0:020E8098 ds pathFlapperUpdate */
void pathFlapperUpdate(PathFlapper *self)
{
    self->age++;
    self->distance += FLAPPER_SPEED;
    splineGetPos(&self->path, &self->distance, &self->pos);
    pathFlapperSetBox(self);
}

/* @implements ov0:020E80FC ds pathFlapperDraw */
void pathFlapperDraw(PathFlapper *self, void *view)
{
    GXDLInfo list;
    Texture texture;
    s32 frame = remainderS32(divideS32(self->age, FLAP_FRAMES), 4);

    if (frame == 3)
        frame = 1;
    drawListBegin(&list);
    texFlipSetFrame(&self->frames, &texture, frame);
    billboardSetAlpha(15);
    billboardDraw(&((DrawView *) view)->matrix, &list, &self->pos, self->picture.width, self->picture.height, 0x40,
                  &texture);
    drawListEnd(&list);
}

/* @implements ov0:020E8160 ds pathFlapperDestroy */
PathFlapper *pathFlapperDestroy(PathFlapper *self)
{
    *(void **) self = vtPathFlapper;
    self->vtDrawn = vtPathFlapperPart;
    texFlipDestroy(&self->frames);
    splineDestroy(&self->path);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements ov0:020E8190 ds pathFlapperDelete */
PathFlapper *pathFlapperDelete(PathFlapper *self)
{
    *(void **) self = vtPathFlapper;
    self->vtDrawn = vtPathFlapperPart;
    texFlipDestroy(&self->frames);
    splineDestroy(&self->path);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E81C4 ds pathFlapperPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void pathFlapperPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =pathFlapperDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
