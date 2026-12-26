/* chasecamera.cpp: the cameras of a race. The chase camera hangs behind a racer at a distance, turns with him, stops at
   walls and slides along them, and widens its view with his speed. The plane's camera is one with its own way to aim.
   The trackside camera jumps from one point of the level to the next and looks at the racer. */
#include "ds.h"
#include "nitro.h"
#include "surface.h"
#include "coursepath.h"

#define ANGLE_MASK 0xFFFFF                      /* 1 << 20 is the full turn */
#define VIEW_ANGLE 0x2AA8F                      /* the camera's opening when nothing changes it */
#define BLOCKED_FRAMES 5                        /* it stays close for so long after a wall */

typedef struct { s32 kind; fx32 time; } BoostEvent;

/* the racer, what the cameras need of him; the last fields are the plane's */
typedef struct {
    u8 pad000[0xC];
    s32 kind;                                   /* 00C */
    u8 pad010[0x10];
    Vec pos;                                    /* 020 */
    u8 pad02C[0x5E];
    u16 ghostNode;                              /* 08A: where a recorded racer stands on the path */
    u8 pad08C[0x35];
    u8 frozen;                                  /* 0C1 */
    u8 pad0C2[0x22];
    s32 slipShow;                               /* 0E4: up to 5 in a slipstream */
    u8 pad0E8[0xC];
    fx32 speed;                                 /* 0F4 */
    u8 pad0F8[0x6C];
    fx32 heading;                               /* 164 */
    fx32 pitch;                                 /* 168 */
    u8 pad16C[8];
    u8 accel;                                   /* 174 */
    u8 brake;                                   /* 175 */
    u8 pad176[0x40D];
    u8 groundWheels;                            /* 583: a bit for each wheel on the ground */
    u8 pad584[2];
    u8 waterWheels;                             /* 586 */
    u8 pad587[0x281];
    BoostEvent *event;                          /* 808 */
    fx32 boost;                                 /* 80C */
    u8 boostAside;                              /* 810: does not point the way the boost goes yet */
    u8 pad811[0x48F];
    s32 rolling;                                /* CA0: in a trick, the camera waits */
    u8 padCA4[0x54];
    fx32 bank;                                  /* CF8 */
} FollowedRacer;

struct Camera {
    virtual FollowedRacer *getTarget();         /* +00 */
    virtual void update();                      /* +04 */
    virtual void destroy();                     /* +08 */
    virtual void free();                        /* +0C */
    u8 pad04[0xC];
    Vec pos;                                    /* 10 */
    Vec look;                                   /* 1C: a place, or the angles (pitch, heading, roll) */
    u8 pad28[0x68];
};

struct ChaseCamera : Camera {
    virtual void aim();                         /* +10: works out pitch, heading and distance */
    virtual void moved();                       /* +14: after the camera has its place */
    fx32 pitch, heading, roll;                  /* 90 */
    fx32 lastPitch, lastHeading;                /* 9C */
    fx32 fromDistance;                          /* A4: the distance where the present change began */
    fx32 part;                                  /* A8: of that change */
    fx32 distance;                              /* AC */
    fx32 wanted, lastWanted;                    /* B0 */
    _Bool racerMoved;                           /* B8 */
    _Bool turned;                               /* B9 */
    _Bool blocked;                              /* BA */
    _Bool started;                              /* BB */
    s32 blockedTime;                            /* BC */
    FollowedRacer *racer;                       /* C0 */
    Vec lastPos;                                /* C4 */
    Vec target;                                 /* D0 */
    Vec offset;                                 /* DC: of the target from the racer, turned with the camera */
    Vec move;                                   /* E8 */
    Vec lastRacerPos;                           /* F4 */
    fx32 rate;                                  /* 100: the part of a move it makes behind a slow racer */
    fx32 viewAngle;                             /* 104 */
};

struct PlaneCamera : ChaseCamera {
    FollowedRacer *plane;                       /* 108 */
    fx32 sway;                                  /* 10C: to the side in a turn */
};

/* a thing of the level file */
typedef struct { u8 pad00[8]; Vec pos; } CameraPoint;
typedef struct { s16 kind; u8 pad02[0x12]; s32 racer; } CameraPointPart;

