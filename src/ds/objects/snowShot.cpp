/* snowShot.cpp: the snowball that is thrown at the player. It waits where it is until it is let go, flies to where the
   player will be, in one straight line or in hops, and is over when it meets the ground or him. A tap bursts it. */
#include "ds.h"
#include "racecontrol.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"
#include "tapobject.h"
#include "random.h"

struct SnowShot : TapFigure {
    void *light;                                /* 25C: of the shadow */
    s32 cleared;                                /* 260: set to 0 when it is made; nothing reads it */
    u8 pad264;
    u8 wasTapped;                               /* 265: and the pen is still down */
    u8 letGo;                                   /* 266 */
    u8 hasHit;                                  /* 267 */
    u16 frame;                                  /* 268: 1 burst */
    TapFlip flip;                               /* 26C */
    s32 wait;                                   /* 278 */
    Vec home;                                   /* 27C */
    Vec step;                                   /* 288: the way of a frame */
    fx32 part;                                  /* 294: of the way; 1 where the player was to be */
    fx32 partStep;                              /* 298 */
    fx32 hop;                                   /* 29C: how high it is over the line */
    fx32 lastHop;                               /* 2A0 */
    u8 isFar;                                   /* 2A4 */
    u8 hops;                                    /* 2A5: if the level's file says so */
    fx32 length;                                /* 2A8 */
    ObjectBody body;                            /* 2AC */

    void snowShotStateWait();
    void snowShotStateFly();
    void snowShotStateBurst();
};                                              /* 2F0 */

/* what a body calls: of the body it met, and of its own object */
struct MeetingBody {
    virtual void v00();
    virtual void v04();
    virtual void meetProp(ObjectBody *body);    /* +08 */
};
struct MeetingObject {
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C();
    virtual void meet(ObjectBody *body, void *other);           /* +10 */
    virtual void hit(void *contact);            /* +14 */
};
typedef struct { u8 pad00[0x20]; ObjectBody *other; } SnowContact;


extern const void *vtIcicle[], *vtIciclePart[];       /* of the body */
extern const void *vtSnowShot[], *vtSnowShotPart[];
/* The states it is put into or compared with, one constant for each place that names one. */
typedef void (SnowShot::*SnowShotState)();
static inline SnowShotState snowShotState(SnowShot *self) { return (SnowShotState) self->state; }
extern const SnowShotState snowShotStartWait, snowShotHitWait, snowShotBurstWait, snowShotMissedWait, snowShotGroundWait,
    snowShotSlowWait, snowShotWaitFly, snowShotTappedBurst, snowShotIsBurst;
const SnowShotState snowShotTappedBurst = &SnowShot::snowShotStateBurst;
const SnowShotState snowShotWaitFly = &SnowShot::snowShotStateFly;
const SnowShotState snowShotSlowWait = &SnowShot::snowShotStateWait;
const SnowShotState snowShotGroundWait = &SnowShot::snowShotStateWait;
const SnowShotState snowShotMissedWait = &SnowShot::snowShotStateWait;
const SnowShotState snowShotBurstWait = &SnowShot::snowShotStateWait;
const SnowShotState snowShotHitWait = &SnowShot::snowShotStateWait;
const SnowShotState snowShotStartWait = &SnowShot::snowShotStateWait;
const SnowShotState snowShotIsBurst = &SnowShot::snowShotStateBurst;
extern Racer *gRacers[8];

extern void touchAddStackedArea(void *zone);          /* on, off */
extern void touchRemoveStackedArea(void *zone);
extern void vecScale(fx32 by, const Vec *v, Vec *out);
extern fx32 fxBump(fx32 a, fx32 b, fx32 t);
extern fx32 vecLengthSquared(const Vec *v);

void snowShotPlaySound(SnowShot *self, BOOL tapped);
void snowShotSetZone(SnowShot *self, BOOL on);

/* @implements ov3:020ED7AC ds snowShotInit */
SnowShot *snowShotInit(SnowShot *self)
{
    touchPictureInit(self);
    *(const void **) self = vtSnowShot;
    self->vtDrawable = vtSnowShotPart;
    colliderInit(&self->body);
    self->body.vt = vtShot;
    self->body.shape = 1;
    self->body.vt = vtIcicle;
    self->body.vt = vtIciclePart;
    self->wasTapped = 0;
    self->cleared = 0;
    return self;
}

/* @implements ov3:020ED804 ds snowShotDestroy */
SnowShot *snowShotDestroy(SnowShot *self)
{
    *(const void **) self = vtSnowShot;
    self->vtDrawable = vtSnowShotPart;
    colliderListTake(gColliders, &self->body);
    texFlipDestroy(&self->flip);
    touchPictureDestroy2(self);
    return self;
}

