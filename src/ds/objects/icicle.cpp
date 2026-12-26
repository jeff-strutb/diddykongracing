/* icicle.cpp: the icicle that hangs over the course. When the player comes to the point of the course before it, it
   shakes, can be tapped away for as long, then falls and lies on the ground until a racer breaks it. */
#include "ds.h"
#include "racecontrol.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"
#include "tapobject.h"

struct Icicle : TapFigure {
    u8 pad25C[4];
    u8 area[0x24];                              /* 260: its zone, a rectangle */
    ObjectBody body;                            /* 284 */
    u16 courseNode;                             /* 2C8: the point of the course it hangs behind */
    Vec home;                                   /* 2CC */
    fx32 height;                                /* 2D8: over the ground */
    s32 time;                                   /* 2DC */
};

typedef struct { u8 pad00[0x20]; ObjectBody *other; } IcicleContact;
typedef struct { u8 pad00[0x34]; Mtx43 matrix; } IcicleCamera;
typedef struct { u8 pad00[0x14]; u8 view[0x30]; s32 distance; } IcicleCourse;            /* of gGround */

enum { ICICLE_WAIT, ICICLE_BREAK_TAPPED, ICICLE_GONE, ICICLE_LIE, ICICLE_FALL, ICICLE_SHAKE, ICICLE_BREAK_HIT };

extern const void *vtIcicle[], *vtIciclePart[];       /* of the body */
extern const void *vtIciclePart2[], *vtIciclePart3[];
extern const ObjectState gIcicleStates[7];
extern Racer *gRacers[8];
extern void *gCoursePath;                        /* the course's points */

extern s32 coursePathFind(void *points, const Vec *pos);
extern BOOL projectToScreen(void *view, s32 distance, Vec *at, s32 *out, fx32 size, s32 *outSize);        /* to the screen */
extern BOOL drawIsMirrored(void);                /* the picture is a mirror's */
extern void touchAddArea(void *area);          /* on, off */
extern void touchRemoveArea(void *area);
extern void touchAreaSetEvent(void *area, void *zones, void *id);
extern void touchBoxInit(void *area);
extern void touchBoxSet(void *area, s32 x, s32 y, s32 toX, s32 toY);

/* @implements ov3:020EDFA0 ds icicleInit */
Icicle *icicleInit(Icicle *self)
{
    touchPictureInit(self);
    *(const void **) self = vtIciclePart2;
    self->vtDrawable = vtIciclePart3;
    touchBoxInit(self->area);
    colliderInit(&self->body);
    self->body.vt = vtShot;
    self->body.shape = 1;
    self->body.vt = vtIcicle;
    self->body.vt = vtIciclePart;
    return self;
}

/* @implements ov3:020EDFF4 ds icicleDestroy */
Icicle *icicleDestroy(Icicle *self)
{
    *(const void **) self = vtIciclePart2;
    self->vtDrawable = vtIciclePart3;
    self->showZone(FALSE);
    touchPictureDestroy2(self);
    return self;
}

