/* racerMove.cpp: a racer's step through the world, the same for car, hovercraft and plane. A ball in the middle of its
   four wheels runs along the velocity and bounces off the walls it meets; then a line is let down at each wheel to find
   the ground and the water, the wheels are set on what is there, and from the places of the wheels come the racer's
   place, its up and forward and how it leans. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "surface.h"
}

#define WHEELS 4
#define KEPT_HITS 8
#define NO_WATER ((fx32) 0x90000000)
#define ANGLE_MASK 0xFFFFF
#define LEAN_MOST 0x38000                       /* 79 degrees */
#define WHOLE_STEP 0x100000000LL
#define MOST_BOUNCES 8
#define PLANE_LIFT 0x614
#define SEARCH_UP 0x1800                        /* how far above and below a wheel the ground is searched */
#define SEARCH_UP_LOST 0x800
#define SEARCH_DOWN 0x4CD
#define SEARCH_DOWN_CHUTE 0x99A
#define SINK_MOST 0x800                         /* a wheel this deep in the ground needs a second look */
enum { VEHICLE_CAR, VEHICLE_HOVER, VEHICLE_PLANE };

typedef struct { u8 pad00[0x10]; u16 topSpeed; } RacerStats;
typedef struct { SurfaceTest wanted; s16 max, count; s64 nearest; SurfaceHit hit[3]; } SurfaceHits3;
typedef struct { SurfaceTest wanted; s16 max, count; s64 nearest; SurfaceHit hit[5]; } SurfaceHits5;
typedef struct { void *f0; AreaTree *tree; } Ground;

/* the racer as this step sees it; racerbase.h has all of it */
struct Racer {
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C(); virtual void v10();
    virtual void v14(); virtual void v18(); virtual void v1C(); virtual void v20(); virtual void v24();
    virtual void v28(); virtual void v2C(); virtual void v30(); virtual void v34(); virtual void v38();
    virtual void v3C(); virtual void v40(); virtual void v44(); virtual void v48(); virtual void v4C();
    virtual void v50(); virtual void v54(); virtual void v58(); virtual void v5C(); virtual void v60();
    virtual void v64(); virtual void v68(); virtual void v6C(); virtual void v70(); virtual void v74();
    virtual void v78(); virtual void v7C(); virtual void v80(); virtual void v84(); virtual void v88();
    virtual void v8C(); virtual void v90(); virtual void v94(); virtual void v98();
    virtual fx32 getRadius();                   /* +9C */
    virtual void vA0(); virtual void vA4();
    virtual void axesOfWheels(Vec *wheels, Vec *along, Vec *across);/* +A8 */
    virtual void axesOfGround(Vec *ground, Vec *along, Vec *across);/* +AC */
    virtual void wheelsFall(Vec *wheels, fx32 *fall, fx32 a, fx32 b);/* +B0 */
    virtual void vB4();
    virtual SurfaceTest getSurfaceTest();       /* +B8 */
    virtual void bounce(const Vec *normal, const Vec *rest, const Vec *at, Vec *velocity, Vec *to, const Vec *way, s64 left);/* +BC */
    virtual void vC0(); virtual void vC4(); virtual void vC8(); virtual void vCC(); virtual void vD0();
    virtual void vD4(); virtual void vD8(); virtual void vDC();
    virtual void move();                        /* +E0 */
    virtual void lean(const Vec *up, fx32 heading, fx32 *pitch, fx32 *roll);/* +E4 */
    u8 pad004[0xC];
    s32 player;                                 /* 010 */
    u8 pad014[0xC];
    Vec pos;                                    /* 020 */
    Vec scale;                                  /* 02C */
    Vec rot;                                    /* 038 */
    u8 pad044[0x70];
    RacerStats *stats;                          /* 0B4 */
    u8 pad0B8[9];
    u8 inChute;                                 /* 0C1: carried along a pipe or a slide */
    u8 noFriction;                              /* 0C2 */
    u8 pad0C3;
    fx32 spin;                                  /* 0C4 */
    u8 pad0C8[0x2C];
    fx32 speed;                                 /* 0F4 */
    u8 pad0F8[0x60];
    Vec velocity;                               /* 158 */
    fx32 heading, pitch, roll;                  /* 164 */
    u8 pad170[0x10];
    s32 control;                                /* 180: 1 at the start */
    u8 pad184[0x44];
    u8 visible : 1;                             /* 1C8 */
    u8 isGhost : 1;
    u8 bit2 : 1;
    u8 : 5;
    u8 pad1C9[7];
    u8 moved;                                   /* 1D0 */
    u8 pad1D1[0x107];
    u8 wheelHitCount[KEPT_HITS];                /* 2D8: for the ground of each wheel, then for the water */
    SurfaceHit wheelHits[KEPT_HITS];            /* 2E0: all of them in a row, for the next step */
    u8 pad4A0[0xE0];
    s8 wheelsOnGround;                          /* 580 */
    s8 wheelsOnWater;                           /* 581 */
    s8 lostTime;                                /* 582 */
    u8 groundWheels;                            /* 583: a bit for each */
    u8 lastGroundWheels;                        /* 584 */
    u8 lastWaterWheels;                         /* 585 */
    u8 waterWheels;                             /* 586 */
    u8 pad587;
    u32 surface;                                /* 588: the flags of all the wheels stand on */
    Vec forward, up;                            /* 58C, 598 */
    Vec lastPos;                                /* 5A4: of the ball */
    Vec lastPos2;                               /* 5B0 */
    fx32 wheelFall[WHEELS];                     /* 5BC */
    Vec wheelAt[WHEELS];                        /* 5CC: on the racer */
    Vec16 wheelNormal[WHEELS];                  /* 5FC: of the ground there */
    fx32 wheelWaterBase[WHEELS];                /* 614 */
    fx32 wheelWater[WHEELS];                    /* 624: the height of the water there */
    u8 pad634[8];
    u32 surfaceBelow;                           /* 63C: of all the lines met */
    u8 pad640[0x184];
    fx32 shakeHeading, shakePitch, shakeRoll;   /* 7C4: added when drawn */
    u8 pad7D0[8];
    s32 scrapeSound;                            /* 7D8 */
    u8 pad7DC[0x10];
    Vec wheelMiddle;                            /* 7EC */
    u8 pad7F8[0x34];
    fx32 spinFall;                              /* 82C */
    u8 pad830[0x10];
    s32 bubbleTime;                             /* 840: caught in a bubble */
    u8 pad844[0x40];
    s32 touchesWall;                            /* 884 */
};