struct TracksideCamera : Camera {
    FollowedRacer *racer;                       /* 90 */
    void *points;                               /* 94 */
    CoursePath *path;                           /* 98 */
    CameraPoint *current;                       /* 9C */
};

typedef struct { SurfaceTest wanted; s16 max, count; s64 nearest; SurfaceHit hit[5]; } CameraHits;
typedef struct { void *vt; AreaTree *areas; } CameraScene;

extern "C" {
extern const void *const vtPlaneCamera[];
extern const void *const vtTracksideCamera[];
extern const void *const vtChaseCamera[];
extern void *gSetups;                        /* the level's setups */
extern s32 gVehicle;                          /* the vehicle: 2 the plane */
extern CameraScene *gGround;
extern CoursePath *gCoursePath;

s32 areaTreeHitLine(AreaTree *self, const Vec *from, const Vec *to, SurfaceHits *hits);
BOOL areaTreeHitBallLine(AreaTree *self, const Vec *from, const Vec *to, fx32 radius, SurfaceHits *hits);
void surfaceHitsInit(SurfaceHits *hits, s32 max, SurfaceTest wanted);
fx32 angleLerp(fx32 a, fx32 b, fx32 t);
fx32 fxEaseOut(fx32 a, fx32 b, fx32 t);
fx32 fxApproach(fx32 now, fx32 to, fx32 part);
fx32 fxStep(fx32 now, fx32 to, fx32 step);
void vecMultAdd64(s64 s, const Vec *v, const Vec *add, Vec *out);
void vecScale(fx32 s, const Vec *v, Vec *out);
void mtxScaledZ(fx32 s, const Mtx33 *m, Vec *out);
BOOL vecIsBeyond(const Vec *a, const Vec *b, fx32 reach);
void vecZero(Vec *v);
s32 vecLongestAxis(const Vec *v);
fx32 fxSinCos(fx32 angle, fx32 *sine);
BOOL surfaceTestCamera(u32 flags);
void cameraInit(Camera *self);
void cameraSetKind(Camera *self, s32 kind);
CameraPoint *spawnerFindFirst(void *points, s32 kind);
CameraPoint *spawnerFindNext(void *points);
u8 *spawnerGetFirst(void *setups);
void mtx33Mul(const Mtx33 *a, const Mtx33 *b, Mtx33 *ab);
void sceneSetAngle(CameraScene *scene, fx32 angle);
s32 pathNodeCountPrev(CameraPoint *point, u8 *setups);
CameraPointPart *pathNodeGetPrev(CameraPoint *point, s32 i, u8 *setups);
void objectFree(void *p);
s32 racerGetPlace(FollowedRacer *racer);
void placedGetPos(FollowedRacer *self, fx32 *x, fx32 *y, fx32 *z);
s32 coursePathFind(CoursePath *path, const Vec *at);
PathNode *coursePathGetNode(CoursePath *path, s32 i);
s32 coursePathGetCount(CoursePath *path);
s32 coursePathNext(CoursePath *path, s32 i);
s32 coursePathPrevious(CoursePath *path, s32 i);

ChaseCamera *chaseCameraInit(ChaseCamera *self, FollowedRacer *racer);
ChaseCamera *chaseCameraDestroy2(ChaseCamera *self);
void chaseCameraRestart(ChaseCamera *self);
void chaseCameraKeepClear(ChaseCamera *self, const Vec *to, s32 first);
BOOL chaseCameraSlide(ChaseCamera *self, s32 tries, Vec *normal);
BOOL chaseCameraSees(ChaseCamera *self, const Vec *to);
void chaseCameraSetView(ChaseCamera *self);
CameraPoint *tracksideCameraFindPoint(TracksideCamera *self, s32 node);
CameraPoint *tracksideCameraChoose(TracksideCamera *self);
BOOL tracksideCameraMayUse(TracksideCamera *self, CameraPoint *point, s32 racer);

static inline const SurfaceHit *cameraHitsFirst(const CameraHits *hits) {
    return hits->hit;
}

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements main:020483A8 ds planeCameraInit */
PlaneCamera *planeCameraInit(PlaneCamera *self, FollowedRacer *racer)
{
    chaseCameraInit(self, racer);
    *(const void **) self = vtPlaneCamera;
    cameraSetKind(self, 1);
    self->plane = racer;
    self->lastWanted = 0x2800;
    self->distance = self->lastWanted;
    self->offset.x = 0;
    self->offset.y = 0xD9A;
    self->offset.z = 0;
    return self;
}

/* @implements main:020483FC ds planeCameraAim
   swings out in a turn; follows the heading, and the pitch only when it is far from the camera's; nearer while braking */
void planeCameraAim(PlaneCamera *self)
{
    if (!self->plane)
        return;
    if (!self->plane->groundWheels && !self->plane->waterWheels)
        self->sway = fxApproach(self->sway, FX_MulFunc(-self->plane->bank, 0xCCD), 0x333);
    else
        self->sway = fxApproach(self->sway, 0, 0x333);
    self->offset.x = self->sway;
    if (!self->plane->rolling && !self->plane->boostAside)
        self->heading = angleLerp(self->heading, -self->plane->heading, 0x19A);

    fx32 pitch = self->plane->rolling ? 0 : self->plane->pitch;
    fx32 away = pitch - self->pitch;
    s32 sign = away >> 31;
    if ((away ^ sign) - sign >= 0x99A && !self->plane->boostAside)
        self->pitch = angleLerp(self->pitch, pitch, 0x110);

    self->wanted = 0x2800;
    if (self->plane->brake)
        self->wanted = self->plane->accel ? 0x1E66 : 0x2000;
    self->look.x = self->pitch;
    self->look.y = self->heading;
    self->look.z = 0;
}

/* @implements main:02048530 ds planeCameraGetTarget */
FollowedRacer *planeCameraGetTarget(PlaneCamera *self)
{
    return self->plane;
}

/* @implements main:02048538 ds planeCameraDestroy */
PlaneCamera *planeCameraDestroy(PlaneCamera *self)
{
    chaseCameraDestroy2(self);
    return self;
}

/* @implements main:02048544 ds planeCameraDelete */
PlaneCamera *planeCameraDelete(PlaneCamera *self)
{
    chaseCameraDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02048558 ds tracksideCameraInit */
TracksideCamera *tracksideCameraInit(TracksideCamera *self, CoursePath *path, void *points, FollowedRacer *racer)
{
    cameraInit(self);
    *(const void **) self = vtTracksideCamera;
    self->current = NULL;
    self->path = path;
    self->points = points;
    self->racer = racer;
    self->update();
    return self;
}

/* @implements main:02048594 ds tracksideCameraUpdate
   stands on its point and looks at the racer; from further than 13 it comes a little way towards him */
void tracksideCameraUpdate(TracksideCamera *self)
{
    Vec way;
    CameraPoint *point = tracksideCameraChoose(self);

    self->pos = point->pos;
    self->current = point;
    placedGetPos(self->racer, &self->look.x, &self->look.y, &self->look.z);
    fx32 distance = VEC_Distance(&self->pos, &self->look);
    if (distance >= 0xD000) {
        fx32 nearer = FX_MulFunc(distance - 0xD000, 0x333);
        VEC_Subtract(&self->look, &self->pos, &way);
        VEC_Normalize(&way, &way);
        VEC_MultAdd(nearer, &way, &self->pos, &self->pos);
    }
}

/* @implements main:02048610 ds tracksideCameraFindPoint
   the camera point at a point of the path, NULL if it has none: the present one first, then those that name the point,
   then those that only lie next to it */
CameraPoint *tracksideCameraFindPoint(TracksideCamera *self, s32 node)
{
    CameraPoint *point = spawnerFindFirst(self->points, 0x6A);
    s32 racer = racerGetPlace(self->racer);

    for (; point; point = spawnerFindNext(self->points)) {
        Vec at;
        vecSet(&at, point->pos.x, point->pos.y, point->pos.z);
        if (point == self->current && node == coursePathFind(self->path, &at))
            return point;
    }

    for (; point; point = spawnerFindNext(self->points)) {
        CameraPointPart *part = pathNodeGetPrev(point, 0, spawnerGetFirst(gSetups));
        s32 found = -1;
        if (part && part->kind == 0x37) {
            CoursePath *path = gCoursePath;
            for (s32 i = 0; i < coursePathGetCount(path); i++) {
                if (coursePathGetNode(path, i)->object == (struct LevelObject *) part)
                    found = i;
            }
            if (found == node && tracksideCameraMayUse(self, point, racer))
                return point;
        }
    }

    for (CameraPoint *near = spawnerFindFirst(self->points, 0x6A); near; near = spawnerFindNext(self->points)) {
        Vec at;
        vecSet(&at, near->pos.x, near->pos.y, near->pos.z);
        CameraPointPart *part = pathNodeGetPrev(near, 0, spawnerGetFirst(gSetups));
        if ((!part || part->kind != 0x37) && node == coursePathFind(self->path, &at)
            && tracksideCameraMayUse(self, near, racer))
            return near;
    }
    return NULL;
}

/* @implements main:0204877C ds tracksideCameraChoose
   goes along the path both ways from the racer to the next point with a camera and takes the nearer one */
CameraPoint *tracksideCameraChoose(TracksideCamera *self)
{
    s32 stepsAhead;
    CameraPoint *behind;
    s32 i, j;
    CameraPoint *ahead;
    CameraPoint *point;
    s32 count = coursePathGetCount(self->path);
    s32 node;
    s32 stepsBehind;

    switch (self->racer->kind) {
    case 0xF7:
    case 0xF8:
    case 0xF9:
    case 0xFA:
    case 0xFB:
    case 0xFC:
        node = self->racer->ghostNode;
        break;
    default:
        node = coursePathFind(self->path, &self->racer->pos);
        break;
    }

    s32 next = node;
    stepsAhead = 0;
    for (i = 0; i < count; i++) {
        point = tracksideCameraFindPoint(self, next);
        if (point) {
            ahead = point;
            break;
        }
        next = coursePathNext(self->path, next);
        stepsAhead++;
    }
    stepsBehind = 0;
    for (j = 0; j < count; j++) {
        point = tracksideCameraFindPoint(self, node);
        if (point) {
            behind = point;
            break;
        }
        node = coursePathPrevious(self->path, node);
        stepsBehind++;
    }
    if (stepsAhead > stepsBehind)
        ahead = behind;
    return ahead;
}

/* @implements main:02048844 ds tracksideCameraMayUse
   a point may be kept for one racer; one that names nobody serves all */
BOOL tracksideCameraMayUse(TracksideCamera *self, CameraPoint *point, s32 racer)
{
    if (point == self->current)
        return TRUE;

    u8 *setups = spawnerGetFirst(gSetups);
    s32 count = pathNodeCountPrev(point, setups);
    s32 found = FALSE;
    for (s32 i = 0; i < count; i++) {
        CameraPointPart *part = pathNodeGetPrev(point, i, setups);
        if (part->kind == 0x70) {
            if (!found)
                found = racer == part->racer ? TRUE : FALSE;
        } else if (part->kind == 0x6D) {
            if (!found)
                found = racer == part->racer ? TRUE : FALSE;
        }
    }
    if (found || count == 0)
        return TRUE;
    return FALSE;
}

/* @implements main:020488D0 ds tracksideCameraDestroy */
TracksideCamera *tracksideCameraDestroy(TracksideCamera *self)
{
    return self;
}

/* @implements main:020488D4 ds tracksideCameraDelete */
TracksideCamera *tracksideCameraDelete(TracksideCamera *self)
{
    objectFree(self);
    return self;
}

/* @implements main:020488E0 ds chaseCameraInit */
ChaseCamera *chaseCameraInit(ChaseCamera *self, FollowedRacer *racer)
{
    cameraInit(self);
    *(const void **) self = vtChaseCamera;
    self->distance = FX_ONE;
    self->wanted = FX_ONE;
    self->fromDistance = FX_ONE;
    self->blockedTime = 0;
    self->part = FX_ONE;
    self->blocked = FALSE;
    self->lastWanted = FX_ONE;
    self->pitch = 0;
    self->heading = 0;
    self->roll = 0;
    self->started = FALSE;
    self->lastPitch = 0;
    self->lastHeading = 0;
    self->rate = 0x19A;
    self->lastRacerPos.x = 0;
    self->lastRacerPos.y = 0;
    self->lastRacerPos.z = 0;
    self->racer = racer;
    self->viewAngle = VIEW_ANGLE;
    chaseCameraRestart(self);
    return self;
}

/* @implements main:02048980 ds chaseCameraDestroy */
ChaseCamera *chaseCameraDestroy(ChaseCamera *self)
{
    *(const void **) self = vtChaseCamera;
    sceneSetAngle(gGround, VIEW_ANGLE);
    return self;
}

/* @implements main:020489A4 ds chaseCameraDelete */
ChaseCamera *chaseCameraDelete(ChaseCamera *self)
{
    *(const void **) self = vtChaseCamera;
    sceneSetAngle(gGround, VIEW_ANGLE);
    objectFree(self);
    return self;
}

/* @implements main:020489CC ds chaseCameraDestroy2 */
ChaseCamera *chaseCameraDestroy2(ChaseCamera *self)
{
    *(const void **) self = vtChaseCamera;
    sceneSetAngle(gGround, VIEW_ANGLE);
    return self;
}

/* @implements main:020489F0 ds chaseCameraRestart
   the next update puts the camera behind the racer at once */
void chaseCameraRestart(ChaseCamera *self)
{
    self->started = FALSE;
}

/* @implements main:020489F8 ds chaseCameraKeepClear
   takes the camera out of walls. After a hit it draws near; when it does not see the racer it starts again from him
   towards its place. Without one it goes back to the wanted distance after some frames. */
void chaseCameraKeepClear(ChaseCamera *self, const Vec *to, s32 first)
{
    Vec normal;

    if (!self->racer->frozen && chaseCameraSlide(self, 12, &normal)) {
        self->blocked = TRUE;
        s32 ceiling = vecLongestAxis(&normal) == 1 && normal.y < 0;
        self->rate = 0x19A;
        if (ceiling && gVehicle == 2)
            return;
        if (self->blockedTime == 0) {
            self->part = 0;
            self->fromDistance = self->distance;
        }
        self->blockedTime = BLOCKED_FRAMES;
        self->distance = fxEaseOut(self->fromDistance, 0x4CD, self->part);
        self->part = fxStep(self->part, FX_ONE, 0x66);
        if (!chaseCameraSees(self, &self->target) || first) {
            self->lastPos = self->racer->pos;
            self->pos = *to;
            chaseCameraSlide(self, 12, NULL);
        }
    } else {
        self->blockedTime--;
        if (self->blockedTime < 0)
            self->blockedTime = 0;
        if (self->blockedTime == 0) {
            if (self->blocked) {
                self->blocked = FALSE;
                self->part = 0;
                self->fromDistance = self->distance;
            }
            if (self->lastWanted != self->wanted) {
                self->part = 0;
                self->fromDistance = self->distance;
                self->lastWanted = self->wanted;
            }
            self->rate = fxApproach(self->rate, FX_ONE, 0x19A);
            self->distance = fxEaseOut(self->fromDistance, self->wanted, self->part);
            self->part = fxStep(self->part, FX_ONE, 0x66);
        }
    }
}

/* @implements main:02048BC4 ds chaseCameraSlide
   moves the camera from its last place to its present one as a ball that slides along what it hits; back to the last
   place after too many hits. Gives the first wall's normal and says if there was one. */
BOOL chaseCameraSlide(ChaseCamera *self, s32 tries, Vec *normal)
{
    CameraHits hits;
    Vec from = self->lastPos;
    Vec to = self->pos;
    Vec wall;
    Vec slide;
    Vec move;
    bool any = FALSE;
    s32 hit;
    s32 count = 0;

    surfaceHitsInit((SurfaceHits *) &hits, 5, surfaceTestCamera);
    do {
        hit = areaTreeHitBallLine(gGround->areas, &from, &to, 0x70A, (SurfaceHits *) &hits);
        if (hit) {
            any = TRUE;
            count++;
            VEC_Subtract(&to, &from, &move);
            const SurfaceHit *first = cameraHitsFirst(&hits);
            vecSet(&wall, first->normal.x, first->normal.y, first->normal.z);
            vecMultAdd64(first->when, &move, &from, &to);
            VEC_MultAdd(0x50, &wall, &to, &to);
            if (normal && count == 1)
                *normal = wall;

            s64 rest = 0x100000000LL - first->when;
            slide.x = FX_Mul32x64c(move.x, rest);
            slide.y = FX_Mul32x64c(move.y, rest);
            slide.z = FX_Mul32x64c(move.z, rest);
            fx32 along = 0;
            along -= FX_MulFunc(0xCCD, VEC_DotProduct(&slide, &wall));
            VEC_MultAdd(along, &wall, &slide, &slide);
            from = to;
            VEC_Add(&to, &slide, &to);
            if (count > tries) {
                to = self->lastPos;
                break;
            }
        }
    } while (hit);
    self->pos = to;
    return any;
}

/* @implements main:02048D24 ds chaseCameraSees
   nothing stands between the camera and a place */
BOOL chaseCameraSees(ChaseCamera *self, const Vec *to)
{
    SurfaceHits hits;
    Vec from = self->pos;
    Vec at = *to;

    surfaceHitsInit(&hits, 1, surfaceTestCamera);
    if (areaTreeHitLine(gGround->areas, &from, &at, &hits) == 0)
        return TRUE;
    return FALSE;
}

/* @implements main:02048D74 ds chaseCameraSetView
   the view opens in a boost, by its strength, and a little otherwise */
void chaseCameraSetView(ChaseCamera *self)
{
    if (self->racer->boost) {
        fx32 angle = 0x34A8F;
        switch (self->racer->event->kind) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
            break;
        case 7:
            angle += 0x5000;
            break;
        case 8:
            angle += 0xA000;
            break;
        case 9:
            angle += 0xF000;
            break;
        }
        self->viewAngle = fxApproach(self->viewAngle, angle, 0x23D);
    } else if (self->racer->slipShow == 0) {
        self->viewAngle = fxApproach(self->viewAngle, 0x32A8F, 0x171);
    } else {
        self->viewAngle = fxApproach(self->viewAngle, VIEW_ANGLE, 0x7B);
    }
    sceneSetAngle(gGround, self->viewAngle);
}

/* @implements main:02048E34 ds chaseCameraUpdate */
void chaseCameraUpdate(ChaseCamera *self)
{
    Vec eye;
    Vec aside;
    Mtx33 turnY;
    Mtx33 turnX;
    Mtx33 turn;
    fx32 sine;

    if (!self->racer)
        return;
    s32 first = !self->started;
    if (!self->started) {
        self->heading = -self->racer->heading & ANGLE_MASK;
        self->pitch = 0;
        self->roll = 0;
    } else {
        self->aim();
    }
    self->lastPos = self->pos;
    chaseCameraSetView(self);
    self->racerMoved = !self->started || vecIsBeyond(&self->lastRacerPos, &self->racer->pos, 0x35);
    self->turned = self->lastHeading != self->heading || self->lastPitch != self->pitch;
    if (self->racerMoved) {
        self->target = self->racer->pos;
        self->lastRacerPos = self->target;
    }

    fx32 cosine = fxSinCos(self->heading, &sine);
    MTX_RotY33_(&turnY, sine, cosine);
    cosine = fxSinCos(self->pitch, &sine);
    MTX_RotX33_(&turnX, sine, cosine);
    mtx33Mul(&turnX, &turnY, &turn);
    mtxScaledZ(self->distance, &turn, &eye);
    VEC_Add(&self->target, &eye, &eye);
    if (self->racerMoved) {
        MTX_MultVec33(&self->offset, &turn, &aside);
        VEC_Add(&aside, &eye, &eye);
        VEC_Add(&aside, &self->target, &self->target);
    }

    vecZero(&self->move);
    if (!self->started) {
        self->pos = eye;
        self->lastRacerPos = self->racer->pos;
        self->lastPos = self->target;
        self->heading = -self->racer->heading & ANGLE_MASK;
        self->roll = 0;
        self->pitch = 0;
        self->started = TRUE;
        VEC_Subtract(&self->pos, &self->lastPos, &self->move);
    } else if (self->racerMoved || self->turned) {
        VEC_Subtract(&eye, &self->pos, &self->move);
        if (self->racer->speed < 0x500)
            vecScale(self->rate, &self->move, &self->move);
        VEC_Add(&self->pos, &self->move, &self->pos);
    }
    if (self->move.x || self->move.y || self->move.z)
        chaseCameraKeepClear(self, &eye, first);
    self->moved();
    self->lastHeading = self->heading;
    self->lastPitch = self->pitch;
}

/* @implements main:02049108 ds chaseCameraAim
   the plain camera keeps its angles */
void chaseCameraAim(ChaseCamera *self)
{
}

}
