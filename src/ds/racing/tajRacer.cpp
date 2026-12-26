/* tajRacer.cpp: Taj on his carpet as the opponent in his challenges on the island. In the three races he follows a line
   of the level for three laps; in the token challenge he finds his way from node to node to the token he is after,
   turning on the spot before he sets off and slowing down before he arrives. The carpet leans into the curves. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

enum { TAJ_NONE = -1, TAJ_RACE_1, TAJ_RACE_2, TAJ_RACE_3, TAJ_UNUSED, TAJ_TOKENS };

/* what he does in the token challenge */
enum { TAJ_WAIT, TAJ_GO, TAJ_AIM, TAJ_TURN, TAJ_REPLAN, TAJ_BRAKE, TAJ_ARRIVE };

#define LAPS 3
#define SPEED_UP 0xE
#define SPEED_DOWN 0x19
#define NEAR 0x333
#define HALF_TURN 0x80000               /* a whole turn is 100000 */

typedef struct { u8 pad00[8]; Vec pos; } TajPoint;              /* 14: a record of the placement file, only its place */

/* the way the search has found */
typedef struct { TajPoint **nodes; u16 count; } TajRoute;

/* the pieces of the ground his shadow falls on, 38 bytes each */
typedef struct { u8 pad00[4]; u16 max, count; u8 pad08[8]; u8 pieces[10][0x38]; } TajShadow;

struct TajRacer : HubObject {
    HubPath path;                       /* 78 */
    fx32 distance;                      /* AC: along the path */
    u8 padB0[0x30];
    Vec step;                           /* E0: how far he came in this frame */
    fx32 speed;                         /* EC */
    u8 body[0x10];                      /* F0: his model */
    s32 bodySize;                       /* 100: of its drawing commands */
    u8 pad104[0x10];
    u8 bodyAnim[0xB8];                  /* 114 */
    u8 carpet[0x24];                    /* 1CC */
    u8 carpetAnim[0xB8];                /* 1F0 */
    Mtx43 mtx;                          /* 2A8 */
    s32 shadow;                         /* 2D8 */
    HubHitBox hitBox;                   /* 2DC */
    u8 pad30C[0x14];
    u8 go;                              /* 320: the race has begun */
    u16 laps;                           /* 322 */
    fx32 lean;                          /* 324 */
    fx32 wave;                          /* 328: the carpet also rocks by itself */
    fx32 waveSpeed;                     /* 32C */
    u8 finder[0x24];                    /* 330 */
    void **points;                      /* 354: of the way to the token, one more at both ends */
    TajPoint *from, *to;                /* 358: nodes */
    TajPoint *toNow;                    /* 360: the node he is slowing down for */
    fx32 stopAt;                        /* 364: the distance where he can turn off the path */
    fx32 wanted;                        /* 368: the direction he turns to */
    u8 pad36C[4];
    TajPoint before, after;             /* 370: the points at both ends */
    u16 doing;                          /* 398 */
    fx32 gain;                          /* 39C: of speed, less than 0 to slow down */
    fx32 topSpeed;                      /* 3A0 */
};

