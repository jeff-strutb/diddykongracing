/* tapSnowball.cpp: the rolling snowball that the pen can touch. It waits at the start of its path until it is let
   go, grows on its way, and can be tapped: the first tap makes it smaller, the second bursts it. At the end of the path
   it bursts by itself and is at its start again. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"
#include "tapobject.h"

typedef struct { u8 pad00[4]; void *sprite; } SnowballMark;

struct TapSnowball : TapObject {
    u8 rolling;                                 /* 21C */
    u8 pad21D[3];
    ObjectPath path;                            /* 220 */
    fx32 distance;                              /* 254: along the path */
    u8 pad258[0x30];
    ObjectModel model;                          /* 288 */
    Mtx43 matrix;                               /* 2AC */
    void *light;                                /* 2DC: of the shadow */
    fx32 shadowSize;                            /* 2E0 */
    fx32 speed;                                 /* 2E4 */
    fx32 turn;                                  /* 2E8: added to the angle in a frame */
    fx32 angle;                                 /* 2EC */
    fx32 wide, high, deep;                      /* 2F0 */
    ObjectBody body;                            /* 2FC */
    fx32 size;                                  /* 340: 1 to 4 */
    fx32 radius;                                /* 344 */
    s32 sound;                                  /* 348 */
    u16 taps;                                   /* 34C */
    struct { u8 pad00[0xC]; SnowballMark *mark; } *onMap;       /* 350 */
};

enum { SNOWBALL_WAIT_AGAIN, SNOWBALL_ROLL, SNOWBALL_WAIT };

extern const void *vtTapSnowball[], *vtTapSnowballPart[];
extern const ObjectState gTapSnowballStates[3];
extern void *gSetups;                        /* the paths of the course */

extern fx32 fxSin(fx32 angle);          /* sine */
extern fx32 fxCos(fx32 angle);          /* cosine */
extern fx32 fxAtan2(fx32 y, fx32 x);      /* the angle of a direction */
extern void spriteSetFrame(void *sprite, s32 frame);
extern s32 divideS32(s32 a, s32 b);
extern void *mapGet(void);               /* the map */
extern void *mapFindMarker(void *map, void *object, s32 a, s32 b);

void tapSnowballRoll(TapSnowball *self);
void tapSnowballUpdateSound(TapSnowball *self);
void tapSnowballGrow(TapSnowball *self);
void tapSnowballFaceWay(TapSnowball *self);
void tapSnowballFindPath(TapSnowball *self);
void tapSnowballFollowPath(TapSnowball *self);

/* @implements ov3:020ED0BC ds tapSnowballStart */
void tapSnowballStart(TapSnowball *self)
{
    void *map;

    touchObjectStart(self);
    self->zoneSize = 0x333;
    self->zoneUp = 0;
    self->seenRange *= 8;
    modelLoad(&self->model, 0x36B);
    self->size = 0x1000;
    self->light = textureUse(0x3DF99785, 0);
    tapSnowballFindPath(self);
    self->rolling = 0;
    self->angle = 0;
    mapAdd(self, 0x756, 0x79F, 1, 1);
    map = mapGet();
    if (map)
        *(void **) &self->onMap = mapFindMarker(map, self, 0, 0);
    self->rot.y += 0x40000;
    objectSetBody(self, &self->body, 0xD, 0x666);
    colliderListAdd(gColliders, &self->body);
    BODY_FLAGS(&self->body) |= 2;
    objectSetState(self, gTapSnowballStates[SNOWBALL_WAIT]);
}

/* @implements ov3:020ED198 ds tapSnowballTapped */
void tapSnowballTapped(TapSnowball *self)
{
    if (touchIsPressed()) {
        fx32 up;

        self->taps++;
        if (self->taps == 1) {
            up = 0xB33;
            if (self->size > 0x2000)
                self->size >>= 1;
        } else {
            up = -0xB33;
        }
        objectListMakeOwn(gObjects, 0x41, 4, self->pos.x, self->pos.y + up, self->pos.z);
    }
}

/* @implements ov3:020ED200 ds tapSnowballNoHit */
void tapSnowballNoHit(TapSnowball *self, void *contact)
{
}

/* @implements ov3:020ED204 ds tapSnowballUpdate */
void tapSnowballUpdate(TapSnowball *self)
{
    objectCopyVec(&self->body.from, &self->pos);
    touchModelUpdate(self);
    objectCopyVec(&self->body.to, &self->pos);
}

/* @implements ov3:020ED238 ds tapSnowballStateWait */
void tapSnowballStateWait(TapSnowball *self)
{
    if (objectIsNewState(self)) {
        self->taps = 0;
        self->distance = 0;
        self->rolling = 0;
        self->showZone(FALSE);
        tapSnowballFollowPath(self);
        tapSnowballGrow(self);
        solidObjectSetBox(self, &self->pos, self->wide, self->high, self->deep);
    }
    if (self->rolling)
        objectSetState(self, gTapSnowballStates[SNOWBALL_ROLL]);
}

/* @implements ov3:020ED2A4 ds tapSnowballStateRoll
   the snowball's middle is laid on the ground under the path */
void tapSnowballStateRoll(TapSnowball *self)
{
    BOOL found;

    if (objectIsNewState(self))
        self->showZone(TRUE);
    tapSnowballFollowPath(self);
    self->pos.y += 0x2000;
    found = areaTreeFindGround(gGround->ground, &self->pos, &self->pos, 0, 0, 0);
    self->pos.y += self->radius;
    if (!found)
        self->pos.y -= 0x2000;
    self->matrix.m[3][1] = self->pos.y;
    tapSnowballRoll(self);
    solidObjectSetBox(self, &self->pos, self->wide, self->high, self->deep);
}