/* @implements ov3:020EE01C ds icicleDelete */
Icicle *icicleDelete(Icicle *self)
{
    *(const void **) self = vtIciclePart2;
    self->vtDrawable = vtIciclePart3;
    self->showZone(FALSE);
    touchPictureDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EE048 ds icicleStart */
void icicleStart(Icicle *self)
{
    self->boxX = 0x2000;
    self->boxY = 0x2000;
    self->boxZ = 0x2000;
    self->seenRange = 0x384000;
    self->zoneSize = 0xC00;
    self->asset = 0x116D;
    touchPictureStart(self);
    self->zoneSize = 0xC00;
    self->zoneUp = 0x800;
    touchAreaSetEvent(self->area, gNodes, self->touchId);
    vecSet(&self->home, self->pos.x, self->pos.y, self->pos.z);
    self->zoneOn = 0;
    self->courseNode = coursePathFind(gCoursePath, &self->pos);
    objectSetBody(self, &self->body, 0x1B, 0x1000);
    bodyStandAt(&self->body, &self->pos, 0x4CD);
    colliderSetKind(&self->body, 7);
    BODY_FLAGS(&self->body) |= 2;
    colliderListAdd(gColliders, &self->body);
    Vec at = self->pos;
    at.y -= 0x4CD;
    areaTreeFindGround(gGround->ground, &at, &at, 0, 0, 0);
    self->height = self->pos.y - at.y;
    self->shown = 1;
    objectSetState(self, gIcicleStates[ICICLE_WAIT]);
}

/* @implements ov3:020EE194 ds iciclePlaySound */
void iciclePlaySound(Icicle *self)
{
    soundPlaySimple(0x113, soundGetVolumeFrom(0x1000, &self->pos, gCameras->camera), 3, 0);
}

/* @implements ov3:020EE1C0 ds iciclePlaceZone
   twice as high as it is wide */
BOOL iciclePlaceZone(Icicle *self, fx32 distance)
{
    Vec at;

    vecSet(&at, self->pos.x, self->zoneUp + self->pos.y, self->pos.z);
    if (projectToScreen(((IcicleCourse *) gGround)->view, ((IcicleCourse *) gGround)->distance, &at, &self->screenX,
                      self->zoneSize, &self->screenSize)) {
        s32 half = self->screenSize >> 1;
        s32 left = self->screenX - half;
        s32 top = self->screenY - self->screenSize;
        s32 right = self->screenX + half;
        s32 bottom = self->screenY + self->screenSize;

        if (drawIsMirrored())
            touchBoxSet(self->area, right, bottom, left, top);
        else
            touchBoxSet(self->area, left, top, right, bottom);
        return TRUE;
    }
    return FALSE;
}

/* @implements ov3:020EE25C ds icicleShowZone */
void icicleShowZone(Icicle *self, BOOL on)
{
    if (on) {
        if (!self->zoneOn)
            touchAddArea(self->area);
    } else {
        if (self->zoneOn)
            touchRemoveArea(self->area);
    }
    self->zoneOn = on;
}

/* @implements ov3:020EE294 ds icicleTapped */
void icicleTapped(Icicle *self)
{
    if (touchIsPressed()) {
        BODY_FLAGS(&self->body) |= 1;
        objectSetState(self, gIcicleStates[ICICLE_BREAK_TAPPED]);
    }
}

/* @implements ov3:020EE2BC ds icicleHit */
void icicleHit(Icicle *self, IcicleContact *contact)
{
    if (contact->other->kind == 7)
        objectSetState(self, gIcicleStates[ICICLE_BREAK_HIT]);
}

/* @implements ov3:020EE2D4 ds icicleStateWait */
void icicleStateWait(Icicle *self)
{
    if (objectIsNewState(self))
        self->showZone(FALSE);
    if (gRacers[0]->courseNode + 1 == self->courseNode)
        objectSetState(self, gIcicleStates[ICICLE_SHAKE]);
}

/* @implements ov3:020EE314 ds icicleStateShake
   to one side of the picture and to the other for ten frames */
void icicleStateShake(Icicle *self)
{
    const Mtx43 *view;
    fx32 x, z;

    if (objectIsNewState(self)) {
        self->showZone(TRUE);
        self->time = 0;
    }
    view = &((IcicleCamera *) gCameras->camera)->matrix;
    x = view->m[0][0];
    z = view->m[2][0];
    x >>= 2;
    z >>= 2;
    if (self->time & 1) {
        self->pos.x = self->home.x + x;
        self->pos.z = self->home.z + z;
    } else {
        self->pos.x = self->home.x - x;
        self->pos.z = self->home.z - z;
    }
    touchObjectCheck(self, 0);
    Vec at = self->pos;
    at.y -= 0x1000;
    solidObjectSetBox(self, &at, self->picture.width, self->picture.height, self->picture.width);
    self->time++;
    if (self->time >= 10)
        objectSetState(self, gIcicleStates[ICICLE_FALL]);
}

/* @implements ov3:020EE3D4 ds icicleStateFall */
void icicleStateFall(Icicle *self)
{
    Vec at;

    if (objectIsNewState(self))
        objectCopyVec(&self->pos, &self->home);
    objectCopyVec(&self->body.from, &self->pos);
    self->pos.y -= 0x733;
    if (self->home.y - self->pos.y >= self->height)
        objectSetState(self, gIcicleStates[ICICLE_LIE]);
    touchObjectCheck(self, 0);
    objectCopyVec(&at, &self->pos);
    at.y -= 0x1000;
    solidObjectSetBox(self, &at, self->picture.width, self->picture.height, self->picture.width);
    objectCopyVec(&self->body.to, &self->pos);
}

/* @implements ov3:020EE480 ds icicleStateLie */
void icicleStateLie(Icicle *self)
{
    touchObjectCheck(self, 0);
}

/* @implements ov3:020EE48C ds icicleStateBreak
   it flickers for ten frames */
void icicleStateBreak(Icicle *self)
{
    if (objectIsNewState(self)) {
        self->showZone(FALSE);
        colliderListTake(gColliders, &self->body);
        iciclePlaySound(self);
        self->time = 0;
    }
    self->shown = self->time & 1 ? 1 : 0;
    self->time++;
    if (self->time >= 10)
        objectSetState(self, gIcicleStates[ICICLE_GONE]);
}

/* @implements ov3:020EE4FC ds icicleStateGone */
void icicleStateGone(Icicle *self)
{
    objectKill(self);
}

extern void billboardDrawAt(TapPicture *picture, void *view, GXDLInfo *info, Vec *at);

/* @implements ov3:020EE504 ds icicleDraw */
void icicleDraw(Icicle *self, u8 *view)
{
    if (self->shown) {
        GXDLInfo list;

        drawListBegin(&list);
        billboardDrawAt(&self->picture, view, &list, &self->pos);
        drawListEnd(&list);
    }
}

/* @implements ov3:020EE538 ds icicleDrawPart
   the drawing through its second table: self is 0x48 further there */
asm void icicleDrawPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =icicleDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