extern "C" {

extern u8 vtTajRacer[];
extern u8 vtTajRacerPart[];
extern s32 gTajChallenge;              /* which challenge */
extern const HubObjectState tajToRace;
extern const HubObjectState tajToReady;
extern const HubObjectState tajToTokens;

void tajRacerLoadPath(TajRacer *self);
void tajRacerDraw(TajRacer *self, HubCamera *view);

/* @implements ov1:020E7444 ds tajRacerStart */
void tajRacerStart(TajRacer *self)
{
    void *frames;
    s32 hitKind;

    modelLoad(self->body, 0x32A);
    modelLoad(self->carpet, 0x6A6);
    animPlayerInit(self->bodyAnim);
    animPlayerInit(self->carpetAnim);
    animPlayerStartFile(self->bodyAnim, 0xBB3, 0, 0, 2, 0);
    animPlayerStartFile(self->carpetAnim, 0xBD7, 0, 0, 3, 0x333);
    frames = animPlayerGetLast(self->bodyAnim);
    animStateSetPos(frames, ((animStateGetFrames(frames) - 1) << 12) >> 1);
    placedSetScale(self, 0x1800, 0x1800, 0x1800);
    switch (gTajChallenge) {
    case TAJ_RACE_1:
        self->topSpeed = 0x4CD;
        break;
    case TAJ_RACE_2:
        self->topSpeed = 0x47B;
        break;
    case TAJ_RACE_3:
        self->topSpeed = 0x47B;
        break;
    case TAJ_TOKENS:
        self->topSpeed = 0x4CD;
        break;
    default:
        self->topSpeed = 0x4CD;
        break;
    }
    self->shadow = textureUse(0x3DF99785);

    if (gTajChallenge == TAJ_RACE_1 || gTajChallenge == TAJ_RACE_2 || gTajChallenge == TAJ_RACE_3) {
        tajRacerLoadPath(self);
        self->distance = 0;
        splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->mtx);
        self->rot.y = FX_Atan2Idx(self->mtx.m[2][0], self->mtx.m[2][2]) << 4;
    } else if (gTajChallenge == TAJ_TOKENS) {
        HubPlace *place = hubFindStart(gScene, 0x65);

        placedSetPos(self, place->x, place->y, place->z);
        self->rot.y = place->heading;
        self->from = (TajPoint *) place;
        self->to = NULL;
        routeFinderSetPath(self->finder, self->from, (void *) routeDistance, spawnerGetFirst(gSetups));
        self->points = NULL;
        self->doing = TAJ_WAIT;
        placedGetMtx(self, &self->mtx);
    }
    mapAdd(self, 0x957, 0x956, 2, 2);
    hitKind = 0xD;
    if (gTajChallenge == TAJ_RACE_3 || gTajChallenge == TAJ_TOKENS) {
        hitKind = 0xB;
    }
    objectSetBody(self, &self->hitBox, hitKind, 0x800);
    colliderListAdd(gColliders, &self->hitBox);
    solidObjectSetBox(self, &self->pos, 0x2000, 0x2000, 0x2000);
    self->laps = 0;
    objectSetState(self, tajToReady);
    self->step.x = 0;
    self->step.y = 0;
    self->step.z = 0;
}

/* @implements ov1:020E7680 ds tajRacerHit
   nothing stops him */
void tajRacerHit(TajRacer *self, HubContact *contact)
{
}

/* @implements ov1:020E7684 ds tajRacerUpdate */
void tajRacerUpdate(TajRacer *self)
{
    self->hitBox.before = self->pos;
    (self->*self->state)();
    self->hitBox.after = self->pos;
    animPlayerUpdateSame(self->bodyAnim);
    animPlayerUpdateSame(self->carpetAnim);
    solidObjectSetBox(self, &self->pos, 0x2000, 0x2000, 0x2000);
}