extern "C" {

extern u32 gFrame;                          /* the frame counter */
extern s32 gLevel;                          /* the scene */
extern s32 gVehicle;                          /* the vehicle of this race */
extern Ground *gGround;
extern void *gTrack;                        /* the water */

s32 fxClamp(s32 x, s32 low, s32 high);    /* kept between */
fx32 trackPartsGetWater(void *water, fx32 x, fx32 z, fx32 none, fx32 below);         /* the height of the water */
void hitMeshesSetRider(Racer *self, const Vec *push);       /* who moves now, for the things that can be pushed */
void soundStop(s32 sound);
void racerVecFromFine(const Vec *velocity, Vec *out);      /* the step of one frame */
void racerUpdateLight(Racer *self);
BOOL racerHasRoomAbove(Racer *self, const Ray *ray, fx32 height);           /* may a wheel be lifted that far? */
void racerHitWall(Racer *self, SurfaceHit *hit, const Vec *way, fx32 speed, const Vec *at, fx32 radius);
void racerRubWall(Racer *self, SurfaceHit *hit, fx32 radius, const Vec *at);
void racerTurnFromBlow(Racer *self);
void racerUpdateThrown(Racer *self);
BOOL sceneIsTajRace(s32 scene);
s32 playersGetLocal(void);
s32 divideS32(s32 a, s32 b);
BOOL vecEqual(const Vec *a, const Vec *b);
void vecZero(Vec *v);
void vecShiftRight(const Vec *v, Vec *out, s32 shift);
fx32 vecToUnit(const Vec *v, Vec *out);
void vecMultAdd64(s64 s, const Vec *v, const Vec *add, Vec *out);
void mtx33FromAngles(Mtx33 *m, const Vec *angle);
void mtxMoveAlongY(fx32 s, const Mtx33 *m, const Vec *from, Vec *out);
BOOL surfaceTestWheel(u32 flags);
BOOL surfaceTestWater(u32 flags);
void surfaceHitsInit(SurfaceHits *self, s32 max, SurfaceTest wanted);
u32 surfaceHitsFlags(const SurfaceHits *self);
u32 areaTreeTextureFlags(AreaTree *self, const SurfaceHits *hits);
s32 areaTreeHitBallLine(AreaTree *self, const Vec *from, const Vec *to, fx32 radius, SurfaceHits *hits);
void areaTreeHitRayTwice(AreaTree *self, const Ray *ray, SurfaceHits *hitsA, SurfaceHits *hitsB, u32 flagsA, u32 flagsB);

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline BOOL racerIsLocal(Racer *self) {
    s32 player = self->player;
    s32 local = playersGetLocal();
    return local == player ? TRUE : FALSE;
}

/* an angle from minus half a turn to half a turn */
static inline fx32 angleSigned(fx32 angle) {
    return angle << 12 >> 12;
}

#pragma thumb off

/* @implements itcm:01FFE748 ds racerMove */
void racerMove(Racer *self) {
    SurfaceHits5 body;
    Ray ray[WHEELS];
    SurfaceHits3 hits[WHEELS * 2];              /* ground, then water */
    Mtx33 m;
    Vec angle;
    Vec from, to;                               /* the way of the ball */
    Vec velocity;
    Vec at;
    Vec ground[WHEELS], offset[WHEELS], wheel[WHEELS];
    Vec middle;
    Vec lean;
    Vec along, across;
    Vec moved;
    Vec lift;
    Vec line;
    Vec start, way, push;
    Vec normal, rest;
    Vec diff;
    SurfaceHit *hit;
    s32 bounces;
    fx32 speed;
    fx32 radius;
    u32 surface;
    s32 j;
    fx32 reach;
    fx32 oldX, oldY, oldZ;
    s32 used;
    BOOL afloat;
    s32 i;

    /* the ball's way of this step */
    oldX = self->lastPos.x;
    oldY = self->lastPos.y;
    oldZ = self->lastPos.z;
    racerVecFromFine(&self->velocity, &velocity);
    VEC_Add(&self->pos, &velocity, &to);
    angle.x = self->pitch;
    angle.y = -self->heading;
    angle.z = self->roll;
    mtx33FromAngles(&m, &angle);
    vecZero(&middle);
    for (i = 0; i < WHEELS; i++) {
        MTX_MultVec33(&self->wheelAt[i], &m, &offset[i]);
        VEC_Add(&offset[i], &middle, &middle);
    }
    vecShiftRight(&middle, &middle, 2);
    if (gVehicle == VEHICLE_PLANE) {
        lift.x = 0;
        lift.y = PLANE_LIFT;
        lift.z = 0;
        MTX_MultVec33(&lift, &m, &lift);
    } else {
        vecZero(&lift);
    }
    from = self->lastPos;
    if (vecEqual(&self->lastPos, &self->pos)) {
        VEC_Add(&middle, &from, &from);
        VEC_Add(&lift, &from, &from);
    }
    VEC_Add(&middle, &to, &to);
    VEC_Add(&lift, &to, &to);

    /* along it, from wall to wall */
    radius = self->getRadius();
    surfaceHitsInit((SurfaceHits *) &body, 5, self->getSurfaceTest());
    bounces = 0;
    speed = 0;
    start = self->velocity;
    velocity = start;
    vecShiftRight(&start, &push, 4);
    hit = &body.hit[0];
    for (;;) {
        BOOL found;
        hitMeshesSetRider(self, &push);
        found = areaTreeHitBallLine(gGround->tree, &from, &to, radius, (SurfaceHits *) &body);
        hitMeshesSetRider(NULL, NULL);
        if (!found)
            break;
        vecSet(&normal, hit->normal.x, hit->normal.y, hit->normal.z);
        VEC_Subtract(&to, &from, &rest);
        VEC_Subtract(&hit->line[1], &hit->line[0], &line);
        vecMultAdd64(hit->when, &line, &hit->line[0], &to);
        VEC_MultAdd(50, &normal, &to, &to);
        if (bounces == 0)
            speed = vecToUnit(&start, &way);
        bounces++;
        racerHitWall(self, hit, &way, speed, &to, radius);
        from = to;
        self->bounce(&normal, &rest, &to, &velocity, &to, &way, WHOLE_STEP - hit->when);
        if (bounces > MOST_BOUNCES) {
            to.x = oldX;
            to.y = oldY;
            to.z = oldZ;
            vecZero(&velocity);
            break;
        }
    }
    if (bounces != 0) {
        self->touchesWall = TRUE;
        racerRubWall(self, &body.hit[0], radius, &to);
        if (!self->inChute && !self->noFriction && velocity.y > 0)
            velocity.y = 0;
    } else if (self->scrapeSound) {
        soundStop(self->scrapeSound);
        self->scrapeSound = 0;
    }
    self->velocity = velocity;
    racerTurnFromBlow(self);
    self->lastPos = to;
    VEC_Subtract(&self->lastPos, &middle, &self->pos);
    VEC_Subtract(&self->pos, &lift, &self->pos);
    self->lastPos2 = self->pos;

    /* the wheels over it, and a line down at each */
    at = self->pos;
    for (i = 0; i < WHEELS; i++)
        VEC_Add(&offset[i], &at, &wheel[i]);
    self->wheelsFall(wheel, self->wheelFall, -0x400, -0x200);
    surface = 0;
    self->lastGroundWheels = self->groundWheels;
    self->lastWaterWheels = self->waterWheels;
    self->wheelsOnGround = 0;
    self->wheelsOnWater = 0;
    self->groundWheels = 0;
    self->waterWheels = 0;
    self->surfaceBelow = 0;
    if (sceneIsTajRace(gLevel) && self->lostTime > 4)
        reach = SEARCH_UP_LOST;
    else
        reach = SEARCH_UP;
    for (i = 0; i < WHEELS; i++) {
        wheel[i].y += self->wheelFall[i] >> 4;
        self->wheelNormal[i].x = 0;
        self->wheelNormal[i].y = 0;
        self->wheelNormal[i].z = 0;
        if (self->inChute) {
            mtxMoveAlongY(SEARCH_UP, &m, &wheel[i], &ray[i].from);
            mtxMoveAlongY(-SEARCH_DOWN_CHUTE, &m, &wheel[i], &ray[i].to);
        } else {
            ray[i].from = wheel[i];
            ray[i].to = ray[i].from;
            ray[i].from.y += reach;
            ray[i].to.y -= SEARCH_DOWN;
        }
        VEC_Subtract(&ray[i].to, &ray[i].from, &ray[i].way);
    }
    used = 0;
    for (s32 i = 0; i < WHEELS * 2; i++) {
        s32 count;
        surfaceHitsInit((SurfaceHits *) &hits[i], 3, i >= WHEELS ? surfaceTestWater : surfaceTestWheel);
        count = self->wheelHitCount[i];
        if (count != 0)
            MIi_CpuCopyFast(&self->wheelHits[used], hits[i].hit, count * sizeof(SurfaceHit));
        hits[i].count = count;
        used += count;
    }
    used = 0;
    for (s32 i = 0; i < WHEELS; i++)
        areaTreeHitRayTwice(gGround->tree, &ray[i], (SurfaceHits *) &hits[i + WHEELS], (SurfaceHits *) &hits[i],
                            SURFACE_WATER, SURFACE_DRIVE);
    for (s32 i = 0; i < WHEELS * 2; i++) {
        s32 left = KEPT_HITS - used;
        u32 count = hits[i].count > (u32) left ? left : hits[i].count;
        if (count != 0) {
            MIi_CpuCopyFast(hits[i].hit, &self->wheelHits[used], count * sizeof(SurfaceHit));
            used += count;
        }
        self->wheelHitCount[i] = count;
    }

    /* the height of the water; for the others one wheel a frame will do */
    for (i = 0; i < WHEELS; i++) {
        if (racerIsLocal(self) || self->isGhost || self->bit2 || (gFrame & 3) == i) {
            fx32 water = trackPartsGetWater(gTrack, wheel[i].x, wheel[i].z, NO_WATER, self->pos.y + SEARCH_UP);
            self->wheelWaterBase[i] = water;
            self->wheelWater[i] = water;
        }
    }
    if (self->lastWaterWheels && !self->lastGroundWheels) {
        /* at speed the waves are felt less */
        fx32 level = 0;                         /* the sum, then the mean */
        s32 count = 0;
        for (i = 0; i < WHEELS; i++) {
            fx32 water = self->wheelWater[i];
            if (water != NO_WATER) {
                level += water;
                count++;
            }
        }
        if (count != 0) {
            level = divideS32(level, count);
            for (i = 0; i < WHEELS; i++) {
                fx32 part, off;
                if (self->wheelWater[i] == NO_WATER)
                    continue;
                if (gVehicle == VEHICLE_PLANE)
                    part = FX_ONE;
                else
                    part = FX_Div(self->speed, FX_MUL(self->stats->topSpeed, FX_ONE));
                part = fxClamp(part, 0, FX_ONE);
                off = self->wheelWater[i] - level;
                part = FX_ONE - part;
                self->wheelWater[i] = level + FX_MUL(part, off);
            }
        }
    }

    /* each wheel on the ground or the water it has found */
    for (i = 0; i < WHEELS; i++) {
        if (hits[i].count != 0) {
            BOOL stands = FALSE;
            for (j = 0; j < hits[i].count; j++) {
                const Ray *down = &ray[i];
                fx32 above;
                hit = &hits[i].hit[j];
                vecMultAdd64(hit->when, &down->way, (Vec *) &ray[i], &ground[i]);    /* a ray begins with its from */
                if (self->inChute)
                    wheel[i] = ground[i];
                self->surfaceBelow |= hit->flags;
                above = ground[i].y - wheel[i].y;
                if (above >= 0) {
                    if (above < SINK_MOST || self->inChute)
                        stands = TRUE;
                    else
                        stands = racerHasRoomAbove(self, &ray[i], ground[i].y);
                }
                if (stands)
                    break;
            }
            if (stands) {
                surface |= surfaceHitsFlags((SurfaceHits *) &hits[i]);
                surface |= areaTreeTextureFlags(gGround->tree, (SurfaceHits *) &hits[i]);
                wheel[i].y = ground[i].y;
                self->groundWheels |= 1 << i;
                self->wheelNormal[i] = hit->normal;
            } else {
                ground[i] = wheel[i];
            }
        } else {
            ground[i] = wheel[i];
        }
        SurfaceHits3 *water = &hits[i + WHEELS];
        if (water->count != 0) {
            hit = water->hit;
            if (hit->flags & SURFACE_WATER) {
                const Ray *search = &ray[i];
                self->wheelWater[i] = search->from.y + (fx32) ((hit->when * search->way.y + 0x80000000LL) >> 32);
            }
        }
        if (wheel[i].y > self->wheelWater[i]) {
            self->wheelWater[i] = NO_WATER;
        } else {
            self->waterWheels |= 1 << i;
            if (self->groundWheels & 1 << i)
                self->groundWheels &= ~(1 << i);
        }
        if (self->groundWheels & 1 << i)
            self->wheelsOnGround++;
        if (self->waterWheels & 1 << i)
            self->wheelsOnWater++;
    }
    self->surface = surface;
    racerUpdateLight(self);

    /* the racer between its wheels */
    vecZero(&self->wheelMiddle);
    vecZero(&moved);
    for (i = 0; i < WHEELS; i++) {
        VEC_Add(&self->wheelMiddle, &wheel[i], &self->wheelMiddle);
        VEC_Subtract(&wheel[i], &offset[i], &diff);
        VEC_Add(&diff, &moved, &moved);
    }
    vecShiftRight(&moved, &moved, 2);
    vecShiftRight(&self->wheelMiddle, &self->wheelMiddle, 2);
    self->axesOfGround(ground, &along, &across);
    VEC_CrossProduct(&along, &across, &self->up);
    VEC_Normalize(&self->up, &self->up);
    VEC_Normalize(&across, &across);
    self->forward.x = -across.x;
    self->forward.y = -across.y;
    self->forward.z = -across.z;
    self->axesOfWheels(wheel, &along, &across);
    VEC_CrossProduct(&along, &across, &lean);
    VEC_Normalize(&lean, &lean);
    self->lean(&lean, self->heading, &self->pitch, &self->roll);
    racerUpdateThrown(self);
    if (gVehicle != VEHICLE_PLANE) {
        fx32 pitch = angleSigned(self->pitch);
        fx32 roll = fxClamp(angleSigned(self->roll), -LEAN_MOST, LEAN_MOST);
        if (!self->inChute)
            pitch = fxClamp(pitch, -LEAN_MOST, LEAN_MOST);
        self->pitch = pitch;
        self->roll = roll;
    }
    self->rot.x = (self->spinFall + (self->pitch + self->shakePitch)) & ANGLE_MASK;
    self->rot.y = -((self->spin + (self->heading + self->shakeHeading)) & ANGLE_MASK);
    self->rot.z = self->roll + self->shakeRoll;
    self->pos = moved;

    /* on the ground nothing pushes into it or away from it */
    afloat = FALSE;
    if (gVehicle == VEHICLE_HOVER && self->wheelsOnWater != 0)
        afloat = TRUE;
    if (self->control == 1 || !self->moved || !self->wheelsOnGround)
        return;
    if (afloat || self->bubbleTime)
        return;
    VEC_MultAdd(-VEC_DotProduct(&self->velocity, &self->up), &self->up, &self->velocity, &self->velocity);
}

#pragma thumb on

}
