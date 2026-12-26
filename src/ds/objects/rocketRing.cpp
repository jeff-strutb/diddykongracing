/* rocketRing.cpp: three rockets that circle around a racer. When another racer is near and in front of one of them, that
   rocket leaves the ring and is after him. */
#include "homing.h"

typedef struct { s32 f00, f04, f08, f0C; } Plane;

typedef struct { s32 id; s32 time; } RecentTarget;      /* -1 free */

typedef struct {
    Vec way;                                    /* 00: where it points */
    Vec place;                                  /* 0C */
    s32 id;                                     /* 18: -1 it is gone */
    s32 angle;                                  /* 1C: 65536 to a turn */
} RingRocket;                                   /* 20 */

struct RocketRing : Actor {
    RecentTarget recent[2];                     /* 48: not shot at again for two seconds */
    RingRocket rocket[3];                       /* 58 */
    u8 objects[0x38];                           /* B8: a list of objects of its own */
    ShotRacer *owner;                           /* F0 */
    fx32 cosine;                                /* F4: of the angle in which a rocket sees somebody */
    fx32 range;                                 /* F8: squared */
    u16 wait;                                   /* FC: until the next one may go */
    u16 fFE;
    s32 sound;                                  /* 100 */
};

extern const ActorState ringRocketStateHold, ringRocketStateChase;
extern u8 vtRing[];
extern void *gTrack;                        /* the course */
extern const s16 FX_SinCosTable_[];

