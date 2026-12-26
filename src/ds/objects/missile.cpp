/* missile.cpp: the shots that turn after somebody, all built on the shot: one that follows the course from place to place;
   the guided missile, which looks for a racer in a cone ahead of it and then steers at him; the patroller, which follows
   the course until it finds a racer before it. The machine whose player fired one chooses the target and tells the
   others. */
#include "ds.h"
#include "pickup.h"

extern "C" {

struct Missile : CourseObject {
    virtual void fly();                         /* +34 */
    virtual void explode();                     /* +38 */
    virtual void move();                        /* +3C */
    virtual void draw(Camera *cam);             /* +40 */
    virtual void launch(u32 owner, fx32 rx, fx32 ry, fx32 rz, fx32 speed, bool followsGround, fx32 ahead,
                        bool isAnimated);       /* +44 */
    CourseObject *shooter;                      /* 078 */
    u8 pad7C[0xA0];
    s32 owner;                                  /* 11C: the number of the racer who fired it */
    Vec way;                                    /* 120: its direction, of length one */
    fx32 speed;                                 /* 12C */
    u16 age;                                    /* 130: frames */
    u32 life;                                   /* 134 */
    _Bool followsGround;                        /* 138 */
    _Bool hitsWalls;                            /* 139 */
    _Bool hitsOwner;                            /* 13A */
    _Bool isOurs;                               /* 13B */
    u32 hitFlags;                               /* 13C */
    s32 flySound;                               /* 140 */
    fx32 range;                                 /* 144: how far it sees */
    fx32 cosine;                                /* 148: of the cone it sees in */
    fx32 steerMost;                             /* 14C: how much of its way it gives up for the target's in a frame */
    fx32 steer;                                 /* 150: the same now */
    fx32 steerStep;                             /* 154 */
    s32 target;                                 /* 158: the number of the object, -1 none */
    s32 hum;                                    /* 15C: a sound */
};

struct PathMissile : Missile {
    Vec nextPos;                                /* 160 */
    s32 place;                                  /* 16C: the last one of the course it came by */
};

struct GuidedMissile : Missile {
    CourseObject *mark;                         /* 160: the sight on the target */
    u8 showsMark;                               /* 164 */
};

struct Patroller : PathMissile {
    CourseObject *prey;                         /* 170 */
};

typedef struct { u8 pad00[4]; Vec pos; } PathItem;

typedef struct { Vec ahead; fx32 plane; fx32 cosine; fx32 range; } AimCone;
typedef struct { Vec ahead; fx32 plane; fx32 range; } AimHalf;
typedef s32 (*AimTest)(void *self, void *object, void *aim);

/* steer at what the other machine named, look for somebody, steer at him; then the same for the patroller */
extern const ObjectStep gMissileSteps[5];
extern u8 vtPathMissile[], vtPathMissilePart[], vtMissile[], vtMissilePart[], vtGuidedMissile[], vtGuidedMissilePart[];
extern u8 vtPatroller[], vtPatrollerPart[];
extern void *gCoursePath;                        /* the places of the course */

extern void *shotInit(void *self);         /* a shot is made */
extern void *shotDestroyBase(void *self);         /* and unmade */
extern void shotStart(void *self);
extern void shotUpdate(void *self);
extern void shotFly(void *self);
extern void shotExplode(void *self);
extern void shotMessage(void *self, ObjectMessage *m);
extern fx32 shotGetGround(void *self, Vec *pos);
extern s32 soundPlayAt(s16 sound, s32 volume, s32 a, const Vec *pos, s32 loop);
extern void planeSet(void *plane, const Vec *at, const Vec *ahead);
extern void *aimFindRacer(void *self, AimTest test, void *aim);
extern void *aimFindObject(void *objects, void *self, AimTest test, void *aim);
extern s32 aimAtRacerInCone(void *self, void *racer, void *aim);
extern s32 aimAtObjectInCone(void *self, void *object, void *aim);
extern s32 aimAtRacerAhead(void *self, void *racer, void *aim);
extern void targetMarkSet(CourseObject *mark, void *racer);
extern BOOL sceneIsBoss(s32 track);
extern s32 coursePathSide(void *path, s32 place, const Vec *pos);               /* 1 behind it, 2 past it */
extern s32 coursePathNext(void *path, s32 place);
extern s32 coursePathPrevious(void *path, s32 place);
extern PathItem *coursePathFindItem(void *path, s32 place, s32 kind);
extern void mapRemoveFixed(void *self);
extern void vecScale(fx32 by, const Vec *v, Vec *out);
extern BOOL vecIsZero(const Vec *v);

void missileStopHum(Missile *self);
void pathMissileFindPlace(PathMissile *self);

#define SHOOTER_PLACE(self) (*(u16 *) ((u8 *) (self)->shooter + 0x8A))

static inline void missileSetVec(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

/* turns the way toward another by the share now used */
static inline void missileTurn(Missile *self, Vec *to)
{
    Vec rest, part;

    VEC_Normalize(to, to);
    vecScale(self->steer, to, &part);
    vecScale(0x1000 - self->steer, &self->way, &rest);
    VEC_Add(&rest, &part, &self->way);
    VEC_Normalize(&self->way, &self->way);
}

/* the picture looks where it flies */
static inline void missileFaceWay(Missile *self)
{
    self->rot.y = (fx32) (((s64) FX_Atan2Idx(self->way.x, -self->way.z) * 0x1680000 + 0x80000) >> 20);
}

static inline void missileSendTarget(s32 id, s32 target)
{
    ObjectMessage m;

    m.head = 0x24;
    m.head |= 0x40;
    m.head |= 0x80;
    m.id = id;
    m.target = target;
    netMessagesPost(gNet, &m, sizeof(m), 0xFFFF);
}

/* @implements main:0202BF90 ds missileInit */
Missile *missileInit(Missile *self)
{
    shotInit(self);
    *(void **) self = vtMissile;
    self->vtDrawable = vtMissilePart;
    self->range = FX32_MAX;
    self->cosine = 0;
    self->target = -1;
    self->steerMost = 0x1000;
    self->steer = 0;
    self->steerStep = 0xCD;
    self->hum = 0;
    return self;
}

/* @implements main:0202BFE0 ds missileDestroy */
Missile *missileDestroy(Missile *self)
{
    *(void **) self = vtMissile;
    self->vtDrawable = vtMissilePart;
    missileStopHum(self);
    shotDestroyBase(self);
    return self;
}

/* @implements main:0202C004 ds missileDelete */
Missile *missileDelete(Missile *self)
{
    *(void **) self = vtMissile;
    self->vtDrawable = vtMissilePart;
    missileStopHum(self);
    shotDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:0202C02C ds missileDestroyBase */
Missile *missileDestroyBase(Missile *self)
{
    *(void **) self = vtMissile;
    self->vtDrawable = vtMissilePart;
    missileStopHum(self);
    shotDestroyBase(self);
    return self;
}

/* @implements main:0202C050 ds missileGetTarget
   a racer, or any other object with that number */
CourseObject *missileGetTarget(Missile *self)
{
    if (self->target != -1) {
        for (u32 i = 0; i < 8; i++) {
            if (gRacers[i] && self->target == gRacers[i]->id)
                return (CourseObject *) gRacers[i];
        }
        return objectListFindId(gObjects, self->target);
    }
    return NULL;
}

/* @implements main:0202C098 ds missileGetTargetRacer */
PickupRacer *missileGetTargetRacer(Missile *self)
{
    if (self->target != -1) {
        for (u32 i = 0; i < 8; i++) {
            if (gRacers[i] && self->target == gRacers[i]->id)
                return gRacers[i];
        }
    }
    return NULL;
}

/* @implements main:0202C0D0 ds missileSetSteer */
void missileSetSteer(Missile *self, fx32 most)
{
    self->steerMost = fxClamp(most, 0, 0x1000);
}

/* @implements main:0202C0E8 ds missileSetCone */
void missileSetCone(Missile *self, fx32 cosine)
{
    self->cosine = fxClamp(cosine, 0, 0x1000);
}

/* @implements main:0202C100 ds missileStartHum */
void missileStartHum(Missile *self)
{
    if (!self->hum)
        self->hum = soundPlayAt(0x31, 0x800, 2, &self->pos, 10);
}

/* @implements main:0202C130 ds missileStopHum */
void missileStopHum(Missile *self)
{
    soundStop(self->hum);
    self->hum = 0;
}

/* @implements main:0202C148 ds missileMoveHum */
void missileMoveHum(Missile *self)
{
    if (self->hum)
        soundSetPos(self->hum, &self->pos);
}

/* @implements main:0202C160 ds missileMove */
void missileMove(Missile *self)
{
    VEC_MultAdd(self->speed, &self->way, &self->pos, &self->pos);
}

/* @implements main:0202C178 ds pathMissileInit */
PathMissile *pathMissileInit(PathMissile *self)
{
    missileInit(self);
    *(void **) self = vtPathMissile;
    self->vtDrawable = vtPathMissilePart;
    *(fx32 *) ((u8 *) self + 0x174) = 0x19000;
    self->place = -1;
    return self;
}

/* @implements main:0202C1A8 ds pathMissileStart */
void pathMissileStart(PathMissile *self)
{
    shotStart(self);
}

/* @implements main:0202C1B0 ds pathMissileUpdate */
void pathMissileUpdate(PathMissile *self)
{
    pathMissileFindPlace(self);
    shotUpdate(self);
}

/* @implements main:0202C1C0 ds pathMissileSetPlace
   it begins where its shooter is */
void pathMissileSetPlace(PathMissile *self)
{
    self->place = SHOOTER_PLACE(self);
}

/* @implements main:0202C1D0 ds pathMissileFindPlace
   on to the next place when it has passed it, back to the one before when it is not past its own any more */
void pathMissileFindPlace(PathMissile *self)
{
    s32 next = coursePathNext(gCoursePath, self->place);

    if (coursePathSide(gCoursePath, next, &self->pos) != 1)
        self->place = next;
    else if (coursePathSide(gCoursePath, self->place, &self->pos) != 2)
        self->place = coursePathPrevious(gCoursePath, self->place);
}

/* @implements main:0202C230 ds pathMissileSteer
   toward the next place of the course, and up where the ground rises */
void pathMissileSteer(PathMissile *self)
{
    PathItem *item = coursePathFindItem(gCoursePath, coursePathNext(gCoursePath, self->place), 100);
    Vec to, part, rest, ahead;
    fx32 ground;

    missileSetVec(&self->nextPos, item->pos.x, item->pos.y, item->pos.z);
    VEC_Subtract(&self->nextPos, &self->pos, &to);
    VEC_Normalize(&to, &to);
    vecScale(self->steer, &to, &part);
    vecScale(0x1000 - self->steer, &self->way, &rest);
    VEC_Add(&rest, &part, &self->way);
    VEC_Normalize(&self->way, &self->way);
    VEC_MultAdd(self->speed, &self->way, &self->pos, &ahead);
    ground = shotGetGround(self, &ahead);
    if (ground > ahead.y) {
        ahead.y = ground;
        VEC_Subtract(&ahead, &self->pos, &to);
        VEC_Normalize(&to, &self->way);
    }
}

/* @implements main:0202C2FC ds guidedMissileInit */
GuidedMissile *guidedMissileInit(GuidedMissile *self)
{
    missileInit(self);
    *(void **) self = vtGuidedMissile;
    self->vtDrawable = vtGuidedMissilePart;
    self->mark = NULL;
    self->showsMark = 1;
    return self;
}

/* @implements main:0202C328 ds guidedMissileInit2 */
GuidedMissile *guidedMissileInit2(GuidedMissile *self)
{
    missileInit(self);
    *(void **) self = vtGuidedMissile;
    self->vtDrawable = vtGuidedMissilePart;
    self->mark = NULL;
    self->showsMark = 1;
    return self;
}

/* @implements main:0202C354 ds guidedMissileStart */
void guidedMissileStart(GuidedMissile *self)
{
    shotStart(self);
}

/* @implements main:0202C35C ds guidedMissileUpdate */
void guidedMissileUpdate(GuidedMissile *self)
{
    shotUpdate(self);
}

/* @implements main:0202C364 ds guidedMissileSearch
   straight on, looking for somebody; on the tracks 0x84 to 0x89 for certain objects instead of racers */
void guidedMissileSearch(GuidedMissile *self)
{
    self->steer = fxStep(self->steer, self->steerMost, self->steerStep);
    if (self->age > 2 && self->owner == playersGetLocal()) {
        AimCone cone;
        CourseObject *found;

        planeSet(&cone, &self->pos, &self->way);
        cone.cosine = self->cosine;
        cone.range = self->range;
        if (sceneIsBoss(gLevel))
            found = (CourseObject *) aimFindObject(gObjects, self, aimAtObjectInCone, &cone);
        else
            found = (CourseObject *) aimFindRacer(self, aimAtRacerInCone, &cone);
        if (found) {
            if (self->showsMark && self->owner == playersGetLocal() && gLevel != 0x87 && gLevel != 0x89) {
                self->mark = objectListMakeOwn(gObjects, 0x150, 4, 0, 0, 0);
                targetMarkSet(self->mark, found);
            }
            self->target = found->id;
            if (playersAreMany())
                missileSendTarget(self->id, self->target);
            objectSetState(self, gMissileSteps[2]);
        }
    }
    shotFly(self);
}

/* @implements main:0202C494 ds guidedMissileHunt
   the target is lost once it is hit or is in a pipe. On the ground at first, it leaves it a unit before the target */
void guidedMissileHunt(GuidedMissile *self)
{
    CourseObject *target;
    PickupRacer *racer;

    self->steer = fxStep(self->steer, self->steerMost, self->steerStep);
    target = missileGetTarget(self);
    racer = missileGetTargetRacer(self);
    if (target && (!racer || (racer->hitTime <= 0 && !racer->frozen))) {
        Vec to;

        VEC_Subtract(&target->pos, &self->pos, &to);
        if (!vecIsZero(&to)) {
            if (self->followsGround) {
                Vec flat = to;

                flat.y = 0;
                if (vecLengthSquared(&flat) < 0x1000)
                    self->followsGround = FALSE;
            }
            missileTurn(self, &to);
        }
    } else {
        self->target = -1;
        if (self->mark)
            targetMarkSet(self->mark, NULL);
    }
    missileFaceWay(self);
    shotFly(self);
}

/* @implements main:0202C5BC ds guidedMissileExplode */
void guidedMissileExplode(GuidedMissile *self)
{
    if (self->mark) {
        objectKill(self->mark);
        self->mark = NULL;
    }
    shotExplode(self);
}

/* @implements main:0202C5E0 ds guidedMissileMessage */
void guidedMissileMessage(GuidedMissile *self, ObjectMessage *m)
{
    if (MESSAGE_KIND(m) == 0x24) {
        self->target = m->target;
        objectSetState(self, gMissileSteps[0]);
    } else {
        shotMessage(self, m);
    }
}

/* @implements main:0202C608 ds patrollerInit
   who it hits spins for longer */
Patroller *patrollerInit(Patroller *self)
{
    pathMissileInit(self);
    *(void **) self = vtPatroller;
    self->vtDrawable = vtPatrollerPart;
    self->prey = NULL;
    self->place = 0;
    self->hitFlags = 8;
    return self;
}

/* @implements main:0202C638 ds patrollerStart */
void patrollerStart(Patroller *self)
{
    shotStart(self);
    missileStartHum(self);
    objectSetState(self, gMissileSteps[1]);
}

/* @implements main:0202C658 ds patrollerUpdate */
void patrollerUpdate(Patroller *self)
{
    pathMissileFindPlace(self);
    missileMoveHum(self);
    shotUpdate(self);
    if (self->age > 2)
        self->hitsOwner = TRUE;
}

/* @implements main:0202C680 ds patrollerPatrol */
void patrollerPatrol(Patroller *self)
{
    if (objectIsNewState(self)) {
        pathMissileSetPlace(self);
        self->followsGround = FALSE;
    }
    self->steer = fxStep(self->steer, self->steerMost, 0xCD);
    if (self->owner == playersGetLocal()) {
        AimHalf half;

        planeSet(&half, &self->pos, &self->way);
        half.range = 0x64000;
        self->prey = (CourseObject *) aimFindRacer(self, aimAtRacerAhead, &half);
    }
    if (self->prey) {
        if (playersAreMany())
            missileSendTarget(self->id, self->prey->id);
        objectSetState(self, gMissileSteps[4]);
    } else {
        pathMissileSteer(self);
    }
    shotFly(self);
    missileFaceWay(self);
}

/* @implements main:0202C784 ds patrollerHunt
   it aims half a unit above him */
void patrollerHunt(Patroller *self)
{
    self->followsGround = FALSE;
    self->steer = fxStep(self->steer, self->steerMost, 0xCD);

    Vec there = self->prey->pos;
    Vec to;

    there.y += 0x800;
    VEC_Subtract(&there, &self->pos, &to);
    missileTurn(self, &to);
    shotFly(self);
    missileFaceWay(self);
}

/* @implements main:0202C850 ds patrollerExplode */
void patrollerExplode(Patroller *self)
{
    shotExplode(self);
    mapRemoveFixed(self);
    missileStopHum(self);
}

/* @implements main:0202C868 ds patrollerMessage */
void patrollerMessage(Patroller *self, ObjectMessage *m)
{
    if (MESSAGE_KIND(m) == 0x24) {
        self->prey = objectListFindId(gObjects, m->target);
        objectSetState(self, gMissileSteps[3]);
    } else {
        shotMessage(self, m);
    }
}

/* @implements main:0202C8A0 ds guidedMissileDestroy */
GuidedMissile *guidedMissileDestroy(GuidedMissile *self)
{
    missileDestroyBase(self);
    return self;
}

/* @implements main:0202C8AC ds guidedMissileDelete */
GuidedMissile *guidedMissileDelete(GuidedMissile *self)
{
    missileDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:0202C8C0 ds pathMissileDestroy */
PathMissile *pathMissileDestroy(PathMissile *self)
{
    missileDestroyBase(self);
    return self;
}

/* @implements main:0202C8CC ds pathMissileDelete */
PathMissile *pathMissileDelete(PathMissile *self)
{
    missileDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:0202C8E0 ds patrollerDestroy */
Patroller *patrollerDestroy(Patroller *self)
{
    missileDestroyBase(self);
    return self;
}

/* @implements main:0202C8EC ds patrollerDelete */
Patroller *patrollerDelete(Patroller *self)
{
    missileDestroyBase(self);
    objectFree(self);
    return self;
}

}