/* @implements ov3:020ED840 ds snowShotDelete */
SnowShot *snowShotDelete(SnowShot *self)
{
    *(const void **) self = vtSnowShot;
    self->vtDrawable = vtSnowShotPart;
    colliderListTake(gColliders, &self->body);
    texFlipDestroy(&self->flip);
    touchPictureDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020ED880 ds snowShotStart */
void snowShotStart(SnowShot *self)
{
    self->hops = ((s32 *) self->setup)[5] ? 1 : 0;
    texFlipInit(&self->flip, assetGet(0x1441), 0);
    self->frame = 0;
    self->boxX = 0x2000;
    self->boxY = 0x2000;
    self->boxZ = 0x2000;
    self->seenRange = 0x384000;
    self->zoneSize = 0x666;
    self->asset = 0x113E;
    touchPictureStart(self);
    self->zoneSize = 0x666;
    self->zoneUp = 0;
    self->light = textureUse(0x3DF99785, 0);
    vecSet(&self->home, self->pos.x, self->pos.y, self->pos.z);
    self->zoneOn = 0;
    self->hasHit = 0;
    objectSetBody(self, &self->body, 0x1A, 0x4CD);
    objectCopyVec(&self->body.from, &self->pos);
    objectCopyVec(&self->body.to, &self->pos);
    colliderSetKind(&self->body, 4);
    colliderSetKind(&self->body, 7);
    colliderSetKind(&self->body, 0xB);
    BODY_FLAGS(&self->body) |= 2;
    colliderListAdd(gColliders, &self->body);
    objectSetState(self, (ObjectState) snowShotStartWait);
}

/* @implements ov3:020ED9C8 ds snowShotLetGo */
void snowShotLetGo(SnowShot *self)
{
    self->letGo = 1;
}

/* @implements ov3:020ED9D4 ds snowShotHit */
void snowShotHit(SnowShot *self, SnowContact *contact)
{
    s32 player = contact->other->id;

    if (player == playersGetLocal()) {
        snowShotPlaySound(self, FALSE);
        gRacers[playersGetLocal()]->hits |= 2;
        self->hasHit = 1;
        objectSetState(self, (ObjectState) snowShotHitWait);
    }
}

/* @implements ov3:020EDA1C ds snowShotPlaySound */
void snowShotPlaySound(SnowShot *self, BOOL tapped)
{
    s32 volume, group;

    if (tapped) {
        group = 4;
        volume = 0x1000;
    } else {
        group = 3;
        volume = soundGetVolumeFrom(0xC00, &self->pos, gCameras->camera);
    }
    soundPlaySimple(0x1F, volume, group, 0);
}

/* @implements ov3:020EDA50 ds snowShotSetZone */
void snowShotSetZone(SnowShot *self, BOOL on)
{
    if (on) {
        if (!self->zoneOn)
            touchAddStackedArea(self->zone);
    } else {
        if (self->zoneOn)
            touchRemoveStackedArea(self->zone);
    }
    self->zoneOn = on;
}

static inline BOOL snowShotIsTapped(SnowShot *self)
{
    return touchIsPressed() && snowShotIsBurst != snowShotState(self);
}

/* @implements ov3:020EDA88 ds snowShotTapped */
void snowShotTapped(SnowShot *self)
{
    if (snowShotIsTapped(self)) {
        snowShotPlaySound(self, TRUE);
        self->frame = 1;
        self->wasTapped = 1;
        objectSetState(self, (ObjectState) snowShotTappedBurst);
    }
}

/* @implements ov3:020EDAF4 ds snowShotStateWait
   five seconds after it hit the player, otherwise 20 or 30 frames */
void snowShotStateWait(SnowShot *self)
{
    if (objectIsNewState(self)) {
        snowShotSetZone(self, FALSE);
        self->shown = 0;
        vecSet(&self->pos, self->home.x, self->home.y, self->home.z);
        objectCopyVec(&self->body.from, &self->home);
        objectCopyVec(&self->body.to, &self->home);
        if (self->hasHit) {
            self->wait = 150;
            self->hasHit = 0;
        } else {
            self->wait = randomBelow(&gRandom, 2) * 10 + 20;
        }
        self->frame = 0;
        self->letGo = 0;
    }
    self->wait--;
    if (self->letGo && self->wait <= 0)
        objectSetState(self, (ObjectState) snowShotWaitFly);
}

/* @implements ov3:020EDBF4 ds snowShotStateFly
   it aims at where the player will be after 35 frames at his speed, and is there after as many */
void snowShotStateFly(SnowShot *self)
{
    Vec at, speed, to, way, probe;

    if (objectIsNewState(self)) {
        Racer *racer;
        fx32 length, share;

        snowShotSetZone(self, TRUE);
        racer = gRacers[playersGetLocal()];
        if (racer->speed <= 0x52) {
            objectSetState(self, (ObjectState) snowShotSlowWait);
            return;
        }
        self->shown = 1;
        placedGetPos(racer, &at.x, &at.y, &at.z);
        vecSet(&speed, racer->velocity.x >> 4, racer->velocity.y >> 4, racer->velocity.z >> 4);
        VEC_MultAdd(0x23000, &speed, &at, &to);
        to.y += 0x1000;
        if (!areaTreeFindGround(gGround->ground, &to, &to, 0, 0, 0))
            to.y -= 0x1000;
        to.y += 0xCCD;
        VEC_Subtract(&to, &self->pos, &way);
        length = FX_Sqrt(vecLengthSquared(&way));
        self->length = length;
        VEC_Normalize(&way, &way);
        share = FX_Div(length, 0x23000);
        FX_DivAsync(0x1000, length);
        vecScale(share, &way, &self->step);
        if (length > 0x19000) {
            self->isFar = 1;
            self->partStep = FX_GetDivResult();
            self->lastHop = 0x8F;
        } else {
            self->isFar = 0;
            self->hop = 0;
        }
        self->part = 0;
    }
    objectCopyVec(&self->body.from, &self->pos);
    if (self->isFar && self->hops) {
        self->pos.y -= self->hop;
        if (self->part <= 0x1000) {
            self->hop = fxBump(0, 0x1000, self->part);
            if (self->hop != 0)
                self->lastHop = self->hop;
        } else {
            self->hop -= self->lastHop;
        }
        self->part += self->partStep;
    }
    VEC_Add(&self->pos, &self->step, &self->pos);
    self->pos.y += self->hop;
    touchObjectCheck(self, 0);
    objectCopyVec(&probe, &self->pos);
    probe.y += 0x1000;
    if (areaTreeFindGround(gGround->ground, &probe, &probe, 0, 0, 0) && self->pos.y - probe.y < 0) {
        snowShotPlaySound(self, FALSE);
        objectSetState(self, (ObjectState) snowShotGroundWait);
    } else if (self->part >= 0x2000) {
        objectSetState(self, (ObjectState) snowShotMissedWait);
    }
    objectCopyVec(&probe, &self->pos);
    probe.y -= 0x1000;
    solidObjectSetBox(self, &probe, self->picture.width, self->picture.height, self->picture.width);
    objectCopyVec(&self->body.to, &self->pos);
}

/* @implements ov3:020EDE78 ds snowShotStateBurst */
void snowShotStateBurst(SnowShot *self)
{
    if (objectIsNewState(self))
        self->wait = 11;
    if (!touchIsDown())
        self->wasTapped = 0;
    if (--self->wait <= 0)
        objectSetState(self, (ObjectState) snowShotBurstWait);
}

/* @implements ov3:020EDEC0 ds snowShotDraw */
void snowShotDraw(SnowShot *self, u8 *view)
{
    if (self->shown) {
        SHADOW_LIST(8) shadow;
        GXDLInfo list;
        ObjectLight light;

        drawListBegin(&list);
        texFlipSetFrame(&self->flip, &light, self->frame);
        billboardDraw(view + 0xC, &list, &self->pos, self->picture.width, self->picture.height, 0, &light);
        textureGetState(self->light, &light);
        shadow.max = 8;
        shadowDraw(gGround->ground, &shadow, 0, &self->pos, 0x99A, &light, &list, 0, 0);
        drawListEnd(&list);
    }
}

/* @implements ov3:020EDF54 ds propBodyMeet
   for the snowball and the icicle: the other body is told what kind this one is */
void propBodyMeet(ObjectBody *self, MeetingBody *other)
{
    other->meetProp(self);
}

/* @implements ov3:020EDF64 ds propBodyHit */
void propBodyHit(ObjectBody *self, void *contact)
{
    ((MeetingObject *) self->owner)->hit(contact);
}

/* @implements ov3:020EDF70 ds propBodyMeetObject */
void propBodyMeetObject(ObjectBody *self, void *other)
{
    ((MeetingObject *) self->owner)->meet(self, other);
}

/* @implements ov3:020EDF84 ds snowShotDrawPart
   the drawing through its second table: self is 0x48 further there */
asm void snowShotDrawPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =snowShotDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
