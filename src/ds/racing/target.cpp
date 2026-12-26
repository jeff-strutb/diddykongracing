/* target.cpp: what an item aims at. The tests ask of one racer or object whether it can be aimed at from here: near
   enough, on the right side of a plane or within a cone, and nothing of the ground between. They give the distance, or
   -1. With them the nearest racer is found. The mark is the object that stands over the racer aimed at. */
#include "ds.h"

extern "C" {
#include "nitro.h"

typedef struct {
    u8 pad00[0x10];
    s32 player;                                 /* 10 */
    u8 pad14[0xC];
    Vec pos;                                    /* 20 */
    u8 pad2C[0x60];
    s8 lapsDone;                                /* 8C */
    u8 pad8D[0x34];
    u8 frozen;                                  /* C1 */
} Racer;

typedef struct { u8 pad00[0x20]; Vec pos, scale, rot; } Placed;

/* where to look: the plane through the eye, and what each test needs besides */
typedef struct {
    Vec ahead;                                  /* 00 */
    fx32 plane;                                 /* 0C */
    fx32 cosine;                                /* 10: least, for the cone */
    fx32 range;                                 /* 14 */
    s32 side;                                   /* 18: 2 in front, 1 behind */
} AimCone;
typedef struct {
    Vec ahead;                                  /* 00 */
    fx32 plane;                                 /* 0C */
    fx32 range;                                 /* 10 */
    fx32 least;                                 /* 14 */
    s32 except;                                 /* 18: a racer that is left out */
} AimHalf;

typedef struct {
    const void *vt;                             /* 00 */
    u8 pad04[0x1C];
    Vec pos;                                    /* 20 */
    u8 pad2C[0x1C];
    s32 kind;                                   /* 48 */
    Racer *racer;                               /* 4C */
} TargetMark;

typedef s32 (*AimTest)(Placed *self, Racer *racer, void *aim);

typedef struct { s32 kinds[6]; } TargetKinds;

extern const u8 vtTargetMark[];
extern const TargetKinds targetKinds;
extern void *gTrack;                        /* the ground */
extern Racer *gRacers[8];

BOOL areaTreeIsClear(void *ground, Vec *from, Vec *to);
fx32 vecDistanceSquared(const Vec *a, const Vec *b);
fx32 vecLengthSquared(const Vec *v);
void objectInit(TargetMark *self);
void objectDestroy2(TargetMark *self);
void *objectListFindKind(void *objects, s32 kind);
s32 planeGetSide(void *plane, Vec *at);        /* 2 in front, 1 behind, 0 on it */
void objectFree(void *self);
BOOL racerCanBeHit(Racer *self);                /* it can be hit */
void mapAdd(void *self, s32 a, s32 b, s32 c, s32 d);
void mapAddFixed(void *self, s32 a, s32 b, s32 c, s32 d);
void mapRemove(void *self);
void mapRemoveFixed(void *self);
void mtx43FromAngles(Mtx43 *m, const Vec *angle, s32 order);
void placedGetPos(void *self, fx32 *x, fx32 *y, fx32 *z);

void targetMarkSet(TargetMark *self, Racer *racer);
void targetMarkClear(TargetMark *self);

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements main:0203D540 ds targetMarkInit */
TargetMark *targetMarkInit(TargetMark *self) {
    objectInit(self);
    self->vt = vtTargetMark;
    self->racer = NULL;
    self->kind = 0;
    return self;
}

/* @implements main:0203D55C ds targetMarkDestroy */
TargetMark *targetMarkDestroy(TargetMark *self) {
    self->vt = vtTargetMark;
    targetMarkClear(self);
    objectDestroy2(self);
    return self;
}

/* @implements main:0203D578 ds targetMarkDelete */
TargetMark *targetMarkDelete(TargetMark *self) {
    self->vt = vtTargetMark;
    targetMarkClear(self);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0203D598 ds targetMarkSetKind */
void targetMarkSetKind(TargetMark *self, s32 kind) {
    self->kind = kind;
}

/* @implements main:0203D59C ds targetMarkSet
   appears with the first racer, goes with the last */
void targetMarkSet(TargetMark *self, Racer *racer) {
    if (racer != self->racer) {
        if (self->racer == NULL && racer) {
            switch (self->kind) {
            case 0:
                mapAdd(self, 0x32, 0x67, 0, 2);
                break;
            case 1:
                mapAddFixed(self, 0x32, 0x67, -1, 0);
                break;
            }
        }
        self->racer = racer;
        if (!racer) {
            switch (self->kind) {
            case 0:
                mapRemove(self);
                break;
            case 1:
                mapRemoveFixed(self);
                break;
            }
        }
    }
}

/* @implements main:0203D600 ds targetMarkClear */
void targetMarkClear(TargetMark *self) {
    targetMarkSet(self, NULL);
}

/* @implements main:0203D60C ds targetMarkUpdate */
void targetMarkUpdate(TargetMark *self) {
    if (self->racer) {
        Vec *at = &self->racer->pos;
        self->pos.x = at->x;
        self->pos.y = at->y;
        self->pos.z = at->z;
    }
}

/* @implements main:0203D624 ds aimAtRacerInCone */
s32 aimAtRacerInCone(Placed *self, Racer *racer, AimCone *aim) {
    Vec there, here, way;
    fx32 far;

    if (racerCanBeHit(racer) && !racer->frozen) {
        placedGetPos(self, &here.x, &here.y, &here.z);
        placedGetPos(racer, &there.x, &there.y, &there.z);
        if (planeGetSide(aim, &there) == 2) {
            VEC_Subtract(&there, &here, &way);
            far = vecLengthSquared(&way);
            if (far < aim->range) {
                VEC_Normalize(&way, &way);
                if (VEC_DotProduct(&aim->ahead, &way) > aim->cosine) {
                    here.y += 0xC00;
                    there.y += 0xC00;
                    if (areaTreeIsClear(gTrack, &here, &there))
                        return far;
                }
            }
        }
    }
    return -1;
}

/* @implements main:0203D6C8 ds aimAtObjectInCone */
s32 aimAtObjectInCone(Placed *self, Placed *object, AimCone *aim) {
    Vec there, here, way;
    fx32 far;

    placedGetPos(self, &here.x, &here.y, &here.z);
    placedGetPos(object, &there.x, &there.y, &there.z);
    if (planeGetSide(aim, &there) == 2) {
        VEC_Subtract(&there, &here, &way);
        far = vecLengthSquared(&way);
        if (far < aim->range) {
            VEC_Normalize(&way, &way);
            if (VEC_DotProduct(&aim->ahead, &way) > aim->cosine) {
                here.y += 0xC00;
                there.y += 0x1400;
                if (areaTreeIsClear(gTrack, &here, &there))
                    return far;
            }
        }
    }
    return -1;
}

/* @implements main:0203D758 ds aimAtRacerAhead
   anywhere in front, before it has done a lap */
s32 aimAtRacerAhead(Placed *self, Racer *racer, AimHalf *aim) {
    fx32 far;

    if (racer->lapsDone == 0 && racerCanBeHit(racer) && !racer->frozen) {
        if (planeGetSide(aim, &racer->pos) == 2) {
            far = vecDistanceSquared(&racer->pos, &self->pos);
            if (far < aim->range) {
                Vec there = racer->pos;
                there.y += 0xC00;
                if (areaTreeIsClear(gTrack, &self->pos, &there))
                    return far;
            }
        }
    }
    return -1;
}

/* @implements main:0203D7DC ds aimAtOtherRacerAhead
   anywhere in front, but one racer left out and none too near */
s32 aimAtOtherRacerAhead(Placed *self, Racer *racer, AimHalf *aim) {
    fx32 far;

    if (aim->except != racer->player && racerCanBeHit(racer) && !racer->frozen) {
        if (planeGetSide(aim, &racer->pos) == 2) {
            far = vecDistanceSquared(&racer->pos, &self->pos);
            if (far < aim->range && far > aim->least) {
                Vec there = racer->pos;
                there.y += 0xC00;
                if (areaTreeIsClear(gTrack, &self->pos, &there))
                    return far;
            }
        }
    }
    return -1;
}

/* @implements main:0203D864 ds aimAtObjectOnSide
   on the side asked for; the cone counts only in front */
s32 aimAtObjectOnSide(Placed *self, Placed *object, AimCone *aim) {
    Vec here, there, way;
    fx32 far;

    placedGetPos(self, &here.x, &here.y, &here.z);
    placedGetPos(object, &there.x, &there.y, &there.z);
    if (aim->side == planeGetSide(aim, &there)) {
        VEC_Subtract(&there, &here, &way);
        far = vecLengthSquared(&way);
        if (far < aim->range) {
            VEC_Normalize(&way, &way);
            if (aim->side == 1 || VEC_DotProduct(&aim->ahead, &way) > aim->cosine) {
                there.y += 0xC00;
                here.y += 0xC00;
                if (areaTreeIsClear(gTrack, &here, &there))
                    return far;
            }
        }
    }
    return -1;
}

/* @implements main:0203D8F8 ds aimAtObjectNear */
s32 aimAtObjectNear(Placed *self, Placed *object, fx32 *range) {
    Vec here, there, way;
    fx32 far;

    placedGetPos(self, &here.x, &here.y, &here.z);
    placedGetPos(object, &there.x, &there.y, &there.z);
    VEC_Subtract(&there, &here, &way);
    far = vecLengthSquared(&way);
    if (far < *range)
        return far;
    return -1;
}

/* @implements main:0203D934 ds aimPastSide
   the way to the nearer of two points 1.1 to the left and right of the target */
void aimPastSide(Placed *self, Placed *target, Vec *ahead, Vec *out) {
    Vec up;
    Vec side, left, right, toLeft, toRight;
    fx32 far;

    up.x = 0;
    up.y = 0x1000;
    up.z = 0;
    VEC_CrossProduct(ahead, &up, &side);
    VEC_MultAdd(0x119A, &side, &target->pos, &right);
    VEC_MultAdd(-0x119A, &side, &target->pos, &left);
    VEC_Subtract(&left, &self->pos, &toLeft);
    VEC_Subtract(&right, &self->pos, &toRight);
    far = vecLengthSquared(&toLeft);
    if (far < vecLengthSquared(&toRight))
        VEC_Normalize(&toLeft, out);
    else
        VEC_Normalize(&toRight, out);
}

/* @implements main:0203D9BC ds aimFromAngles
   the way ahead of something that is turned so */
void aimFromAngles(Vec *out, fx32 x, fx32 y, fx32 z) {
    Mtx43 m;
    Vec angle;

    angle.x = x;
    angle.y = y;
    angle.z = z;
    mtx43FromAngles(&m, &angle, 3);
    vecSet(out, -m.m[2][0], -m.m[2][1], -m.m[2][2]);
}

/* @implements main:0203D9E8 ds aimFindRacer
   the nearest racer that passes the test */
Racer *aimFindRacer(Placed *self, AimTest test, void *aim) {
    Racer *best = NULL;
    s32 least = FX32_MAX;

    for (s32 i = 0; i < 8; i++) {
        Racer *racer = gRacers[i];
        if (racer) {
            s32 far = test(self, racer, aim);
            if (far > 0 && far < least) {
                best = racer;
                least = far;
            }
        }
    }
    return best;
}

/* @implements main:0203DA30 ds aimFindObject
   the first object of six kinds in a list, if it passes the test */
Racer *aimFindObject(void *objects, Placed *self, AimTest test, void *aim) {
    TargetKinds kinds = targetKinds;

    for (u32 i = 0; i < 6; i++) {
        Racer *object = (Racer *) objectListFindKind(objects, kinds.kinds[i]);
        if (object) {
            if (test(self, object, aim) <= 0)
                object = NULL;
            return object;
        }
    }
    return NULL;
}

}