/* @implements ov1:020E76F8 ds tajRacerDestroy */
TajRacer *tajRacerDestroy(TajRacer *self)
{
    *(void **) self = vtTajRacer;
    self->vt2 = vtTajRacerPart;
    modelDestroy(self->body);
    modelDestroy(self->carpet);
    mapRemove(self);
    colliderListTake(gColliders, &self->hitBox);
    if (self->points != NULL) {
        heapFree(self->points);
    }
    routeFinderDestroy(self->finder);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020E7760 ds tajRacerDelete */
TajRacer *tajRacerDelete(TajRacer *self)
{
    *(void **) self = vtTajRacer;
    self->vt2 = vtTajRacerPart;
    modelDestroy(self->body);
    modelDestroy(self->carpet);
    mapRemove(self);
    colliderListTake(gColliders, &self->hitBox);
    if (self->points != NULL) {
        heapFree(self->points);
    }
    routeFinderDestroy(self->finder);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E77D0 ds tajRacerSetChallenge
   which challenge the next one that is made is for */
void tajRacerSetChallenge(s32 challenge)
{
    gTajChallenge = challenge;
}

/* @implements ov1:020E77DC ds tajRacerLoadPath */
void tajRacerLoadPath(TajRacer *self)
{
    s32 id = 0;

    switch (gTajChallenge) {
    case TAJ_RACE_1:
        id = 0x32;
        break;
    case TAJ_RACE_2:
        id = 0x33;
        break;
    case TAJ_RACE_3:
        id = 0x34;
        break;
    case TAJ_UNUSED:
    case TAJ_TOKENS:
        break;
    }
    splineStartAtId(&self->path, id, gSetups, 10);
}

static inline u32 randomBelow(Random *r, u32 max)
{
    r->x = (s64) r->mul * (s64) r->x + r->add;
    if (max == 0) {
        return (u32) (r->x >> 32);
    }
    return (u32) ((s64) (r->x >> 32) * (s64) max >> 32);
}

/* @implements ov1:020E7820 ds tajRacerLean
   leans him into the curve by how far he has turned since `before`; his body bends the same way */
void tajRacerLean(TajRacer *self, fx32 before)
{
    void *frames = animPlayerGetLast(self->bodyAnim);
    fx32 middle = ((animStateGetFrames(frames) - 1) << 12) >> 1;
    fx32 most, old;
    Mtx43 turn;
    fx32 sinVal, cosVal;

    self->rot.y = fxWrap(self->rot.y, -HALF_TURN, HALF_TURN);
    self->lean += FX_MulFunc(fxWrap(self->rot.y - before, -HALF_TURN, HALF_TURN), 0x1800);
    self->waveSpeed += randomBelow(&gRandom, 0x1000) - 0x800;
    self->waveSpeed = fxClamp(self->waveSpeed, 0x8000, 0x11000);
    self->wave += self->waveSpeed;
    old = self->lean;
    self->lean += FX_MulFunc(0x2000, fxSin(self->wave));
    most = middle << 4;
    self->lean = fxClamp(self->lean, -most, most);
    old = fxClamp(old, -most, most);
    animStateSetPos(frames, (self->lean >> 4) + middle);
    self->lean = FX_MulFunc(self->lean, 0xF85);
    cosVal = fxCos(FX_MulFunc(0x400, old));
    sinVal = fxSin(FX_MulFunc(0x400, old));
    MTX_RotZ43_(&turn, sinVal, cosVal);
    MTX_Concat43(&turn, &self->mtx, &self->mtx);
}

/* @implements ov1:020E7968 ds tajRacerDraw */
void tajRacerDraw(TajRacer *self, HubCamera *view)
{
    TajShadow shadow;
    GXDLInfo list;
    HubTexture texture;
    Mtx43 mtx;

    drawListBegin(&list);
    textureGetState(self->shadow, &texture);
    shadow.max = 10;
    shadowDraw(gGround->mesh, (u32 *) &shadow, 0, &self->pos, 0x2000, &texture, &list, 0, 0);
    modelPose(self->body, self->bodyAnim, &view->eye, &self->mtx, &list, 0);
    drawListEnd(&list);
    if (self->list == -1) {
        s32 room = shadowListSize(10);

        keptListBegin(self->bodySize + room, &self->list, &list);
        modelFinish(self->body, &list);
        keptListEnd(self->list, &list);
    }
    keptListDraw(self->list);
    MTX_Scale43_(&mtx, 0x99A, 0x99A, 0x99A);
    MTX_Concat43(&mtx, &self->mtx, &mtx);
    drawListBegin(&list);
    modelPose(self->carpet, self->carpetAnim, &view->eye, &mtx, &list, 0);
    modelFinish(self->carpet, &list);
    drawListEnd(&list);
}

/* @implements ov1:020E7A6C ds tajRacerMakeRoute
   makes a path of the nodes on the way from one node to the other, and lengthens it by one point at both ends */
void tajRacerMakeRoute(TajRacer *self)
{
    TajRoute *route = (TajRoute *) routeSearch(self->finder, self->from, self->to);
    TajPoint *first, *last, *lastButOne;

    if (self->points != NULL) {
        heapFree(self->points);
    }
    self->points = (void **) heapAllocAligned((route->count + 2) * sizeof(void *), 4, 0x2C);
    for (s32 i = 1; i < route->count + 1; i++) {
        self->points[i] = route->nodes[i - 1];
    }
    last = route->nodes[route->count - 1];
    lastButOne = route->nodes[route->count - 2];
    self->after.pos.x = last->pos.x * 2 - lastButOne->pos.x;
    self->after.pos.y = last->pos.y * 2 - lastButOne->pos.y;
    self->after.pos.z = last->pos.z * 2 - lastButOne->pos.z;
    first = route->nodes[0];
    self->before.pos.x = first->pos.x;
    self->before.pos.y = first->pos.y;
    self->before.pos.z = first->pos.z;
    self->points[0] = &self->before;
    self->points[route->count + 1] = &self->after;
    splineFree(&self->path);
    splineStartList(&self->path, self->points, route->count + 2, 10);
    routeFree(self->finder);
}

/* @implements ov1:020E7B6C ds tajRacerGoTo
   the node that he is to go to now; he plans anew from wherever he is */
void tajRacerGoTo(TajRacer *self, TajPoint *to)
{
    self->to = to;
    if (self->doing == TAJ_GO) {
        self->doing = TAJ_REPLAN;
    } else if (self->doing == TAJ_AIM || self->doing == TAJ_TURN) {
        self->doing = TAJ_WAIT;
    }
}

/* @implements ov1:020E7B9C ds tajRacerPlanStop
   how hard he has to slow down to stand still at the next node of his path */
void tajRacerPlanStop(TajRacer *self)
{
    s32 part = 0;

    self->from = (TajPoint *) splineGetSegment(&self->path, &part, NULL);
    self->stopAt = splineGetLengthTo(&self->path, part + 1);
    self->gain = -FX_Div(FX_MUL(self->speed, self->speed), (self->stopAt - self->distance) * 2);
    if (self->gain == 0) {
        self->gain = -1;
    }
}

/* @implements ov1:020E7C14 ds tajRacerTurn
   turns him on the spot to the wanted direction; whether he looks there already */
BOOL tajRacerTurn(TajRacer *self)
{
    s32 way = 0;
    BOOL there = FALSE;
    fx32 now = self->rot.y;
    fx32 wanted = fxWrap(self->wanted, now - HALF_TURN, now + (HALF_TURN - 1));

    if (wanted > now + 0x3000 && wanted <= now + HALF_TURN) {
        way = 2;
    } else if (wanted < now - 0x3000 && wanted >= now - HALF_TURN) {
        way = 1;
    } else {
        there = TRUE;
    }
    if (way == 1) {
        self->rot.y -= 0x5000;
    } else if (way == 2) {
        self->rot.y += 0x5000;
    }
    return there;
}

/* @implements ov1:020E7C88 ds tajRacerStateReady
   until the challenge begins */
void tajRacerStateReady(TajRacer *self)
{
    if (self->go) {
        switch (gTajChallenge) {
        case TAJ_RACE_1:
        case TAJ_RACE_2:
        case TAJ_RACE_3:
            objectSetState(self, tajToRace);
            break;
        case TAJ_TOKENS:
            objectSetState(self, tajToTokens);
            break;
        }
    }
    if (gTajChallenge == TAJ_RACE_1 || gTajChallenge == TAJ_RACE_2 || gTajChallenge == TAJ_RACE_3) {
        self->distance = 0;
        splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->mtx);
        tajRacerLean(self, self->rot.y);
    }
}

static inline void tajRacerMakeSparks(TajRacer *self)
{
    if (self->speed > 0xA4 && (gFrame & 1)) {
        objectListMakeOwn(gObjects, 0x119, 4, self->pos.x, self->pos.y, self->pos.z);
    }
}

/* @implements ov1:020E7D0C ds tajRacerStateRace */
void tajRacerStateRace(TajRacer *self)
{
    fx32 before;

    if (objectIsNewState(self)) {
        self->lean = 0;
        self->waveSpeed = 0xC800;
        self->wave = 0;
    }
    before = fxWrap(self->rot.y, -HALF_TURN, HALF_TURN);
    self->step = self->pos;
    self->distance = fxClamp(self->distance, 0, self->path.lengths[self->path.count - 2] - 1);
    splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->mtx);
    VEC_Subtract(&self->pos, &self->step, &self->step);
    self->rot.y = FX_Atan2Idx(self->mtx.m[2][0], self->mtx.m[2][2]) << 4;
    if (self->laps < LAPS && self->go) {
        self->speed += SPEED_UP;
        if (self->speed > self->topSpeed) {
            self->speed = self->topSpeed;
        }
    } else {
        self->speed -= SPEED_DOWN;
        if (self->speed < 0) {
            self->speed = 0;
        }
    }
    self->distance += self->speed;
    if (self->distance > self->path.lengths[self->path.count - 2]) {
        self->laps++;
        self->distance -= self->path.lengths[self->path.count - 2];
    }
    tajRacerLean(self, before);
    tajRacerMakeSparks(self);
}

