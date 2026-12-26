/* shot.cpp: the missile a racer fires, base of all that fly: it leaves the racer along a direction, keeps to the
   ground if it is that kind, draws a trail of smoke and explodes on a wall, on a racer or when its time is up. Between
   two machines the one that owns the shot tells the others whom it has hit. */
#include "ds.h"
#include "shot.h"

/* a racer as a shot sees him */
typedef struct {
    u8 pad00[0x10];
    s32 id;                                     /* 010 */
    u8 pad14[0xC];
    Vec pos;                                    /* 020 */
    u8 pad2C[0x95];
    u8 frozen;                                  /* 0C1 */
    u8 padC2[0x1C2];
    u32 hitFlags;                               /* 284: by what he was hit in this frame */
    s32 hitTime;                                /* 288 */
    CourseObject *hitBy;                        /* 28C */
} ShotTarget;

extern ShotTarget *gRacers[8];

extern "C" {

/* the steps, one constant for each place that names one; both are virtual functions of the missile */
typedef void (Shot::*ShotStep)();
extern const ShotStep shotStartFly, shotIsExploding, shotEndExplode, shotToldExplode, shotHitExplode,
    shotWallExplode, shotOldExplode;
const ShotStep shotWallExplode = &Shot::explode;
const ShotStep shotHitExplode = &Shot::explode;
const ShotStep shotToldExplode = &Shot::explode;
const ShotStep shotEndExplode = &Shot::explode;
const ShotStep shotIsExploding = &Shot::explode;
const ShotStep shotStartFly = &Shot::fly;
const ShotStep shotOldExplode = &Shot::explode;

extern u8 surfaceForShot[];

BOOL groundFind(const Vec *pos, fx32 *ground);
void shotStartSound(Shot *self);
void shotStopSound(Shot *self);
BOOL racerHasShield(ShotTarget *racer);
void aimFromAngles(Vec *out, fx32 rx, fx32 ry, fx32 rz);

void shotSetAngles(Shot *self, fx32 rx, fx32 ry, fx32 rz);
void shotSetBox(Shot *self);
fx32 shotGetGround(Shot *self, Vec *pos);
void shotInitCollider(Shot *self);
void shotCheckWalls(Shot *self, Vec *from, Vec *to);
void shotRemoveCollider(Shot *self);
void shotStartSmoke(Shot *self);
void shotMoveSmoke(Shot *self);
void shotEndSmoke(Shot *self);
void shotSmokeOn(ShotSmoke *self, fx32 scale);
void shotSmokeOff(ShotSmoke *self);

static inline void shotSetWay(Shot *self, fx32 x, fx32 y, fx32 z) {
    self->way.x = x;
    self->way.y = y;
    self->way.z = z;
    if (self->followsGround)
        self->way.y = 0;
    VEC_Normalize(&self->way, &self->way);
}

static inline ShotStep shotGetStep(Shot *self) {
    return (ShotStep) self->step;
}

static inline fx32 shotAbs(fx32 x) {
    fx32 sign = x >> 31;
    return (x ^ sign) - sign;
}

static inline void shotMessageInit(ObjectMessage *m, s32 id, u8 target, u8 shooter) {
    m->head = 0x2D;
    m->head |= 0x40;
    m->head |= 0x80;
    m->id = id;
    m->target = target;
    m->shooter = shooter;
}

/* @implements main:0202E97C ds shotMoveSound */
void shotMoveSound(Shot *self) {
    if (self->sound)
        soundSetPos(self->sound, &self->pos);
}

/* @implements main:0202E994 ds shotInitModel */
void shotInitModel(Shot *self, s32 file) {
    modelLoad(&self->model, file);
    self->material = textureUse(0x3DF99785, 0);
}

/* @implements main:0202E9B0 ds shotLaunch
   sends it off: whose it is, where to, how fast, and how far in front of its place it begins. It grows from nothing */
void shotLaunch(Shot *self, u32 owner, fx32 rx, fx32 ry, fx32 rz, fx32 speed, bool followsGround, fx32 ahead,
                bool isAnimated) {
    self->owner = owner;
    self->followsGround = followsGround;
    self->speed = speed;
    shotSetAngles(self, rx, ry, rz);
    if (ahead)
        VEC_MultAdd(ahead, &self->way, &self->pos, &self->pos);
    if (isAnimated)
        mapAdd(self, 0x976, 0x1283, 3, 1);
    self->rot.y = (fx32) (((s64) FX_Atan2Idx(self->way.x, -self->way.z) * 0x1680000 + 0x80000) >> 20);
    placedSetScale(self, 0, 0, 0);
    objectMakeMtx(self, &self->way, &self->mtx);
}

/* @implements main:0202EA58 ds shotEnd
   it explodes in the next frame */
void shotEnd(Shot *self) {
    objectSetState(self, (ObjectStep) shotEndExplode);
}

/* @implements main:0202EA68 ds shotAimAlong */
void shotAimAlong(Shot *self, Vec *way) {
    shotSetWay(self, way->x, way->y, way->z);
}

/* @implements main:0202EAA0 ds shotSetAngles */
void shotSetAngles(Shot *self, fx32 rx, fx32 ry, fx32 rz) {
    aimFromAngles(&self->way, rx, ry, rz);
    if (self->followsGround)
        self->way.y = 0;
    VEC_Normalize(&self->way, &self->way);
}

/* @implements main:0202EACC ds shotMessage
   another machine says that the shot has hit a racer: it goes to him and explodes there */
void shotMessage(Shot *self, ObjectMessage *m) {
    if (MESSAGE_KIND(m) == 0x2D) {
        BOOL flies = shotIsExploding != shotGetStep(self);
        if (flies) {
            ShotTarget *target = (ShotTarget *) objectListFindId(gObjects, m->target);
            const Vec *to;
            u32 flags;
            CourseObject *shooter = objectListFindId(gObjects, m->shooter);
            if (target) {
                self->collider.flags |= COLLIDER_OFF;
                to = &target->pos;
                self->pos.x = to->x;
                self->pos.y = to->y;
                self->pos.z = to->z;
                flags = self->hitFlags;
                flags |= target->hitFlags;
                target->hitFlags = flags;
                if (shooter)
                    target->hitBy = shooter;
                objectSetState(self, (ObjectStep) shotToldExplode);
            }
        }
    } else
        objectReceive(self, m);
}

/* @implements main:0202EB80 ds shotStart */
void shotStart(Shot *self) {
    shotInitModel(self, 0x693);
    shotInitCollider(self);
    objectSetState(self, (ObjectStep) shotStartFly);
    soundPlaySimple(0x2F, soundGetVolumeFrom(0xC00, &self->pos, gCameras->listener), 3, 0);
    shotStartSound(self);
}

/* @implements main:0202EBCC ds shotUpdate */
void shotUpdate(Shot *self) {
    (self->*self->step)();
    shotMoveSound(self);
    if (self->age++ > self->life)
        objectSetState(self, (ObjectStep) shotOldExplode);
}

/* @implements main:0202EC14 ds shotFollowGround
   bends the way so that the next place lies above the ground, unless the ground is too far off */
void shotFollowGround(Shot *self) {
    if (self->followsGround) {
        Vec next, way;
        fx32 off;
        vecSet(&way, self->way.x, 0, self->way.z);
        VEC_MultAdd(self->speed, &way, &self->pos, &next);
        next.y = shotGetGround(self, &next);
        if (next.y == 0) {
            next.y = self->pos.y;
            return;
        }
        off = shotAbs(self->pos.y - next.y);
        if (off < 0x1333) {
            if (off < 0x333)
                self->pos.y = next.y;
            VEC_Subtract(&next, &self->pos, &self->way);
            VEC_Normalize(&self->way, &self->way);
        }
    }
}

/* @implements main:0202ECA0 ds shotMove */
void shotMove(Shot *self) {
    VEC_MultAdd(self->speed, &self->way, &self->pos, &self->pos);
}

/* @implements main:0202ECB8 ds shotFly
   the step of a shot on its way; the smoke begins in its third frame */
void shotFly(Shot *self) {
    fx32 size = fxStep(self->scale.x, 0x2000, 0x4CD);
    placedSetScale(self, size, size, size);
    if (self->age == 2)
        shotStartSmoke(self);
    shotFollowGround(self);
    Vec from = self->pos;
    self->move();
    objectMakeMtx(self, &self->way, &self->mtx);
    shotCheckWalls(self, &from, &self->pos);
    shotSetBox(self);
    shotMoveSmoke(self);
}

/* @implements main:0202ED34 ds shotExplode
   the last step: the explosion, as loud as it is near, and the end of all that belongs to the shot */
void shotExplode(Shot *self) {
    s32 volume;
    fx32 distance;
    objectListMakeOwn(gObjects, 0x11A, 4, self->pos.x, self->pos.y, self->pos.z);
    volume = 0;
    distance = vecDistanceSquared(&self->pos, (Vec *) ((u8 *) gCameras->listener + 0x10));
    if (distance < 0x271000) {
        fx32 near = FX_ONE - FX_MulFunc(distance, 7);
        volume = fxClamp(FX_MulFunc(0x1800, near), 0, FX_ONE);
    }
    if (volume > 0)
        soundPlaySimple(0x1F, volume, 3, 0);
    shotRemoveCollider(self);
    shotEndSmoke(self);
    shotStopSound(self);
    mapRemove(self);
    objectKill(self);
}

/* @implements main:0202EDCC ds shotDraw */
void shotDraw(Shot *self, Camera *cam) {
    GXDLInfo l;
    drawListBegin(&l);
    modelBegin(&self->model, &cam->pos, &self->mtx, &l);
    drawListEnd(&l);
    if (self->list == -1) {
        keptListBegin(self->model.listSize, &self->list, &l);
        modelFinish(&self->model, &l);
        keptListEnd(self->list, &l);
    }
    keptListDraw(self->list);
}

/* @implements main:0202EE2C ds shotSetBox */
void shotSetBox(Shot *self) {
    solidObjectSetBox(self, &self->pos, 0x2800, 0x2800, 0x2800);
}

/* @implements main:0202EE40 ds shotGetGround
   the height a shot flies at over a place; the place's own where there is no ground */
fx32 shotGetGround(Shot *self, Vec *pos) {
    fx32 ground;
    if (groundFind(pos, &ground))
        return ground + 0x800;
    return pos->y;
}

/* @implements main:0202EE64 ds shotInitCollider */
void shotInitCollider(Shot *self) {
    objectSetBody(self, &self->collider, 0x15, 0x666);
    colliderSetKind(&self->collider, 4);
    colliderSetKind(&self->collider, 6);
    colliderSetKind(&self->collider, 5);
    colliderSetKind(&self->collider, 11);
    self->collider.flags |= COLLIDER_ON;
    colliderListAdd(gColliders, &self->collider);
}

/* @implements main:0202EEC4 ds shotCheckWalls
   the way of one frame: racers are looked for along it, and a wall ends the shot where it stands */
void shotCheckWalls(Shot *self, Vec *from, Vec *to) {
    self->collider.from.x = from->x;
    self->collider.from.y = from->y;
    self->collider.from.z = from->z;
    self->collider.to.x = to->x;
    self->collider.to.y = to->y;
    self->collider.to.z = to->z;
    if (self->hitsWalls) {
        GroundHits hits;
        surfaceHitsInit(&hits, 1, surfaceForShot);
        if (areaTreeHitBallLine(gGround->ground, from, to, 0x19A, &hits)) {
            Vec way;
            VEC_Subtract(to, from, &way);
            vecMultAdd64(hits.nearest, &way, from, &self->pos);
            self->collider.flags |= COLLIDER_OFF;
            objectSetState(self, (ObjectStep) shotWallExplode);
        }
    }
}

/* @implements main:0202EF74 ds shotRemoveCollider */
void shotRemoveCollider(Shot *self) {
    colliderListTake(gColliders, &self->collider);
}

/* @implements main:0202EF88 ds shotHit
   it ran into something. A racer who is not protected gets the hit, and the other machines are told. For its first
   two frames, and against the one who fired it, it does nothing */
void shotHit(Shot *self, ObjectContact *contact) {
    if (self->age > 1) {
        u32 owner = contact->other->owner;
        if (owner != self->owner || self->hitsOwner) {
            if (owner < 8 && !racerHasShield(gRacers[owner]) && gRacers[owner]->hitTime <= 0
                && !gRacers[owner]->frozen) {
                u32 flags = self->hitFlags;
                flags |= gRacers[owner]->hitFlags;
                gRacers[owner]->hitFlags = flags;
                gRacers[owner]->hitBy = self->shooter;
                if (playersAreMany() && self->isOurs) {
                    ObjectMessage m;
                    shotMessageInit(&m, self->id, owner, self->shooter->id);
                    netMessagesPost(gNet, &m, sizeof(m), 0xFFFF);
                }
            }
            self->collider.flags |= COLLIDER_OFF;
            objectSetState(self, (ObjectStep) shotHitExplode);
        }
    }
}

/* @implements main:0202F060 ds shotStartSmoke */
void shotStartSmoke(Shot *self) {
    if (!self->smoke) {
        self->smoke = (ShotSmoke *) objectListMakeOwn(gObjects, 0x11B, 4, self->pos.x, self->pos.y, self->pos.z);
        shotSmokeOn(self->smoke, 0x2000);
    }
}

/* @implements main:0202F0A4 ds shotMoveSmoke */
void shotMoveSmoke(Shot *self) {
    if (self->smoke)
        placedSetPos(self->smoke, self->pos.x, self->pos.y, self->pos.z);
}

/* @implements main:0202F0BC ds shotEndSmoke
   the smoke stays until its last cloud is gone */
void shotEndSmoke(Shot *self) {
    if (self->smoke) {
        shotSmokeOff(self->smoke);
        self->smoke = NULL;
    }
}

}
