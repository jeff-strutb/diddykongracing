/* snowball.cpp: the snowball that rolls down a path of the course and grows on its way, and the snow it bursts into.
   It waits at the start of its path until it is let go, rolls to the path's last point but one, bursts there and is small
   and at its start again. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

/* its marker on the map of the course */
typedef struct { u8 pad00[4]; void *sprite; } SnowballPicture;
typedef struct { u8 pad00[0xC]; SnowballPicture *picture; } SnowballMarker;

struct Snowball : VisibleObject {
    u8 rolling;                                 /* 78 */
    u8 pad79[3];
    ObjectPath path;                            /* 7C */
    fx32 distance;                              /* B0: along the path */
    u8 padB4[0x30];
    ObjectModel model;                          /* E4 */
    Mtx43 matrix;                               /* 108 */
    void *light;                                /* 138 */
    fx32 shadowSize;                            /* 13C */
    fx32 speed;                                 /* 140 */
    fx32 turn;                                  /* 144: added to the angle in a frame */
    fx32 angle;                                 /* 148 */
    fx32 boxX, boxY, boxZ;                      /* 14C */
    ObjectBody body;                            /* 158 */
    fx32 size, fullSize;                        /* 19C, 1A0 */
    fx32 radius;                                /* 1A4: how high its middle lies over the ground */
    s32 sound;                                  /* 1A8 */
    SnowballMarker *marker;                     /* 1AC */
};

struct SnowBurst : Emitter {
    s32 frames;                                 /* C8: frames since it began */
};

extern u8 vtSnowball[], vtSnowballPart[];
extern void *gSetups;                        /* the paths of the course */

extern fx32 fxSin(fx32 angle);          /* sine */
extern fx32 fxCos(fx32 angle);          /* cosine */
extern fx32 fxAtan2(fx32 y, fx32 x);      /* the angle of a direction */
extern BOOL areaTreeFindGround(void *ground, Vec *from, Vec *to, s32 a, s32 b, s32 c);       /* down to the ground */
extern void spriteSetFrame(void *sprite, s32 frame);
extern s32 divideS32(s32 a, s32 b);

void snowballGrow(Snowball *self);
void snowballFaceWay(Snowball *self);
void snowballUpdateSound(Snowball *self);

/* @implements main:02025D84 ds snowballNothing */
void snowballNothing(Snowball *self)
{
}

/* @implements main:02025D88 ds snowballUpdate
   the snowball's middle is laid on the ground under the path, which it is looked for from 4.0 above */
void snowballUpdate(Snowball *self)
{
    Mtx43 turn;

    objectCopyVec(&self->body.from, &self->pos);
    splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->matrix);
    if (self->rolling) {
        fx32 c;
        void *sprite;

        snowballGrow(self);
        snowballFaceWay(self);
        self->distance += self->speed;
        self->angle += self->turn;
        c = fxCos(-self->angle);
        MTX_RotX43_(&turn, fxSin(-self->angle), c);
        MTX_Concat43(&turn, &self->matrix, &self->matrix);
        snowballUpdateSound(self);
        sprite = self->marker->picture->sprite;
        if (sprite)
            spriteSetFrame(sprite, divideS32(gFrame, 3) & 7);
        if (self->distance > self->path.lengths[self->path.count - 2]) {
            objectListMakeOwn(gObjects, 0x41, 4, self->pos.x, self->pos.y, self->pos.z);
            self->distance = 0;
            self->rolling = 0;
            self->size = 0x1000;
            snowballGrow(self);
            if (self->sound) {
                s32 volume;

                soundStop(self->sound);
                self->sound = 0;
                volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 0x640000, 3);
                if (volume > 0x143)
                    soundPlay(0x1F, volume, 2, 0, 0x40, 0x1000, 0, 0);
            }
        }
    }
    {
        BOOL found;

        self->pos.y += 0x4000;
        found = areaTreeFindGround(gGround->ground, &self->pos, &self->pos, 0, 0, 0);
        self->pos.y += self->radius;
        if (!found)
            self->pos.y -= 0x4000;
    }
    self->matrix.m[3][1] = self->pos.y;
    solidObjectSetBox(self, &self->pos, self->boxX, self->boxY, self->boxZ);
    objectCopyVec(&self->body.to, &self->pos);
}