static inline s32 distanceBetween(s32 a, s32 b)
{
    s32 d = a - b;
    s32 sign = d >> 31;

    return (d ^ sign) - sign;
}

/* @implements ov1:020E7EAC ds tajRacerStateTokens */
void tajRacerStateTokens(TajRacer *self)
{
    fx32 before = fxWrap(self->rot.y, -HALF_TURN, HALF_TURN);

    self->speed = fxClamp(self->speed + self->gain, 0, self->topSpeed);
    switch (self->doing) {
    case TAJ_REPLAN:
        if (self->speed == 0) {
            s32 part, next;
            void *from, *to;
            BOOL atNode = FALSE;

            splineGetBetween(&self->path, self->distance, &from, &to, &part, &next, NULL);
            if (distanceBetween(self->distance, splineGetLengthTo(&self->path, part)) < NEAR) {
                atNode = TRUE;
                self->from = (TajPoint *) from;
            }
            if (distanceBetween(self->distance, splineGetLengthTo(&self->path, next)) < NEAR) {
                atNode = TRUE;
                self->from = (TajPoint *) to;
            }
            if (atNode) {
                self->doing = TAJ_WAIT;
                break;
            }
            self->speed = SPEED_UP;
        }
        tajRacerPlanStop(self);
        if (self->gain < -41 || self->gain > -12) {
            if (self->speed < self->topSpeed) {
                self->gain = SPEED_UP;
            } else {
                self->gain = 0;
            }
        } else {
            self->doing = TAJ_BRAKE;
        }
        break;
    case TAJ_BRAKE:
        if (self->speed < 8) {
            self->speed = 8;
        }
        if (distanceBetween(self->stopAt, self->distance) < NEAR) {
            void *from, *to;
            fx32 much;

            splineGetBetween(&self->path, self->distance, &from, &to, NULL, NULL, &much);
            if (much < 0x800) {
                self->from = (TajPoint *) from;
            } else {
                self->from = (TajPoint *) to;
            }
            self->speed = 0;
            self->doing = TAJ_WAIT;
        }
        break;
    case TAJ_GO: {
        fx32 stop;

        self->gain = SPEED_UP;
        stop = -FX_Div(FX_MUL(self->speed, self->speed), -2 * SPEED_DOWN);
        if (self->distance > self->path.lengths[self->path.count - 2] - stop) {
            self->gain = -SPEED_DOWN;
            self->doing = TAJ_ARRIVE;
            self->toNow = self->to;
        }
        break;
    }
    case TAJ_ARRIVE:
        if (distanceBetween(self->path.lengths[self->path.count - 2], self->distance) < 0xCD) {
            self->distance = self->path.lengths[self->path.count - 2];
            self->speed = 0;
            if (self->to != self->toNow) {
                self->from = self->toNow;
                self->doing = TAJ_WAIT;
            }
        } else if (self->speed < 8) {
            self->speed = 8;
        }
        break;
    case TAJ_WAIT:
        if (self->from != self->to) {
            tajRacerMakeRoute(self);
            self->doing = TAJ_AIM;
        }
        self->speed = 0;
        break;
    case TAJ_AIM:
        self->distance = 0;
        splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->mtx);
        self->wanted = FX_Atan2Idx(self->mtx.m[2][0], self->mtx.m[2][2]) << 4;
        self->doing = TAJ_TURN;
        break;
    case TAJ_TURN:
        if (tajRacerTurn(self)) {
            self->distance = 0;
            self->speed = 0;
            self->doing = TAJ_GO;
        }
        break;
    }
    self->distance += self->speed;
    if (self->doing != TAJ_TURN && self->doing != TAJ_AIM) {
        self->distance = fxClamp(self->distance, 0, self->path.lengths[self->path.count - 2]);
        splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->mtx);
    } else {
        placedGetMtx(self, &self->mtx);
    }
    if (self->doing != TAJ_TURN && self->doing != TAJ_AIM) {
        self->rot.y = FX_Atan2Idx(self->mtx.m[2][0], self->mtx.m[2][2]) << 4;
    }
    if (self->doing != TAJ_TURN && self->doing != TAJ_AIM) {
        tajRacerLean(self, before);
    }
    tajRacerMakeSparks(self);
}

/* @implements ov1:020E8274 ds tajRacerDrawThunk */
asm void tajRacerDrawThunk(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =tajRacerDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