/* @implements ov3:020ED334 ds tapSnowballRoll
   one frame further; at the end of the path, or after two taps, it bursts and starts again */
void tapSnowballRoll(TapSnowball *self)
{
    Mtx43 turn;
    fx32 c;
    void *mark;

    touchObjectCheck(self, 0);
    tapSnowballGrow(self);
    tapSnowballFaceWay(self);
    self->distance += self->speed;
    self->angle += self->turn;
    c = fxCos(-self->angle);
    MTX_RotX43_(&turn, fxSin(-self->angle), c);
    MTX_Concat43(&turn, &self->matrix, &self->matrix);
    tapSnowballUpdateSound(self);
    mark = self->onMap->mark->sprite;
    if (mark)
        spriteSetFrame(mark, divideS32(gFrame, 3) & 7);
    if (self->distance > self->path.lengths[self->path.count - 2] || self->taps >= 2) {
        if (self->sound) {
            soundStop(self->sound);
            self->sound = 0;
            if (self->taps < 2) {
                s32 volume;

                objectListMakeOwn(gObjects, 0x41, 4, self->pos.x, self->pos.y - 0xB33, self->pos.z);
                volume = soundGetVolumeAt(0xC00, &self->pos, &gCameras->camera->pos, 0x640000, 3);
                if (volume > 0x143)
                    soundPlay(0x1F, volume, 2, 0, 0x40, 0x1000, 0, 0);
            } else {
                soundPlaySimple(0x1F, 0x1000, 4, 0);
            }
        }
        self->size = 0x1000;
        placedSetScale(self, 0x1000, 0x1000, 0x1000);
        objectSetState(self, gTapSnowballStates[SNOWBALL_WAIT_AGAIN]);
    }
}

/* @implements ov3:020ED4A8 ds tapSnowballDestroy */
TapSnowball *tapSnowballDestroy(TapSnowball *self)
{
    *(const void **) self = vtTapSnowball;
    self->vtDrawable = vtTapSnowballPart;
    modelDestroy(&self->model);
    mapRemove(self);
    splineDestroy(&self->path);
    touchModelDestroy2(self);
    return self;
}

/* @implements ov3:020ED4E0 ds tapSnowballDelete */
TapSnowball *tapSnowballDelete(TapSnowball *self)
{
    *(const void **) self = vtTapSnowball;
    self->vtDrawable = vtTapSnowballPart;
    modelDestroy(&self->model);
    mapRemove(self);
    splineDestroy(&self->path);
    touchModelDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020ED520 ds tapSnowballLetGo */
void tapSnowballLetGo(TapSnowball *self)
{
    self->rolling = 1;
}

/* @implements ov3:020ED52C ds tapSnowballUpdateSound
   the rolling is heard while the snowball is near enough */
void tapSnowballUpdateSound(TapSnowball *self)
{
    s32 volume = soundGetVolumeAt(0x800, &self->pos, &gCameras->camera->pos, 0x640000, 3);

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

/* @implements ov3:020ED5AC ds tapSnowballGrow
   up to four times its size; all that depends on the size follows */
void tapSnowballGrow(TapSnowball *self)
{
    if (self->size < 0x4000)
        self->size += 0x3D;
    placedSetScale(self, self->size, self->size, self->size);
    self->speed = FX_MulFunc(0x148, self->size);
    self->turn = FX_MulFunc(0x148, 0x8C000);
    self->shadowSize = FX_MulFunc(0xB33, self->size);
    self->wide = FX_MulFunc(0x2000, self->size);
    self->high = FX_MulFunc(0x2000, self->size);
    self->deep = FX_MulFunc(0x2000, self->size);
    self->radius = FX_MulFunc(0x666, self->size);
    self->body.radius = self->radius;
    self->zoneSize = FX_MulFunc(0x333, self->size);
}

/* @implements ov3:020ED674 ds tapSnowballFaceWay */
void tapSnowballFaceWay(TapSnowball *self)
{
    fx32 angle = 0x40000 - fxAtan2(self->matrix.m[2][2], self->matrix.m[2][0]);

    self->rot.y = angle + 0x80000;
}

/* @implements ov3:020ED694 ds tapSnowballFindPath */
void tapSnowballFindPath(TapSnowball *self)
{
    splineStartAtId(&self->path, ((s16 *) self->setup)[0xE], gSetups, 10);
}

/* @implements ov3:020ED6B4 ds tapSnowballFollowPath */
void tapSnowballFollowPath(TapSnowball *self)
{
    splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->matrix);
}

/* @implements ov3:020ED6D8 ds tapSnowballDraw */
void tapSnowballDraw(TapSnowball *self, u8 *view)
{
    if (self->rolling) {
        SHADOW_LIST(10) shadow;
        GXDLInfo list;
        ObjectLight light;

        drawListBegin(&list);
        textureGetState(self->light, &light);
        shadow.max = 10;
        shadowDraw(gGround->ground, &shadow, 0, &self->pos, self->shadowSize, &light, &list, 0, 0);
        modelBegin(&self->model, view + 0xC, &self->matrix, &list);
        drawListEnd(&list);
        if (self->list == -1) {
            keptListBegin(self->model.listSize + shadowListSize(10), &self->list, &list);
            modelFinish(&self->model, &list);
            keptListEnd(self->list, &list);
        }
        keptListDraw(self->list);
    }
}

/* @implements ov3:020ED790 ds tapSnowballDrawPart
   the drawing through its second table: self is 0x48 further there */
asm void tapSnowballDrawPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =tapSnowballDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