/* @implements main:02025F84 ds snowballDestroy */
Snowball *snowballDestroy(Snowball *self)
{
    *(void **) self = vtSnowball;
    self->vtDrawable = vtSnowballPart;
    modelDestroy(&self->model);
    mapRemove(self);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:02025FB8 ds snowballDelete */
Snowball *snowballDelete(Snowball *self)
{
    *(void **) self = vtSnowball;
    self->vtDrawable = vtSnowballPart;
    modelDestroy(&self->model);
    mapRemove(self);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02025FF4 ds snowballLetGo */
void snowballLetGo(Snowball *self)
{
    self->rolling = 1;
}

/* @implements main:02025FFC ds snowballUpdateSound
   the rolling is heard while the snowball is near enough */
void snowballUpdateSound(Snowball *self)
{
    s32 volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 0x640000, 3);

    if (volume > 0x143) {
        if (self->sound) {
            soundSetVolume(self->sound, volume);
            return;
        }
        self->sound = soundPlay(0x44, volume, 2, 0, 0x40, 0x1000, 0, 0);
    } else if (self->sound) {
        soundStop(self->sound);
        self->sound = 0;
    }
}

/* @implements main:02026078 ds snowballGrow
   a little larger, and what follows from its size */
void snowballGrow(Snowball *self)
{
    if (self->size < self->fullSize)
        self->size += 0x3D;
    placedSetScale(self, self->size, self->size, self->size);
    self->speed = FX_MulFunc(0xCD, self->size);
    self->turn = FX_MulFunc(0xCD, 0x8C000);
    self->shadowSize = FX_MulFunc(0xB33, self->size);
    self->boxX = FX_MulFunc(0x2000, self->size);
    self->boxY = FX_MulFunc(0x2000, self->size);
    self->boxZ = FX_MulFunc(0x2000, self->size);
    solidObjectSetBox(self, &self->pos, self->boxX, self->boxY, self->boxZ);
    self->radius = FX_MulFunc(0x666, self->size);
    self->body.radius = self->radius;
}

/* @implements main:02026144 ds snowballFaceWay
   it looks back along the path */
void snowballFaceWay(Snowball *self)
{
    fx32 angle = 0x40000 - fxAtan2(self->matrix.m[2][2], self->matrix.m[2][0]);

    self->rot.y = angle + 0x80000;
}

/* @implements main:02026164 ds snowballFindPath */
void snowballFindPath(Snowball *self)
{
    splineStartAtId(&self->path, ((s32 *) self->setup)[7], gSetups, 10);
}

/* @implements main:02026180 ds snowballDraw */
void snowballDraw(Snowball *self, u8 *view)
{
    SHADOW_LIST(10) shadow;
    GXDLInfo info;
    ObjectLight light;

    drawListBegin(&info);
    textureGetState(self->light, &light);
    shadow.max = 10;
    shadowDraw(gGround->ground, &shadow, 0, &self->pos, self->shadowSize, &light, &info, 0, 0);
    modelBegin(&self->model, view + 0xC, &self->matrix, &info);
    drawListEnd(&info);
    if (self->list == -1) {
        s32 room = shadowListSize(10);

        keptListBegin(self->model.listSize + room, &self->list, &info);
        modelFinish(&self->model, &info);
        keptListEnd(self->list, &info);
    }
    keptListDraw(self->list);
}

/* @implements main:0202622C ds snowBurstStart
   twenty flakes at once */
void snowBurstStart(SnowBurst *self)
{
    particlesCreate(self, EMIT_OFFSET | EMIT_SPEED | EMIT_DEAD, 20);
    particlesSetScale(self, 0x1800);
    particlesSetTexture(self, assetGet(0x8DD));
    solidObjectSetBox(self, &self->pos, 0x4000, 0x4000, 0x4000);
    self->frames = 0;
    particlesEmit(self, 20);
}

/* @implements main:0202627C ds snowBurstUpdate */
void snowBurstUpdate(SnowBurst *self)
{
    self->frames++;
    self->moveAll();
    if (self->frames > 40)
        objectKill(self);
}

/* @implements main:020262A8 ds snowBurstSpawn */
void snowBurstSpawn(SnowBurst *self, u16 i)
{
    particlesSetOffsetIn(self, i, 0x1333);
    particlesSetSpread(self, i, 0x52, 0x4CD, 0x52);
}

/* @implements main:020262CC ds snowBurstMove
   falls, lies still 1.5 below where the snowball was, and is gone by chance: one in twenty a frame */
void snowBurstMove(SnowBurst *self, u16 i)
{
    particlesAddRise(self, i, -0x29);
    particlesMoveOffset(self, i);
    if (self->offset[i].y < -0x1800) {
        self->offset[i].y = -0x1800;
        particlesSetVelocity(self, i, 0, 0, 0);
    }
    if (objectRandom(20) == 0)
        particlesKill(self, i);
}

/* @implements main:02026348 ds snowBurstDestroy */
SnowBurst *snowBurstDestroy(SnowBurst *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:02026354 ds snowBurstDelete */
SnowBurst *snowBurstDelete(SnowBurst *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02026368 ds snowballPartDraw
   from the drawable part at 0x48 to the whole: the compiler's step */
asm void snowballPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =snowballDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