extern "C" {

BOOL areaTreeIsClear(void *course, const Vec *from, const Vec *to);       /* nothing between them */
void objectListDestroy(void *objects);
void objectListUpdate(void *objects, s32 a);       /* their update */
void objectListEmpty(void *objects);
s32 objectListFindKind(void *objects, s32 kind);     /* one of this kind, or none */
void planeSet(Plane *plane, Vec *at, Vec *normal);
s32 planeGetSide(Plane *plane, Vec *at);       /* 2 in front */
BOOL racerCanBeHit(ShotRacer *racer);           /* can be aimed at */

void ringPlace(RocketRing *self, s32 angle, Vec *place, Vec *way, Mtx43 *m);
BOOL ringAttack(RocketRing *self);

/* @implements main:02025534 ds ringRocketStart */
void ringRocketStart(HomingShot *self)
{
    shotInitModel(self, 0x693);
    self->hitsWalls = 1;
    self->followsGround = 0;
    self->targetId = -1;
    self->u.orbit.followsLater = 0;
    self->steer = 0;
    shotInitCollider(self);
    objectSetState(self, ringRocketStateHold);
}

/* @implements main:0202557C ds ringRocketUpdate */
void ringRocketUpdate(HomingShot *self)
{
    guidedMissileUpdate(self);
    missileMoveHum(self);
}

/* @implements main:0202558C ds ringRocketSet */
void ringRocketSet(HomingShot *self, Vec *place, Vec *way)
{
    self->u.orbit.place.x = place->x;
    self->u.orbit.place.y = place->y;
    self->u.orbit.place.z = place->z;
    shotAimAlong(self, way);
}

/* @implements main:020255AC ds ringRocketHold
   state: where the ring wants it; its time does not run */
void ringRocketHold(HomingShot *self)
{
    self->age = 0;
    {
        Vec from = self->pos;
        self->pos.x = self->u.orbit.place.x;
        self->pos.y = self->u.orbit.place.y;
        self->pos.z = self->u.orbit.place.z;
        shotCheckWalls(self, &from, &self->pos);
    }
    objectMakeMtx(self, &self->way, &self->matrix);
    shotSetBox(self);
}

/* @implements main:02025608 ds ringRocketLetGo */
void ringRocketLetGo(HomingShot *self, ShotRacer *target)
{
    if (self->owner == playersGetLocal()) {
        self->mark = (TargetMark *) objectListMakeOwn(gObjects, 0x150, 4, 0, 0, 0);
        targetMarkSet(self->mark, target);
    }
    self->targetId = target->id;
    self->followsGround = self->u.orbit.followsLater;
    soundPlaySimple(0x2F, soundGetVolumeFrom(0x1000, &self->pos, gCameras->camera), 3, 0);
    mapAdd(self, 0x976, 0x1283, 3, 1);
    shotStartSmoke(self);
    missileStartHum(self);
    objectSetState(self, ringRocketStateChase);
}

/* @implements main:020256AC ds ringRocketChase
   state */
void ringRocketChase(HomingShot *self)
{
    self->speed = fxStep(self->speed, self->u.orbit.wantedSpeed, 0x29);
    self->steerStep = 0xCD;
    guidedMissileHunt(self);
}

/* @implements main:020256D8 ds ringRocketExplode
   state */
void ringRocketExplode(HomingShot *self)
{
    guidedMissileExplode(self);
    missileStopHum(self);
}

/* @implements main:020256E8 ds ringDestroy */
RocketRing *ringDestroy(RocketRing *self)
{
    *(void **) self = vtRing;
    objectListEmpty(self->objects);
    objectListDestroy(self->objects);
    objectDestroy2(self);
    return self;
}

/* @implements main:02025710 ds ringDelete */
RocketRing *ringDelete(RocketRing *self)
{
    *(void **) self = vtRing;
    objectListEmpty(self->objects);
    objectListDestroy(self->objects);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0202573C ds ringStart */
void ringStart(RocketRing *self)
{
    s32 i;

    MI_CpuFill8(self->recent, 0, sizeof(self->recent));
    MI_CpuFill8(self->rocket, 0, sizeof(self->rocket));
    for (i = 0; i < 2; i++)
        self->recent[i].id = -1;
    self->owner = NULL;
    self->cosine = 0;
    self->range = 0;
    self->wait = 10;
    self->sound = 0;
}

/* @implements main:02025788 ds ringUpdate
   the rockets go round, all explode when their owner is at the finish; it is gone when none is left */
void ringUpdate(RocketRing *self)
{
    Mtx43 m;
    s32 volume;
    u16 left;
    s32 i;

    mtx43FromAngles(&m, &self->owner->rot, 3);
    placedGetPos(self->owner, &self->pos.x, &self->pos.y, &self->pos.z);
    volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->camera);
    if (volume > 0) {
        if (self->sound)
            soundSetVolume(self->sound, volume);
        else
            self->sound = soundPlaySimple(0x31, volume, 2, 0);
    } else if (self->sound) {
        soundStop(self->sound);
        self->sound = 0;
    }
    left = 0;
    for (i = 0; i < 3; i++) {
        if (self->rocket[i].id != -1) {
            HomingShot *rocket = (HomingShot *) objectListFindId(self->objects, self->rocket[i].id);
            if (rocket == NULL) {
                self->rocket[i].id = -1;
            } else {
                left++;
                self->rocket[i].angle += 0x666;
                if (self->rocket[i].angle > 0x10000)
                    self->rocket[i].angle -= 0x10000;
                ringPlace(self, self->rocket[i].angle, &self->rocket[i].place, &self->rocket[i].way, &m);
                ringRocketSet(rocket, &self->rocket[i].place, &self->rocket[i].way);
                if (self->owner->finished)
                    shotEnd(rocket);
            }
        }
    }
    if (left == 0) {
        if (self->sound) {
            soundStop(self->sound);
            self->sound = 0;
        }
        if (!objectListFindKind(self->objects, 0x14B))
            objectKill(self);
    } else {
        for (s32 j = 0; j < 2; j++) {
            if (self->recent[j].id != -1 && --self->recent[j].time == 0)
                self->recent[j].id = -1;
        }
        if (self->wait)
            self->wait--;
        else if (ringAttack(self))
            self->wait = 10;
    }
    objectListUpdate(self->objects, 0);
}

static inline void ringVecSet(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements main:02025934 ds ringPlace
   the place on the circle, half a unit up, and the way round it, turned as the owner is */
void ringPlace(RocketRing *self, s32 angle, Vec *place, Vec *way, Mtx43 *m)
{
    Vec off, along, turned;
    fx32 sine = FX_MulFunc(0x99A, FX_SinCosTable_[((u16) angle >> 4) * 2]);
    fx32 cosine = FX_MulFunc(0x99A, FX_SinCosTable_[((u16) angle >> 4) * 2 + 1]);

    ringVecSet(&off, cosine, 0x800, sine);
    ringVecSet(&along, -sine, 0, cosine);
    MTX_MultVec43(&along, m, way);
    MTX_MultVec43(&off, m, &turned);
    VEC_Add(&self->pos, &turned, place);
}

/* @implements main:020259A4 ds ringSetOwner
   makes the three rockets, 120 degrees apart */
void ringSetOwner(RocketRing *self, s32 owner, fx32 speed, bool followsGround, fx32 range, fx32 cosine)
{
    Mtx43 m;
    s32 i;

    self->owner = (ShotRacer *) objectListFindId(gObjects, owner);
    mtx43FromAngles(&m, &self->owner->rot, 3);
    placedGetPos(self->owner, &self->pos.x, &self->pos.y, &self->pos.z);
    self->cosine = cosine;
    self->range = FX_MUL(range, range);
    for (i = 0; i < 3; i++) {
        HomingShot *rocket = (HomingShot *) objectListMakeOwn(self->objects, 0x14B, 4, self->pos.x, self->pos.y, self->pos.z);
        self->rocket[i].id = rocket->id;
        rocket->speed = 0xB33;
        rocket->u.orbit.wantedSpeed = speed;
        rocket->owner = owner;
        rocket->followsGround = 0;
        rocket->u.orbit.followsLater = followsGround;
        missileSetSteer(rocket, 0x1000);
        self->rocket[i].angle = (u16) (((s64) ((i * 120) << 12) * 0xB60B60B60BLL + 0x80000000000LL) >> 44);
        ringPlace(self, self->rocket[i].angle, &self->rocket[i].place, &self->rocket[i].way, &m);
        ringRocketSet(rocket, &self->rocket[i].place, &self->rocket[i].way);
    }
}

/* @implements main:02025AD0 ds ringAttack
   the nearest racer that one of the rockets sees gets it; TRUE if there is one */
BOOL ringAttack(RocketRing *self)
{
    Vec from;
    fx32 best = 0x7FFFFFFF;
    ShotRacer *target = NULL;
    ShotRacer *racer;
    s32 bestRocket = -1;
    s32 i;

    from.x = self->pos.x;
    from.y = self->pos.y;
    from.z = self->pos.z;
    from.y += 0x333;
    for (i = 0; i < 8; i++) {
        racer = gRacers[i];
        if (racer == NULL || racer->id == self->owner->id || !racerCanBeHit(racer))
            continue;
        BOOL isRecent = FALSE;
        for (s32 k = 0; k < 2; k++) {
            s32 id = self->recent[k].id;
            if (id == racer->id) {
                isRecent = TRUE;
                break;
            }
        }
        if (!isRecent) {
            fx32 distance = vecDistanceSquared(&racer->pos, &self->pos);
            if (distance < self->range && distance < best) {
                s32 which = -1;
                for (s32 j = 0; j < 3; j++) {
                    if (self->rocket[j].id != -1) {
                        Plane plane;
                        planeSet(&plane, &self->rocket[j].place, &self->rocket[j].way);
                        if (planeGetSide(&plane, &racer->pos) == 2) {
                            Vec off, way;
                            VEC_Subtract(&racer->pos, &self->rocket[j].place, &off);
                            VEC_Normalize(&off, &way);
                            if (VEC_DotProduct(&self->rocket[j].way, &way) > self->cosine) {
                                which = j;
                                break;
                            }
                        }
                    }
                }
                if (which != -1) {
                    Vec to;
                    const Vec *pos = &racer->pos;
                    to.x = pos->x;
                    to.y = pos->y;
                    to.z = pos->z;
                    to.y += 0x333;
                    if (areaTreeIsClear(gTrack, &from, &to) == TRUE) {
                        bestRocket = which;
                        best = distance;
                        target = racer;
                    }
                }
            }
        }
    }
    if (target) {
        ringRocketLetGo((HomingShot *) objectListFindId(self->objects, self->rocket[bestRocket].id), target);
        for (s32 k = 0; k < 2; k++) {
            if (self->recent[k].id == -1) {
                self->recent[k].id = target->id;
                self->recent[k].time = 120;
                break;
            }
        }
        self->rocket[bestRocket].id = -1;
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02025CA0 ds ringGetOwnerId */
s32 ringGetOwnerId(RocketRing *self)
{
    return self->owner->id;
}

/* @implements main:02025CA8 ds ringRocketDestroy */
HomingShot *ringRocketDestroy(HomingShot *self)
{
    missileDestroyBase(self);
    return self;
}

/* @implements main:02025CB4 ds ringRocketDelete */
HomingShot *ringRocketDelete(HomingShot *self)
{
    missileDestroyBase(self);
    objectFree(self);
    return self;
}

}
